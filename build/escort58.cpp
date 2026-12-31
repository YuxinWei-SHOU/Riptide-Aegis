#include <cassert>
#include <algorithm>
#include <cmath>
#include <cstdio>
struct Vector3 {float x=0,y=0,z=0;};
using V=Vector3;
V add(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
V sub(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
V mul(V a,float k){return {a.x*k,a.y*k,a.z*k};}
V up(float z){return {0,0,z};}
float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
float len(V a){return std::sqrt(dot(a,a));}
V unit(V a){float d=len(a);return d>.001f?mul(a,1/d):V{0,1,0};}
V side(V v){return unit({v.y,-v.x,0});}
// This anchor depends on translation, never on the player's yaw or camera.
V guardSpot(V leader,int slot){
    const float angle=.48f+2.39996323f*slot, radius=3.75f+.72f*(slot%3);
    return add(leader,{radius*std::cos(angle),radius*std::sin(angle),.85f+.26f*(slot%3)});
}
struct Escort{
    V anchor{};
    bool ready=false,moving=false;
    V follow(V leader,V here,int slot){
        V gap=sub(here,leader);
        const float range=std::hypot(gap.x,gap.y);
        if(!ready){anchor=leader;ready=true;}
        const float move=len(sub(leader,anchor));
        if(move>3.8f || range>7.7f || range<1.85f || std::abs(gap.z)>3.5f)moving=true;
        if(moving){
            anchor=leader;
            if(len(sub(here,guardSpot(leader,slot)))<.7f)moving=false;
        }
        return guardSpot(anchor,slot);
    }
};

struct Actor{V motion{},face{0,1,0};float blocked=0; int index=0;};
void steer(Actor& a,V delta,float top,float dt){
    float d=len(delta);
    V want=mul(unit(delta),std::min(top,d*7));
    if(a.blocked>0) want=add(up(9),mul(side(a.face),a.index?7.f:-7.f));
    a.motion=add(a.motion,mul(sub(want,a.motion),1-std::exp(-dt*13.f)));
    if(len(a.motion)*dt>d && dot(a.motion,delta)>0 && a.blocked<=0)a.motion=mul(delta,1/std::max(.001f,dt));
}

int main(){
  float sep=100,lag=0;
  for(int fps:{24,60,120}){
    Escort escorts[10]{};Actor actors[10]{};V p[10]{};V lead{};float dt=1.f/fps;
    for(int i=0;i<10;i++){
      p[i]=guardSpot(lead,i);
      for(int deg=0;deg<360;deg++){
        V target=escorts[i].follow(lead,p[i],i);assert(len(sub(p[i],target))<.001f);
      }
      for(int j=0;j<i;++j)sep=std::min(sep,len(sub(p[i],p[j])));
    }
    for(int frame=0;frame<18*fps;frame++){
      if(frame<fps*5)lead.x+=4.f*dt;
      else if(frame<fps*12){lead.y+=34*dt;lead.z+=7*dt;}
      for(int i=0;i<10;i++){
        V d=sub(escorts[i].follow(lead,p[i],i),p[i]);
        auto& a=actors[i];float n=len(d);
        if(n<.18f)a.motion={};else steer(a,d,std::clamp(4.f+2.4f*(n-2.f),4.f,95.f),dt);
        p[i]=add(p[i],mul(a.motion,dt));
        assert(std::isfinite(len(p[i])));
        lag=std::max(lag,len(sub(p[i],lead)));
        if(frame>fps*17)assert(len(sub(p[i],lead))<7.8f && len(a.motion)<.01f);
      }
    }
  }
  printf("10 guards, 360 yaw, 24/60/120 fps walk/flight/hold OK, spawn separation %.2f m; peak gap %.2f m\n",sep,lag);
  assert(sep>1.5f && lag<23.f);
}
