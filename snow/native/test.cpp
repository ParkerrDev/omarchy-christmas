#include "drift.h"
#include <cassert>
#include <cstdio>
#include <numeric>

int main() {
    using namespace snow;
    size_t available=bankPixels;
    assert(reserveStrip(available,32768,640,true));
    assert(available==bankPixels-6144*166);
    size_t accepted=0;
    for (int i=0;i<10000;i++) if (reserveStrip(available,32768,640,false)) accepted++;
    assert(accepted==2 && available==bankPixels-6144*(166+2*178));
    Bank b;
    double lost=0;
    auto spill=[&](float,float m) { lost+=m; };
    auto sum=[&]{return std::accumulate(b.mass.begin(),b.mass.end(),0.);};
    b.resize(101,0,spill);
    lost+=b.deposit(21,50,50);
    assert(sum()>0 && std::abs(sum()+lost-50)<.001);
    auto runoff=lost;
    float old=b.depth(21);
    b.resize(161,60,spill);
    assert(old==b.depth(81) && b.depth(21)==0);
    b.resize(86,0,spill);
    assert(lost>runoff && std::abs(sum()+lost-50)<.001);
    for (int i=0;i<200;i++) b.evolve(.01f,10,0,14,spill);
    assert(b.speed==0 && std::abs(sum()+lost-50)<.001);
    b.evolve(.03f,4000,0,14,spill);
    assert(b.speed<0);
    double rest=sum();
    b.evolve(.03f,0,3000,14,spill);
    assert(sum()<rest && std::abs(sum()+lost-50)<.001);
    assert(corner(0,200,10)==10 && corner(15,200,10)==0);
    Grain g{0,0,0,0,2,0,0,0,80,1,10,true};
    for (int i=0;i<120;++i) g.advance(1.f/60,30,0,0,0,0,0,0);
    assert(std::abs(g.vy-80)<6 && g.x>35 && g.y>140 && g.y<170);
    for (int i=1;i<250;++i) {
        b.resize(i%2 ? 3+i : i/2+1, i%3==0?500.f:0.f, spill);
        b.deposit(1,4,14);
        b.evolve(.016f,800,100,14,spill);
        for (float m:b.mass) assert(m>=0 && std::isfinite(m));
    }
    Bank centered;
    centered.resize(180,0,spill);
    centered.deposit(88.5f,5,14);
    float peak=centered.depth(88.5f);
    centered.resize(300,60,spill);
    assert(centered.depth(148.5f)==peak);
    centered.resize(120,-90,spill);
    assert(centered.depth(58.5f)==peak);
    Bank full;
    double rejected=0;
    full.resize(501,0,spill);
    for (int i=0;i<5000;++i) rejected+=full.deposit(i%501,14,14);
    assert(std::abs(std::accumulate(full.mass.begin(),full.mass.end(),0.)+rejected-70000)<.1);
    assert(corner(10,200,35,3.5f)<corner(10,200,35,2));
    assert(corner(35,200,35,3.5f)==0);
    for (int fps:{20,30,60,120}) {
        Grain ice{0,0,0,0,2,0,0,0,80,1,0,true};
        for (int i=0;i<fps*3;++i) ice.advance(1.f/fps,0,0,0,0,0,0,0);
        assert(std::abs(ice.vy-80)<.01 && ice.y>228 && ice.y<240);
    }
    for (float width:{1.f,17.f,1599.5f,3072.f}) {
        Drift drift{width,std::min(width/3,35.f),3.5f,211,{}};
        drift.profile.resize(size_t(std::ceil(width/pitch)),24);
        Strip strip;
        strip.paint(drift,false);
        Drift changed=drift;
        auto before=strip.rgba;
        changed.profile[drift.profile.size()/2]=20;
        strip.paint(changed,false,&drift);
        Strip reference;
        reference.paint(changed,false);
        assert(strip.rgba==reference.rgba);
        assert(strip.rgba!=before);
        for (auto p:strip.rgba)
            for (int shift:{0,8,16}) assert(((p>>shift)&255)<=(p>>24));
    }
    std::puts("drag, gravity, static friction, inertia, resize, mass and corner checks passed");
}
