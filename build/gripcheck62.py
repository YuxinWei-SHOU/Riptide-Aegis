from pathlib import Path
import subprocess
s=Path("src/airmoves.inc").read_text(encoding="utf8")
def block(a,b):
 i=s.index(a);return s[i:s.index(b,i)]
assert 'if(gentle)return releaseGrip67(a,who);' in s
assert 'const bool gentle=a.move==Move::Feet && !a.committed;' in s
test=r'''#include "rlift.h"
#include "carry68.h"
#include <cassert>
#include <cstdio>
#include <vector>
namespace rt=rtoss;
using namespace rtoss;
using namespace rflight;
using Ped=int;using Entity=int;using Vector3=V;
constexpr int FALSE=0,TRUE=1;using Any=uintptr_t;
''' +block('enum class Move','// Let go of:')+r'''
struct Buttons{bool boost=false,toss=false,neck=false,faster=false,forward=false,execute=false;int top=340;double scale=2.1;};
struct Show{Body body;Q turn;V hips;};
struct TestAir{bool slam68=false;bool limp=false,wasGhost=false,wasFrozen=false,owned=false;float originalHeading=91;double screamAt=.12;bool neckBoost=false,committed=false;Way f{};Nab nab{};double k2=1,t=0,laserTime=0,gripAge=0,wind62=0,throwSpeed=0;int boostGear=0;bool man=true,toss61=false,fire61=false,b61=false;Move move=Move::Feet;Doing at=Doing::Come;V gripVel{},lastPos{};Body last{};Q lastTurn{};Ped who=3;}g_air;
V g_lookTo{0,0,1},g_drive{},g_lookFrom{},thrown{};
int lasers=0,heads=0,drops=0;bool wall=false;
std::vector<Flung> g_flung;
V toSim(V p){return p;}V toGame(V p){return p;}
bool groundProbe68=false;int impact68Count=0;
bool worldHit(int,V a,V b,V* at,V* n){
 if(groundProbe68 && a.y>=0 && b.y<=0){*at={b.x,0,b.z};*n={0,1,0};return true;}return wall;
}
using AirMove=TestAir;
bool onGround=true,specialNPC=false,freed=false,collision=false,frozen=false;
V velocity{},spin{};int ended=0,fallCount=0;
namespace game{
 V bone(int,int){return {};} V coords(int){return {6,9,4};} bool exists(int){return true;}
 V vec(double x,double y,double z){return {x,y,z};}
 bool rayHit(V start,V end,int mask,int,void*,V* at,V* normal){
  if(mask!=17)return false;assert(length(sub(start,end))<=1.36);return onGround;
 }
}
namespace ENTITY{
 int IS_ENTITY_DEAD(int){return 0;}void SET_ENTITY_HEALTH(...){assert(g_air.committed);}
 void SET_ENTITY_VELOCITY(int,V v){velocity=v;}void SET_ENTITY_ANGULAR_VELOCITY(int,V v){spin=v;}
 void SET_ENTITY_ROTATION(int,V v,int,int){assert(v.z==91);}
 void SET_ENTITY_COLLISION(int,bool c,int,int){collision=c;}
 void FREEZE_ENTITY_POSITION(int,bool b){frozen=b;}
 void SET_ENTITY_AS_NO_LONGER_NEEDED(Any e){assert(*reinterpret_cast<int*>(e)==3);freed=true;}
}
namespace flightpose{void endOther(){++ended;}}
namespace vh{template<typename T>void invoke(uint64_t key,int who,float t,int permanent){assert(key==0xF5B6A5D706FBD80Full&&who==3&&t==1&&!permanent);++fallCount;}}
namespace PED{void SET_PED_CAN_RAGDOLL(int,bool b){assert(b);}bool IS_PED_IN_ANY_VEHICLE(...){return false;}void SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(int,bool){assert(specialNPC);}}
namespace hero{int boneTag(const char*){return 0;}}
namespace optics61{void send(int i,int,int power,float* v=nullptr){assert(i==11);if(power==1){assert(v);lasers++;}}}
namespace GRAPHICS{void DRAW_LIGHT_WITH_RANGE(...){}}
namespace features{void burstHeadOf(...){heads++;}}
namespace laser{void npcBeam(int,V,V,V,bool on){if(on)lasers++;}}
void showMan(float){}
namespace supers{constexpr int capacity=10;bool special(int){return specialNPC;}bool hit(...){return false;}void throwHeld(...){}}
int screams=0;
namespace AUDIO{bool IS_ANY_SPEECH_PLAYING(int){return false;}void PLAY_PAIN(...){++screams;}}
namespace flightsound{enum {Whoosh,Blast,Punch};void play(...){}}
void rumble(...){}void flyOff(...){}void showPose(const Body&,const Q&,V,Show*){}
''' +block('void releaseGrip67',"// The game's ragdoll has them from here on.")+r'''
void letManGo(V v,V,bool){assert(g_air.committed);thrown=v;drops++;g_air.man=false;}
void endAir(){}void dropAll(V){assert(!g_air.committed);releaseGrip67(g_air,g_air.who);}
''' +r'''
void pressStep68(...){}
void impactCarry68(Ped,V,V,double,Sim&){++impact68Count;g_air.slam68=true;g_air.at=Doing::Out;}
void carrySweep68(...){}
bool g_wet=false;
'''+block('void neckStep61','void diveStep(')+r'''
bool input(Buttons in){Sim sim{};auto& a=g_air;
''' +block('    if(a.move==Move::Feet && a.at!=Doing::Out && !a.slam68){','    if (a.at == Doing::Act && a.move == Move::Lift && a.lift.held())')+r'''
return true;}
int main(){
 for(int i=0;i<32;i++){
  g_air=TestAir{};auto& a=g_air;
  a.t=.5;a.limp=true;a.at=Doing::Act;a.gripVel={0,0,340};a.toss61=true;a.wind62=.76;
  a.wasGhost=i&1;a.wasFrozen=i&2;a.owned=i&4;specialNPC=i&8;onGround=i&16;
  freed=false;velocity=spin=a.gripVel;fallCount=ended=0;
  Buttons b{};b.neck=b.toss=true;
  assert(!input(b)&&!a.committed&&!drops&&g_flung.empty());
  assert(ended==1&&length(velocity)==0&&length(spin)==0&&freed!=a.owned);
  assert(collision!=a.wasGhost&&frozen==a.wasFrozen);
  assert(fallCount==int(!onGround&&!specialNPC&&!a.wasGhost&&!a.wasFrozen));
 }
 specialNPC=false;onGround=true;
 puts("32 cancelled charge and release paths OK");
 for(int fps:{24,60,120})for(double speed:{12.,30.,60.,340.}){
  g_air=TestAir{};auto& a=g_air;groundProbe68=true;impact68Count=0;
  a.limp=true;a.at=Doing::Act;a.gripVel={0,-speed,0};a.f.o={0,7,0};
  auto points=Rag::shape(kStandIn,kDangle);a.nab.beginDrag(kStandIn,kStandIn,points,true);
  g_drive={0,-speed/36.,0};g_lookTo={0,-1,0};Buttons b{};Sim sim{};
  for(int i=0;i<fps*2 && a.at==Doing::Act;i++)neckStep61(1,1./fps,b,sim);
  assert(impact68Count==int(speed>=28));
 }
 groundProbe68=false;g_drive={};puts("12 actual downward contact paths: low-speed exclusion and one high-speed impact OK");
 for(int fps:{24,60,120})for(int mode=0;mode<3;mode++){
  g_air=TestAir{};auto& a=g_air;g_flung.clear();wall=false;drops=lasers=heads=0;
  Buttons b{};Sim sim{};double dt=1./fps;b.neck=true;
  assert(input(b)&&!a.toss61);a.t=.12;b.neck=false;assert(input(b));
  if(mode==2){
   b.neck=true;assert(!input(b)&&!a.toss61&&!drops);b.neck=false;
   b.toss=true;assert(input(b)&&!a.toss61);
  }
  a.at=Doing::Act;a.limp=true;auto body=Rag::shape(kStandIn,kDangle);a.nab.beginDrag(kStandIn,kStandIn,body,true);
  g_lookTo={1,0,0};
  auto step=[&](){assert(input(b));a.t+=dt;neckStep61(1,dt,b,sim);};
  if(mode!=2){
   b.boost=true;
   for(int i=0;i<fps*2;i++){b.faster=i<6;step();}
   assert(a.f.pitch>80 && screams>0);assert(a.boostGear==4&&a.gripVel.x>339.5&&std::abs(a.f.yaw-1.5707963)<.001&&a.man);
   b.boost=false;b.forward=true;b.faster=false;step();assert(a.boostGear==0);
   b.boost=true;step();assert(a.boostGear==1);
   wall=true;step();assert(!a.boostGear&&length(a.gripVel)==0);wall=false;
   b.execute=mode==1;b.toss=mode==0;
  }
  if(mode==2){
   b.toss=false;b.neck=true;assert(!input(b)&&!a.toss61&&!drops);
   b.neck=false;b.toss=true;
  }
  double started=a.t;
  for(int i=0;i<fps*2&&a.at==Doing::Act;i++){step();b.neck=false;b.execute=false;}
  assert(a.at==Doing::Out&&!a.man&&drops==1);
  if(mode==0)assert(a.t-started>=.999&&a.t-started<1.+1.1*dt);
  if(mode==1)assert(heads==1&&lasers>0&&g_flung.empty());
  else assert(a.wind62>=1.0&&!heads&&!lasers&&g_flung.size()==1&&g_flung[0].neck&&thrown.x>50);
  printf("%d fps, path %d OK\n",fps,mode);
 }
}
'''
Path('build/grip62.cpp').write_text(test,encoding='utf8')
Path('build/grip62.cmd').write_text(Path('build/motion61.cmd').read_text().replace('motion61','grip62'))
subprocess.run(['cmd.exe','/c',r'build\grip62.cmd'],check=True)
