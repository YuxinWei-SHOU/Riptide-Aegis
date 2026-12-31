#include <algorithm>
#include <cmath>
#include <cassert>
#include <cstdio>
#include <random>
#include "airmotion64.h"
#include "strikes_pick.h"
int main(){
 using namespace rfight;
 strikes::Picker pick;strikes::Situation s{};s.reach=s.fistsOnly=true;s.smash=s.clap=s.dash=false;
 int seen=0;std::mt19937 gen(733);
 for(int i=0;i<500;++i){
  int prev=pick.last,k=pick.next(s,[&](int n){return int(gen()%n);});
  assert(k>=0 && k<=4 && k!=prev);seen|=1<<k;
 }
 assert(seen==31);
 for(double d:{.19,.32,.85,2.}){
  assert(airmotion64::approachLean(0,d)==0 && airmotion64::approachLean(d,d)==0);
  assert(airmotion64::approachLean(d*.46,d)>26 && airmotion64::approachLean(d*1.1,d)==0);
 }
 for(int fps:{24,60,120}){
  for(int k=0;k<=4;++k){
   Fighter p;
   const auto goal=airmotion64::prepare(p,kStandIn,k);
   const auto& m=kMove[k];
   for(double t=0;t<m.hit;t+=1./fps)p.step(std::min(1./fps,m.hit-t));
   const auto actual=sub(p.hand(m.on==1?0:1),p.hips);
   double gap=length(sub(actual,goal));
   printf("%d fps style %d fist %.3f %.3f %.3f error %.4f\n",fps,k,goal.x,goal.y,goal.z,gap);
   assert(std::isfinite(gap)&&gap<.03&&goal.z>.25);
  }
  for(double v:{0.,12.,75.,155.,340.,1800.})for(double dist:{.32,2.,16.,70.,132.})for(double h:{.5,2.,22.,55.,150.}){
   airmotion64::Glide g{};V catchPos{0,-h,dist};
   g.begin({0,0,v},catchPos,{0,0,1});V prev{};
   for(int i=0;i<=100;++i){V at=g.catchAt({},catchPos,i*.01);assert(at.z>=prev.z-1e-6&&at.y<=prev.y+1e-6);prev=at;}
   assert(length(sub(catchPos,prev))<1e-6);
   g.fall(h);assert(g.travel>0&&g.travel<=78.);
   for(double part:{1.,.42,.08,0.}){
    auto a=g;a.fit(g.travel*part);
    V b{0,-h,a.travel};prev={};
    for(int i=0;i<=std::ceil(a.duration*fps);++i){
     V pos=a.arc({},b,std::min(1.,i/(a.duration*fps)));
     assert(pos.z>=prev.z-1e-6&&pos.y<=prev.y+1e-6);prev=pos;
    }
    assert(std::abs(prev.z-b.z)<1e-5&&std::abs(prev.y-b.y-.27)<1e-5);
   }
  }
 }
 puts("5 punches, 500 picks and 1800 approach/descent cases OK");
}