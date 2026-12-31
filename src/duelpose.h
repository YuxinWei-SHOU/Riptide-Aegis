#pragma once
#include "rflight.h"
namespace duelfx {
inline void cover(rflight::Body& b){
    using namespace rflight;
    double x[kJoints];std::copy_n(kPose[p_stand],kJoints,x);
    x[j_bend]=12;x[j_headPitch]=9;x[j_Lraise]=65;x[j_Rraise]=58;
    x[j_Lswing]=-16;x[j_Rswing]=-22;x[j_LelbowOut]=38;x[j_RelbowOut]=46;
    x[j_Lelbow]=103;x[j_Relbow]=112;x[j_Lfist]=x[j_Rfist]=1;
    Body guard;solve(x,guard);
    for(int i=0;i<2;++i){
        auto leg=b.side[i];b.side[i]=guard.side[i];
        b.side[i].thigh=leg.thigh;b.side[i].calf=leg.calf;b.side[i].foot=leg.foot;b.side[i].toe=leg.toe;
    }
    b.head=guard.head;b.neck=guard.neck;
}
}
