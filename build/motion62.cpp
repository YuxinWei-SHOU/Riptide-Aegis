#include <algorithm>
#include <cmath>
#include <cassert>
#include <cstdio>
#include "rlift.h"
int main(){setbuf(stdout,nullptr);
 using namespace rtoss;using namespace rflight;
 for(int fps:{24,60,120}){
  double dt=1./fps;
  for(double scale:{.5,1.,2.1,3.})for(double max:{340.,990.,1800.}){
   rflight::Sim s{};s.speed=scale;s.maxBoost=max;s.pos.y=400;s.ground=false;
   rflight::Pilot p{};p.boost=sonicGear(scale);p.steer=true;
   Lift w{};w.phase=Lift::Phase::Hold;w.on=0;
   Lift::World e{};e.drive={0,0,gearSpeed(p.boost,max,scale)};
   for(int i=0;i<fps*6;i++){s.step(dt,p);w.step(dt,e);}
   printf("%d fps: %.1f flight %.2f carry %.2f\n",fps,max,s.vel.z,w.Cv.z);
   assert(throughSound(s.vel.z,true)&&throughSound(w.Cv.z,true));
   assert(std::abs(s.vel.z-max)<1 && std::abs(w.Cv.z-max)<1);
  }
  assert(sonicGear(1)==6 && sonicGear(2.1)==4 && gearSpeed(3,340,2.1)==252 && gearSpeed(4,340,2.1)==340);
  for(int pct=50;pct<=300;pct++){
   const double scale=pct/100.;
   for(int g=1;g<sonicGear(scale);g++)assert(!throughSound(gearSpeed(g,1800,scale),false));
   assert(throughSound(gearSpeed(sonicGear(scale),340,scale),true));
  }
  Rig female=kStandIn;
  female.h=.963;female.thigh=.418;female.calf=.415;female.arm=.272;female.fore=.263;female.fist=.094;
  female.upper={.127,-.042,-.035};
  Rig male=kStandIn;male.h=1.044;male.arm=.30;male.fore=.259;male.fist=.108;male.thigh=.446;male.calf=.425;
  male.upper={.156,-.055,-.046};
  for(auto rig:{female,male})for(auto other:{female,male}){
   Nab n{};auto body=Rag::shape(other,kDangle);n.beginDrag(rig,other,body,true);
   double kneeLo=200,kneeHi=-200,pelLo=200,pelHi=-200;
   double gap=0,spread=0,minZ=10,legs=10;
   for(int i=0;i<fps*8;i++){
    double q=i*dt;
    n.carryNeck(dt,q,clampd(q-7.,0.,1.),{12,0,33},-.45);
    auto& r=n.man;
    for(auto& p:r.p)assert(length(sub(p,n.neckGrip))<2.5);
    if(q<.8)continue;
    gap=std::max(gap,n.act.gap);
    auto wr=n.act.wrist(1,*n.bones);
    assert(length(sub(wr,n.neckGrip))<.18);
    kneeLo=std::min(kneeLo,n.act.x[j_Lknee]);kneeHi=std::max(kneeHi,n.act.x[j_Lknee]);
    pelLo=std::min(pelLo,n.act.x[j_pelvisYaw]);pelHi=std::max(pelHi,n.act.x[j_pelvisYaw]);
    for(int j:{Rag::Lwr,Rag::Rwr})spread=std::max(spread,length(sub(r.p[j],n.neckGrip)));
    legs=std::min(legs,r.p[Rag::Ran].x-r.p[Rag::Lan].x);
    for(int j:{Rag::mid,Rag::Lkn,Rag::Rkn,Rag::Lhip,Rag::Rhip})minZ=std::min(minZ,r.p[j].z-n.hips.z);
   }
   printf("grip gap %.4f wrist distance to neck %.3f ankles %.3f body clearance %.3f\n",gap,spread,legs,minZ);
   n.carryNeck(dt,8.,1.,{12,0,33},-.45);
   const auto release=sub(n.act.wrist(1,*n.bones),n.act.hips);
   const auto push=n.shotFollow66();
   const auto sweep=sub(n.act.wrist(1,push),n.act.hips);
   printf("shot put wrist from %.3f %.3f %.3f to %.3f %.3f %.3f\n",release.x,release.y,release.z,sweep.x,sweep.y,sweep.z);
   assert(sweep.x<release.x-.15 && sweep.z>release.z-.04 && sweep.y>release.y);
   assert(kneeHi-kneeLo>30 && pelHi-pelLo>30);
   assert(gap<.002 && spread<.26 && legs>.25 && minZ>.18);
   Fighter p;p.reset(rig);V target{0,0,kMove[m_dash].away*rig.h/.95};p.begin(m_dash,&target,0);
   p.step(kMove[m_dash].hit);auto hand=sub(p.hand(1),p.hips);
   printf("dash contact local %.3f %.3f %.3f\n",hand.x,hand.y,hand.z);
   assert(std::isfinite(length(hand)));
  }
 }
}

