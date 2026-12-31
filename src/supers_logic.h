#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace supers {
enum Skill { Beam, Punch, Rush, Clap, Smash, Pierce, Tear, Spike, Swat, Toss, Dive, Leap, Total, Idle };
struct Life {
    float hp=0;
    int cap=0;
    void heal(int n) { hp=float(cap=n); }
    void resize(int n) { if (cap!=n) { hp=cap?hp*n/cap:float(n); cap=n; } }
    void take(float n) { hp=std::max(0.f,hp-std::max(0.f,n)); }
};
struct Brain {
    float cool[Total]{};
    int last=Idle;
    uint32_t seed=1;
    float roll() { seed=seed*1664525u+1013904223u; return float(seed>>8)/16777216.f; }
    void step(float dt) { for(auto& t:cool) t=std::max(0.f,t-dt); }
    void used(Skill k) {
        static const float wait[Total]={4,.65f,2.6f,4,4,5,7,6,4,5,6,3};
        last=k; cool[k]=wait[k];
    }
    Skill pick(float d,bool car,bool floor,bool aerial,int style,const bool* allow) {
        float best=0;
        Skill result=Idle;
        for(int i=0;i<Total;i++) {
            if (!allow[i] || cool[i]>0) continue;
            if (car && (i==Tear || i==Swat)) continue;
            if (!floor && (i==Dive || i==Spike || i==Smash || i==Leap)) continue;
            if (aerial && (i==Dive || i==Smash || i==Leap)) continue;
            if (d>95 && i!=Rush && i!=Pierce) continue;
            if (d>45 && i!=Rush && i!=Pierce && i!=Beam && i!=Leap) continue;
            float w=1;
            if (i==Punch && d<4) w=2.2f;
            if (i==Beam) w=style==2?5.f:d>17?2.f:.7f;
            if (i==Rush || i==Pierce) w=d>10?1.7f:.8f;
            if (style==1 && (i==Rush || i==Punch || i==Clap || i==Smash)) w*=2;
            if (style==3 && i>=Tear && i<=Toss) w*=3;
            if (i==last) w*=.2f;
            const float score=w/(.03f-std::log(std::max(.00001f,roll())));
            if (score>best) best=score,result=Skill(i);
        }
        return result;
    }
};
inline bool corridor(float along,float lateralSq,float reach,float width) {
    return along>=0 && along<=reach && lateralSq<=width*width;
}
}
