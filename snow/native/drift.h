#pragma once
#include "physics.h"

namespace snow {
// Height samples in eighths of a pixel.
struct Drift {
    float width=0, radius=0, power=2;
    uint32_t seed=0;
    std::vector<uint16_t> profile;
    bool operator==(const Drift&) const = default;

    float sample(int i) const {
        return profile[clamp(i,0,int(profile.size())-1)]*.125f;
    }
    float depth(float x) const {
        float p=x/pitch-.5f;
        int i=int(std::floor(p));
        float t=p-i;
        // A rounded shoulder, without overshooting the measured profile.
        float a=sample(i-1),b=sample(i),c=sample(i+1),d=sample(i+2);
        float m=(b-a)*(c-b)>0 ? (c-a)*.5f : 0;
        float n=(c-b)*(d-c)>0 ? (d-b)*.5f : 0;
        return std::lerp(b,c,t*t*(3-2*t))+t*(1-t)*((1-t)*m-t*n);
    }
};

constexpr size_t maxActive=24, maxLeaving=12, maxCached=96;
constexpr size_t bankPixels=4*1024*1024; // 16 MiB of RGBA per output

inline int stripWidth(float width) {
    return clamp(int(std::ceil(clamp(width,1.f,32768.f)*1.5f)),1,6144);
}

inline int stripAbove(uint16_t peak) { return (int(peak)+7)/8+3; }

inline bool reserveStrip(size_t &remaining,float width,uint16_t peak,bool ground) {
    size_t pixels=size_t(stripWidth(width))*2*(stripAbove(peak)+(ground?0:6));
    if (pixels>remaining) return false;
    remaining-=pixels;
    return true;
}

struct Strip {
    int w=0,h=0,above=0;
    std::vector<uint32_t> rgba;

    // A few rows of premultiplied pixels, generated only on a change
    // in snow depth. All detail is stationary in window coordinates.
    void paint(const Drift &s,bool ground,const Drift *prev=nullptr) {
        if (s.profile.empty() || s.width<1) return;
        auto peak=*std::max_element(s.profile.begin(),s.profile.end());
        if (!peak) return;
        int needed=stripAbove(peak);
        bool reuse=prev && prev->width==s.width && prev->power==s.power && prev->radius==s.radius &&
                   prev->profile.size()==s.profile.size() && prev->seed==s.seed && needed==above && h==2*(above+(ground?0:6));
        if (!reuse) above=needed;
        w=stripWidth(s.width);
        h=2*(above+(ground?0:6));
        if (!reuse) rgba=std::vector<uint32_t>(w*h);
        // A landing affects only four neighboring spline spans.
        int previous=-1;
        bool skip=false;
        for (int i=0;i<w;++i) {
            float x=(i+.5f)*s.width/w;
            if (reuse) {
                int cell=int(std::floor(x/pitch-.5f))+1;
                if (cell!=previous) {
                    previous=cell;
                    int lo=clamp(cell-2,0,int(s.profile.size())-1),hi=std::min(int(s.profile.size()),cell+2);
                    skip=std::equal(s.profile.begin()+lo,s.profile.begin()+hi,prev->profile.begin()+lo);
                }
                if (skip) continue;
                for (int y=0;y<h;++y) rgba[y*w+i]=0;
            }
            float edge=std::min(x,s.width-x);
            if (!ground && edge<s.radius*.32f) continue;
            float base=above+corner(x,s.width,s.radius,s.power);
            float d=s.depth(x);
            if (d<.02f) continue;
            float coverage=std::min(1.f,d*.94f);
            float a=noise(x*.13f,s.seed+71), b=noise(x*.43f,s.seed+183);
            float frost=hash(uint32_t(i)+s.seed);
            float tuft=(a-.43f)*1.45f+(b-.45f)*.94f+(frost-.5f)*.5f;
            float top=base-d-coverage*tuft;
            float lip=ground ? 0 : std::min(d*.34f,2.4f)*a*a*(.65f+b);
            float bottom=base+lip;
            float inv=1/std::max(1.f,bottom-top);
            for (int j=std::max(0,int(top*2)-2);j<h && j<bottom*2+7;++j) {
                float y=(j+.5f)*.5f;
                float z=clamp((y-top)*inv,0.f,1.f);
                float grain=hash(uint32_t(i)*0x9e3779b9u+uint32_t(j-2*above)+s.seed);
                float shade=z*z*(.62f+.31f*(1-a))+.12f*(1-b)+.19f*(.5f-grain);
                float body=clamp((y-top)*1.55f+.52f,0.f,1.f)*clamp((bottom-y)*1.4f+.44f,0.f,1.f);
                float shadow=ground ? 0 : .34f*clamp(1-(y-bottom)*.34f,0.f,1.f);
                if (y<top-.36f && grain>.94f) body=(grain-.94f)*7;
                float alpha=coverage*(body*.97f+(1-body)*shadow*clamp(y-bottom+1,0.f,1.f));
                float light=clamp(body*1.7f,0.f,1.f);
                auto channel=[&](float bright,float dark) {
                    return uint32_t(clamp(std::lerp(dark,bright,light),0.f,255.f)*alpha+.5f);
                };
                rgba[j*w+i]=(uint32_t(255*alpha+.5f)<<24)|(channel(251-79*shade,27)<<16)|
                              (channel(254-54*shade,43)<<8)|channel(258-27*shade,76);
            }
        }
    }
};
}
