#pragma once
#include "rflight.h"
namespace carry68 {
using rflight::V;
inline bool box(V a,V b,V lo,V hi,double radius){
    const double p[3]={a.x,a.y,a.z},d[3]={b.x-a.x,b.y-a.y,b.z-a.z};
    const double mn[3]={lo.x-radius,lo.y-radius,lo.z-radius},mx[3]={hi.x+radius,hi.y+radius,hi.z+radius};
    double enter=0,leave=1;
    for(int i=0;i<3;i++){
        if(std::abs(d[i])<1e-9){if(p[i]<mn[i] || p[i]>mx[i])return false;continue;}
        double u=(mn[i]-p[i])/d[i],v=(mx[i]-p[i])/d[i];if(u>v)std::swap(u,v);
        enter=std::max(enter,u);leave=std::min(leave,v);if(enter>leave)return false;
    }
    return true;
}
inline bool groundSlam(V velocity,V normal,bool water,bool charging){
    return !water && !charging && normal.y>=.62 && velocity.y<=-22 && rflight::length(velocity)>=28;
}
}
