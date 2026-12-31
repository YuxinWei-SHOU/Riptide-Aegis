from pathlib import Path
s=Path('src/airmoves.inc').read_text(encoding='utf8')
def block(a,b):
 start=s.index(a);return s[start:s.index(b,start)]
hero=Path('src/hero.cpp').read_text(encoding='utf8')
bump=hero[hero.index('void bumpAside('):hero.index('void throwAt(')]
test=r'''#include "rlift.h"
#include "carry68.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <map>
using namespace rflight;using namespace rtoss;
namespace rt=rtoss;
using Vehicle=int;using Ped=int;using Entity=int;using Vector3=V;namespace engine{using Vec3=V;}
constexpr bool FALSE=false,TRUE=true;constexpr int VH_WORLD_OBJECTS=3;
std::map<int,V> pos;std::map<int,int> proof;
bool special=false,blocked=false,staticProp=false;double g_now=0,g_shake=0;
int released=0,fx=0,waveCount=0,finish=0,propsFx=0,blast=0,launches=0;std::vector<int> pushed;
int scans=0,protectedPairs=0;double carSpeed=0;
namespace game{
 bool exists(int p){return p>0;}V coords(int p){return pos[p];}int modelOf(int p){return p;}
 std::vector<int> nearbyPeds(float,int n){++scans;assert(n==24);return {1,3,4,5,6};}
 std::vector<int> nearbyVehicles(float,int n){++scans;assert(n==16);return {7,8};}
 bool rayHit(V,V,int mask,int,int* e,void*,void*){if(mask==1)return blocked;*e=9;return true;}
}
namespace supers{bool special(int){return ::special;}}
constexpr int kTaskKnockedOut=1,kSetEntityDynamic=2,kActivatePhysics=3;
namespace vh{template<class T,class... A>void invoke(int op,int e,A...){assert(op==1?e==4:e==7 || e==9);}}
namespace ENTITY{
 int IS_ENTITY_DEAD(int){return 0;}
 void SET_ENTITY_VELOCITY(int p,V v){assert(v.y>0 && length(v)<25 && std::isfinite(length(v)));pushed.push_back(p);++launches;}
 void FREEZE_ENTITY_POSITION(int,bool){assert(false);}
 void SET_ENTITY_COORDS_NO_OFFSET(int p,V at,bool x,bool y,bool z,float){assert(p==3 && !x && !y && !z);pos[p]=at;}
 void SET_ENTITY_ROTATION(int p,V,int,bool){assert(p==3);}
 int GET_ENTITY_PROOFS(int p){return proof[p];}void SET_ENTITY_PROOFS(int p,int n,bool){proof[p]=n;}
 bool _IS_ENTITY_FROZEN(int p){return p==6;}bool IS_ENTITY_ATTACHED(int p){return p==8;}
 bool IS_ENTITY_STATIC(int){return staticProp;}bool IS_ENTITY_A_MISSION_ENTITY(int){return false;}
 V GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(int e,V p){return sub(p,pos[e]);}
 void SET_ENTITY_NO_COLLISION_ENTITY(int a,int b,bool frame){assert(frame && (a==1 || a==3) && b!=3 && b!=1);++protectedPairs;}
 int IS_ENTITY_AN_OBJECT(int e){return e==9;}int IS_ENTITY_A_PED(int e){return e<=6;}int IS_ENTITY_A_VEHICLE(int e){return e==7 || e==8;}
 double GET_ENTITY_SPEED(int e){return e==7?carSpeed:0;}
}
namespace PED{bool IS_PED_HUMAN(int){return true;}bool IS_PED_RAGDOLL(int){return false;}void SET_PED_CAN_RAGDOLL(int p,bool){assert(p==4);}int IS_PED_A_PLAYER(int p){return p==5;}bool IS_PED_IN_ANY_VEHICLE(int,bool,bool,bool){return false;}}
namespace fun{bool fairTarget(int){return true;}}
namespace planeride{bool controlling(int p){return p==3;}}
namespace hitbox{bool bounds(int p,V* lo,V* hi){*lo=p==7?V{-1,-2,-.5}:V{-.4,-.4,-1};*hi=p==7?V{1,2,1.6}:V{.4,.4,1};return true;}}
namespace hero{
'''+bump+r'''
 void finishDive(int,int p,V){assert(proof[p]==37);++finish;}
 void shockwave(V,float,int,bool){++waveCount;}void npcProps(V,int){++propsFx;}
}
namespace flightfx{enum class DustAudio{Silent};void hit(V,V,float,bool,double,float,DustAudio){++fx;}}
namespace flightsound{void groundBlast(float,float,float){++blast;}}
namespace util{void log(...){} }
void rumble(...){}
V toSim(V p){return p;}V toGame(V p){return p;}
''' +block('enum class Move','struct Flung')+block('struct NeckSafety68','struct AirMove')+r'''
struct AirMove{
 NeckSafety68 neckSafety;bool slam68=false,committed=false,neckBoost=false,man=true;
 double slamAge68=0,slamSpeed68=0,crowdAt=-1,k2=1;int boostGear=1;Ped who=3;
 V slamPoint68{},slamNormal68{},gripVel{},lastPos{};Body last{};Q lastTurn{};Way f;rt::Nab nab;
 Move move=Move::Feet;V heldOffset{};V crowdOrigin{};std::vector<Ped> crowd,traffic;struct Bump68{Entity who;double until;};std::vector<Bump68> bumps68;Doing at=Doing::Act;
}g_air;
namespace flightpose{struct Fit{V hips{};};bool ok=true;bool showOther(int,Body,float,Fit* fit){fit->hips={.08,.1,.03};return ok;}}
void turnTo(V*,Q){}
using rfight::Fighter;
'''+block('void showLimp(', 'void showMan(')+r'''
struct Show{Body body;Q turn;V hips;};
void showPose(const Body& b,Q q,V h,Show* out){*out={b,q,g_air.f.out(h)};}
void showMan(float){for(auto p:g_air.nab.man.p)assert(p.y>=g_air.nab.ground[0]+.119);}
void letManGo(V,V,bool){g_air.neckSafety.release();g_air.man=false;++released;}
void flyOff(Sim&,const double*,const double*,V,V,double,double){}
'''+block('// Sweep both bodies','void neckStep61')+r'''
struct V3{float x=0,y=0,z=0;};
V3 operator+(V3 a,V3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
V3 operator-(V3 a,V3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
V3 operator*(V3 a,float b){return {a.x*b,a.y*b,a.z*b};}
float len(V3 p){return std::sqrt(p.x*p.x+p.y*p.y+p.z*p.z);}
#include "../native/source/framework/clothmotion68.h"
int main(){
 for(int fps:{24,30,60,120,240}){
  float dt=1.f/fps;V3 v{},pull{};
  for(int i=0;i<fps;i++)v=clothVelocity68(v,V3{340*dt,0,0},dt,pull);
  assert(v.x>339.9 && v.y==0);
  for(int i=0;i<fps;i++)v=clothVelocity68(v,V3{0,-340*dt,0},dt,pull);
  assert(std::abs(v.x)<.001 && v.y<-339.9);
  for(int i=0;i<fps;i++)v=clothVelocity68(v,{},dt,pull);
  assert(len(v)<.001);
  v=clothVelocity68({340,0,0},{5000,0,0},dt,pull);assert(len(v)==0);
  printf("%d fps: cloth speed, 90-degree turn, stop and teleport OK\n",fps);
 }
 assert(carry68::box({-20,0,0},{20,0,0},{-1,-1,-1},{1,1,1},.8));
 assert(!carry68::box({-20,4,0},{20,4,0},{-1,-1,-1},{1,1,1},.8));
 assert(carry68::groundSlam({0,-60,0},{0,1,0},false,false));
 assert(!carry68::groundSlam({0,-10,0},{0,1,0},false,false));
 assert(!carry68::groundSlam({60,0,0},{0,1,0},false,false));
 assert(!carry68::groundSlam({0,-60,0},{1,0,0},false,false));
 assert(!carry68::groundSlam({0,-60,0},{0,1,0},true,false));
 assert(!carry68::groundSlam({0,-60,0},{0,1,0},false,true));
 pos={{1,{-10,0,0}},{3,{-10,0,0}},{4,{0,0,0}},{5,{0,0,0}},{6,{0,0,0}},{7,{5,0,0}},{8,{0,0,0}},{9,{2,0,0}}};
 carrySweep68(1,{-10,0,0},{10,0,0},{340,0,0},{},{},false);
 assert(pushed==std::vector<int>({4,7,9}));carrySweep68(1,{-10,0,0},{10,0,0},{340,0,0},{},{},false);assert(launches==3);
 g_now=.6;blocked=true;carrySweep68(1,{-10,0,0},{10,0,0},{340,0,0},{},{},false);assert(launches==3);blocked=false;
 puts("swept ped, vehicle, object, exclusions, cooldown and wall occlusion OK");
 g_now=1;scans=0;int pairs=protectedPairs;
 for(int i=0;i<120;i++){
    g_now=1+i/120.;carrySweep68(1,{0,0,4},{0,0,4},{},{0,0,0},{0,0,0},true);
 }
 assert(launches==3 && protectedPairs>=pairs+240 && scans<=20);
 printf("120 stationary frames, %d local list refreshes, adjacent pedestrian protected, no push\n",scans/2);
 carSpeed=25;g_now=3;carrySweep68(1,{4,0,0},{4,0,0},{},{0,0,0},{0,0,0},true);
 assert(launches==4 && pushed.back()==7);pairs=protectedPairs;
 g_now=3.02;carrySweep68(1,{4,0,0},{4,0,0},{},{0,0,0},{0,0,0},true);
 assert(launches==4 && protectedPairs>pairs);
 g_now=4;carSpeed=0;carrySweep68(1,{-5,0,6},{5,0,6},{20,0,0},{-5,0,0},{5,0,0},true);
 assert(launches==7);
 puts("moving vehicle at idle, continued protection on cooldown and separate captive sweep OK");
 proof[3]=37;g_air.neckSafety.begin(3);assert(proof[3]==0xffff);g_air.neckSafety.release();assert(proof[3]==37);
 auto measured=rt::kStandIn;
 measured.h=1.044;measured.ankle=.086;measured.hip={.093,-.094,.02};measured.ball={.006,-.061,.145};
 measured.thigh=.446;measured.calf=.425;measured.arm=.300;measured.fore=.259;measured.fist=.108;
 measured.clav={.046,.075,-.026};
 for(const auto& rig:{rt::kStandIn,measured})for(int fps:{24,60,120}){
  g_air=AirMove{};auto& a=g_air;
  auto points=rt::Rag::shape(rt::kStandIn,rt::kDangle);a.nab.beginDrag(rig,rt::kStandIn,points,true);
  flightpose::ok=true;showLimp(3,a.nab.man,a.f,1,true);V first=pos[3];
  a.f.o={6,-4,12};flightpose::ok=false;showLimp(3,a.nab.man,a.f,1,true);
  assert(length(sub(pos[3],first+a.f.o))<1e-6);flightpose::ok=true;
  proof[3]=37;a.neckSafety.begin(3);int before=finish;
  Sim sim;impactCarry68(1,{4,0,5},{0,1,0},70,sim);
  assert(a.slam68 && a.committed && !a.man && !a.boostGear && proof[3]==37);
  assert(finish==before+1 && a.f.pitch==0);
  double age=0;while(a.at==Doing::Act && age<1){pressStep68(1,1./fps,sim);age+=1./fps;assert(std::isfinite(length(a.nab.hips)));
   const rt::Rag own(rig,*a.nab.bones,a.nab.hips,{});
   auto& n=a.nab;using R=rt::Rag;
   double floor=n.ground[0],height=n.hips.y-floor;
   auto bend=[&](int i){return std::acos(clampd(dot(unit(sub(own.p[R::Lkn+i],own.p[R::Lhip+i])),unit(sub(own.p[R::Lan+i],own.p[R::Lkn+i]))),-1,1))/kD;};
   if(fps==24 && (age<.05 || (age>.4 && age<.45) || age>.85))
    printf("t %.3f hips %.3f knees %.1f %.1f ankle %.3f %.3f wrist %.3f gap %.3f torso dz %.3f knee y %.3f\n",age,height,bend(0),bend(1),own.p[R::Lan].y-floor,own.p[R::Ran].y-floor,own.p[R::Rwr].y-floor,n.act.gap,own.p[R::mid].z-n.hips.z,own.p[R::Rkn].y-floor);
   assert(height<rig.h*.58 && height>rig.h*.44 && bend(0)>90 && bend(1)>90);
   assert(own.p[R::Rkn].y>floor && own.p[R::Rkn].y<floor+.23);
   assert(n.act.gap<.015 && own.p[R::Rwr].y<floor+.45);
   assert(std::abs(own.p[R::Lan].y-floor-rig.ankle)<.002 && own.p[R::Ran].y>floor);
   assert(own.p[R::Rsh].z-n.hips.z>.26);
   assert(std::abs(a.f.out(n.neckGrip).y-.21*n.act.k)<1.e-6);}
  assert(a.at==Doing::Out && age>=.86 && age<.86+1.1/fps && finish==before+1);
 }
 assert(released==6 && waveCount==6 && fx==6 && blast==6 && propsFx==6);
 puts("proof restore and single slam effect at 24/60/120 fps OK");
}
'''
Path('build/carry68_test.cpp').write_text(test,encoding='utf8')
Path('build/carry68_test.cmd').write_text(Path('build/motion61.cmd').read_text().replace('motion61','carry68_test'))
import subprocess
subprocess.run(['cmd.exe','/c',r'build\carry68_test.cmd'],check=True)
