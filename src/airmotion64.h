#pragma once
#include "rride.h"
namespace airmotion64 {
using namespace rflight;
using rfight::sub;
using rride::unit;
inline double approachLean(double elapsed,double duration){
    const double u=clampd(elapsed/std::max(.001,duration),0.,1.);
    const double peak=27.+21.*smooth(.2,.85,duration);
    return peak*smooth(0.,.38,u)*(1.-smooth(.50,1.,u));
}
inline V prepare(rfight::Fighter& punch,const rfight::Rig& rig,int style){
    const auto& m=rfight::kMove[style];
    punch.reset(rig);
    V target{0,0,1.12*rig.h/.95};
    punch.begin(style,&target,0);
    auto preview=punch;
    preview.step(m.hit);
    return sub(preview.hand(m.on==1?0:1),preview.hips);
}
struct Glide {
    V direction{},incoming{};
    double approach=0,catchSpeed=0,duration=0,travel=0,slide=0,entry=0,exit=0;
    void begin(V v,V to,V aim){
        double speed=std::hypot(v.x,v.z),dist=length(to);
        V lateral=speed>.01?V{v.x/speed,0,v.z/speed}:aim;
        double weight=.90*clampd((speed-6.)/42.,0.,1.);
        direction=dot(lateral,aim)>.0?unit(lateral*weight+aim*(1.-weight)):aim;
        catchSpeed=clampd(17.+speed*.60+dist*.12,17.,110.);
        approach=clampd(.085+dist/(85.+std::min(120.,speed*.65)),.08,1.8);
        double avg=dist/approach;
        incoming=dot(v,to)>0?v*std::min(1.,std::min(260.,1.72*avg)/std::max(.01,length(v))):V{};
        const double forward=dot(incoming,direction);
        const double cap=1.72*std::max(0.,dot(to,direction))/approach;
        if(forward>cap)incoming=incoming+direction*(cap-forward);
        incoming.y=clampd(incoming.y,-std::max(0.,-to.y)*1.6/approach,std::max(0.,to.y)*1.6/approach);
        catchSpeed=std::min(catchSpeed,1.12*std::max(0.,dot(to,direction))/approach);
    }
    V catchAt(V a,V b,double u)const{
        const double t=1-u;
        return a+sub(b,a)*(u*u*(3-2*u))+incoming*(approach*u*t*t)+direction*(-approach*catchSpeed*t*u*u);
    }
    void fall(double height){
        duration=.29+std::min(2.1,std::max(0.,height-1.5)/48.)+.00135*catchSpeed;
        slide=clampd(22.+.20*catchSpeed,24.,42.);
        travel=duration*(catchSpeed+slide)*.5;
        // Long drops shed excess approach speed before the slide.
        travel=std::min(travel,78.);
        fit(travel);
    }
    void fit(double d){
        travel=d;
        const double avg=d/duration;
        entry=std::min(catchSpeed,1.85*avg);exit=std::min(slide,1.85*avg);
        if(entry+exit>2.85*avg && avg>0){double k=2.85*avg/(entry+exit);entry*=k;exit*=k;}
        slide=std::max(12.,exit);
    }
    V arc(V a,V b,double u)const{
        double t=1-u;
        double s=travel>.001?u*u*(3-2*u)+duration*(entry*u*t*t-exit*t*u*u)/travel:0.;
        V p=a+sub(b,a)*s;
        p.y=a.y-(a.y-b.y-.27)*u*u*(1.65-.65*u);
        return p;
    }
    double slideSpeed(double u)const{return slide+(14.-slide)*clampd(u,0.,1.);}
};
}
