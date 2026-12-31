from pathlib import Path
import subprocess
s=Path("src/rfly.cpp").read_text(encoding='utf8')
n=Path("src/supers.cpp").read_text(encoding='utf8')
def part(text,start,end):
 a=text.index(start)
 return text[a:text.index(end,a)]
c=r"""#include "rlift.h"
#include <cassert>
#include <cstdio>
using Vector3=rflight::V;using Hash=unsigned;
struct Ped{int id=0;bool valid()const{return id>0;}bool operator==(Ped p)const{return id==p.id;}};
using Entity=Ped;
bool rag=false,vehicle=false,dead=false,enabled=true,g_broken=false;
double recoverPose=0;
int hp=250,fallCount=0,resumes=0;
constexpr bool TRUE=true,FALSE=false;
enum class Phase{Off,Flying};
Phase g_phase=Phase::Flying;
rflight::Sim g_sim;
bool active(){return g_phase==Phase::Flying;}
void stop(){g_phase=Phase::Off;}
void begin(Ped,bool){g_phase=Phase::Flying;resumes++;}
double len(Vector3 a){return rflight::length(a);}
Vector3 mul(Vector3 a,float k){return a*k;}
Vector3 toSim(Vector3 a){return a;}
Vector3 v3(float x,float y,float z){return {x,y,z};}
Vector3 up(float z){return {0,0,z};}
namespace game{Ped me(){return {1};}bool exists(Ped p){return p.valid();}Ped vehicle(){return {::vehicle?3:0};}}
namespace ENTITY{
bool IS_ENTITY_DEAD(Ped){return dead;}
bool IS_ENTITY_ATTACHED(Ped){return false;}
int GET_ENTITY_HEALTH(Ped){return hp;}
void SET_ENTITY_HEALTH(Ped,int h,Entity,bool,bool){hp=h;}
void SET_ENTITY_VELOCITY(Ped,Vector3){}
void SET_ENTITY_ANGULAR_VELOCITY(Ped,Vector3){}
}
namespace PED{
bool IS_PED_RAGDOLL(Ped){return rag;}
int IS_PED_HUMAN(Ped){return 1;}
bool IS_PED_ON_FOOT(Ped){return true;}
bool IS_PED_IN_ANY_VEHICLE(...){return vehicle;}
void SET_PED_CAN_RAGDOLL(...){}
void SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT(...){}
void CLEAR_RAGDOLL_BLOCKING_FLAGS(...){}
}
namespace TASK{
void TASK_KNOCKED_OUT(Ped,int,bool){rag=true;hp=10;fallCount++;}
void CLEAR_PED_TASKS_IMMEDIATELY(...){rag=false;}
}
namespace duelfx{struct Options{bool playerRagdoll=true,physics=true;int npcRecoveryMs=1600,playerRecoveryMs=1050;}opt;bool blocking=false;}
namespace player{struct State{bool noRagdoll=true;};State state(){return {};}}
namespace planeride{bool active(){return false;}}
namespace hero{bool* flightOn(){return &enabled;}}
namespace strike{void reset(){}}
namespace superhuman{void guardFor(double){}}
""" +part(s,'namespace {\nstruct Fall','void aiming(bool on)')+r"""
void step(Ped me,float dt,bool fly_=false){
"""+part(s,'    if(fall.ped.valid()){','    if (g_phase == Phase::Flying) return fly')+r"""
}
enum {Recover};
struct Actor{float ragTime=0,guard=.79f,retryAt=.18f,scan=-1;int ragHp=250;bool physicsHit=true;Ped p{2};Vector3 motion{};
 void recoverPhysics(){physicsHit=false;rag=false;}void stop(float,int){}
};
int npc(Actor& a,float dt){
 for(int frame=1;frame<1000;frame++){
"""+part(n,'        if(a.physicsHit){','        PED::SET_PED_CAN_RAGDOLL(a.p,FALSE);')+r"""
 return frame;
 }
 return -1;
}
int main(){
 for(int fps:{24,60,120}){
  float dt=1.f/fps;
  for(int ms:{400,1600,6000}){
   duelfx::opt.npcRecoveryMs=ms;
   Actor a;rag=false;
   int f=npc(a,dt);
   assert(f>0 && std::abs(f*dt-ms*.001)<dt+.0002 && !a.physicsHit && a.motion.z>4);
  }
  for(int ms:{400,1050,3000,6000})for(int mode=0;mode<8;mode++){
   duelfx::opt.playerRecoveryMs=ms;
   fall={};resumes=fallCount=0;enabled=true;hp=250;rag=vehicle=dead=false;
   g_phase=mode==1?Phase::Off:Phase::Flying;g_sim.ground=false;
   duelfx::opt.playerRagdoll=mode!=2;duelfx::blocking=mode==3;
   npcImpact({0,mode==4?8.:38.,10});
   if(mode>=2&&mode<=4){assert(!rag&&!fallCount&&active());continue;}
   assert(rag&&hp==250&&knocked({1})&&!active());
   npcImpact({1,30,0});assert(fallCount==1);
   if(mode==5)enabled=false;
   if(mode==6)vehicle=true;
   if(mode==7)rag=false;
   int i=0;
   while(fall.ped.valid() && i<7*fps){step({1},dt);i++;}
   if(mode!=6)assert(std::abs(i*dt-ms*.001)<dt+.0002);
   assert(!fall.ped.valid() && hp==250 && resumes==int(mode==0||mode==7));
   if(resumes)assert(recoverPose==.55);
   if(mode==7)assert(fallCount==2);
  }
  printf("%d fps: NPC timers, player 400/1050/3000/6000ms, player air/ground, blocked, disabled, light hit, flight disabled, vehicle, recovery retry OK\n",fps);
 }
}
"""
Path("build/recovery63.cpp").write_text(c,encoding="utf8")
Path("build/recovery63.cmd").write_text(Path("build/motion62.cmd").read_text().replace("motion62","recovery63"))
subprocess.run(["cmd","/c",r"build\recovery63.cmd"],check=True)
