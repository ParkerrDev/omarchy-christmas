#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace snow {
using std::clamp;
constexpr float pitch = 3.f;
constexpr float gravity = 980.f; // logical pixels/s² at 100 px/m
struct Random {
    uint32_t state = 0x736e6f77;
    float unit() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (state >> 8) * (1.f / 16777216);
    }
    float range(float a, float b) { return a + (b-a)*unit(); }
};

// Stable, nonrepeating variations in the snowpack, in local coordinates.
inline float hash(uint32_t n) {
    n ^= n>>16; n *= 0x7feb352du;
    n ^= n>>15; n *= 0x846ca68bu;
    return float((n^(n>>16))>>8)*(1.f/16777216);
}
inline float noise(float x,uint32_t seed) {
    float a=std::floor(x), f=x-a;
    uint32_t n=uint32_t(int(a))+seed;
    return std::lerp(hash(n),hash(n+1),f*f*(3-2*f));
}

struct Grain {
    float x, y, vx, vy, radius, angle, spin, phase, terminal, mass;
    int tile;
    bool catches;
    float torque=0, area=1;

    // Gravity and quadratic drag relative to the local air. At full
    // projection, k = gravity / terminal². Solve the implicit drag step
    // analytically, so a gust cannot shoot a small flake past air speed.
    void advance(float dt,float wind,float lift,float px,float py,
                 float pvx,float pvy,float push) {
        float dx=x-px,dy=y-py,d2=dx*dx+dy*dy;
        if (push>0 && d2<14400) {
            float f=1-d2/14400, impulse=push*f*f;
            float radial=100/std::sqrt(d2+36);
            wind+=impulse*(dx*radial+.22f*pvx);
            lift+=impulse*(dy*radial+.22f*pvy);
        }
        float u=vx-wind, v=vy-lift;
        if (tile>=8 && tile<28) {
            // Aerodynamic torque competes with damping. A tilted plate
            // presents less area, descends faster and glides sideways.
            float tilt=std::sin(phase);
            float flow=clamp(u/terminal,-1.5f,1.5f);
            torque=(torque+dt*(spin*3.2f-4*flow-3*tilt))/(1+dt*2.1f);
            phase+=dt*torque;
            angle+=dt*(spin*.58f+torque*.43f);
            area=1-(tile>=16?.67f:.42f)*tilt*tilt;
            u+=dt*gravity*.24f*tilt*area;
        }
        v+=gravity*dt;
        float drag=dt*gravity*area*std::sqrt(u*u+v*v)/(terminal*terminal);
        float k=2/(1+std::sqrt(1+4*drag));
        float nextX=wind+u*k, nextY=lift+v*k;
        x+=(vx+nextX)*(.5f*dt);
        y+=(vy+nextY)*(.5f*dt);
        vx=nextX; vy=nextY;
    }
};

// Mass is cross-sectional area in logical px².
struct Bank {
    std::vector<float> mass;
    float width=0,speed=0;
    uint32_t seed=0;
    bool resting=false;
    float lastLimit=-1;
    int count() const { return int(mass.size()); }
    float height(int i) const { return mass[i]/pitch; }
    int cell(float x) const { return clamp(int(x/pitch),0,count()-1); }
    float depth(float x) const {
        if (mass.empty()) return 0;
        float p=clamp(x/pitch-.5f,0.f,float(count()-1));
        int i=int(p);
        return std::lerp(height(i),height(std::min(i+1,count()-1)),p-i);
    }
    float deposit(float x,float amount,float cap) {
        if (mass.empty() || amount<=0) return amount;
        float remaining=amount;
        int c=cell(x);
        for (int i=c-1;i<=c+1;++i) {
            int j=clamp(i,0,count()-1);
            // Long sheltered drifts mixed with smaller exposed patches.
            float shelter=noise(j*.031f,seed);
            float limit=cap*pitch*(.08f+.61f*shelter*shelter
                        +.21f*noise(j*.106f,seed+3967)+.10f*noise(j*.38f,seed+2431));
            float added=amount*(i==c?.6f:.2f);
            if (mass[j]<limit) {
                float accepted=std::min(added,limit-mass[j]);
                mass[j]+=accepted;
                remaining-=accepted;
                resting=false;
            }
        }
        return std::max(remaining,0.f);
    }
    // Preserve the intersection when either or both edges move. Newly exposed surface starts bare.
    // Transfer mass by interval overlap, never stretch a pile to fit.
    template<class Spill>
    void resize(float w, float originShift, Spill spill) {
        w = clamp(w,1.f,32768.f);
        if (width == w) return;
        std::vector<float> next(int(std::ceil(w/pitch)));
        float shift=clamp(originShift,std::min(0.f,w-width),std::max(0.f,w-width));
        for (int i=0; i<count(); ++i) {
            if (mass[i] <= 0) continue;
            float start = i*pitch, end = std::min(start+pitch,width);
            float left = std::max(0.f,start+shift), right = std::min(w,end+shift);
            float remaining = mass[i];
            for (int j=int(left/pitch); j<int(next.size()) && j*pitch<right && left<right; ++j) {
                float length = std::min(right,(j+1)*pitch)-std::max(left,j*pitch);
                float part = mass[i]*length/(end-start);
                next[j] += part;
                remaining -= part;
            }
            if (remaining > .001f) spill(start,remaining);
        }
        resting=false;
        width=w;
        mass.swap(next);
    }
    // Static friction holds until the support accelerates. Motion along
    // the ledge is relative to it, with kinetic friction and damping.
    template<class Spill>
    void evolve(float dt, float ax, float ay, float limit, Spill spill) {
        if (mass.empty()) return;
        float normal=std::max(0.f,gravity-ay);
        if (speed==0 && std::abs(ax)<.7f*normal) ax=0;
        if (resting && ax==0 && ay<=gravity && limit==lastLimit) return;
        lastLimit=limit;
        speed=clamp(speed-ax*dt,-420.f,420.f);
        float loss=normal*dt*.42f;
        speed=std::copysign(std::max(0.f,std::abs(speed)-loss),speed)*std::exp(-dt*3);
        // Advect by whole cells plus a fractional overlap. A fast shove
        // can carry snow across several cells in one simulation step.
        float distance=std::abs(speed)*dt/pitch;
        int whole=int(distance), direction=speed>0 ? 1 : -1;
        float fraction=distance-whole;
        float shed=clamp((ay-gravity)*dt*.0012f,0.f,.18f);
        resting=speed==0 && shed==0;
        if (!resting) for (int k=0;k<count();++k) {
            int i=speed>0 ? count()-1-k : k;
            float m=mass[i];
            if (m<=0) continue;
            mass[i]=0;
            float loose=m*shed;
            float shift=m-loose;
            auto send=[&](int j,float amount) {
                if (j>=0 && j<count()) mass[j]+=amount;
                else loose+=amount;
            };
            send(i+whole*direction,shift*(1-fraction));
            send(i+(whole+1)*direction,shift*fraction);
            if (loose>.001f) spill((i+.5f)*pitch,loose);
        }
        // Relax steep slopes. Each exchange conserves mass.
        for (int i=1;i<count();++i) {
            float d=mass[i]-mass[i-1];
            float flow=std::copysign(std::max(0.f,std::abs(d)-pitch*pitch*.54f),d)*std::min(.48f,dt*9);
            if (std::abs(flow)>.002f) resting=false;
            mass[i]-=flow;
            mass[i-1]+=flow;
        }
        for (int i=0;i<count();++i) {
            float excess=mass[i]-limit*pitch;
            if (excess>0) { mass[i]-=excess; spill((i+.5f)*pitch,excess); }
        }
    }
};
inline float corner(float x,float width,float radius,float power=2) {
    radius=std::min(width*.5f,radius);
    float q=std::max(0.f,radius-std::min(x,width-x));
    if (q<=0 || radius<=0) return 0;
    if (power==2) return radius-std::sqrt(std::max(0.f,radius*radius-q*q));
    return radius*(1-std::pow(std::max(0.f,1-std::pow(q/radius,power)),1/power));
}
}
