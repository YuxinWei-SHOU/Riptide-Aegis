#include "rlift.h"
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
namespace {
struct Fall {
    Ped ped{};Vector3 speed{};int hp=0;
    float age=0;bool resume=false,retried=false;float retryAt=.14f;
} fall;
void restoreHP(const Fall& f){
    if(f.hp>10 && ENTITY::GET_ENTITY_HEALTH(f.ped)>0 && ENTITY::GET_ENTITY_HEALTH(f.ped)<=10)
        ENTITY::SET_ENTITY_HEALTH(f.ped,f.hp,Entity{},FALSE,FALSE);
}
void endFall(bool resume){
    const Fall f=fall;fall={};
    if(!f.ped.valid() || !game::exists(f.ped) || ENTITY::IS_ENTITY_DEAD(f.ped))return;
    restoreHP(f);
    if(PED::IS_PED_IN_ANY_VEHICLE(f.ped,FALSE,FALSE,FALSE))return;
    if(PED::IS_PED_RAGDOLL(f.ped) || f.retried || resume)TASK::CLEAR_PED_TASKS_IMMEDIATELY(f.ped,FALSE,FALSE);
    if(resume && f.resume && f.ped==game::me() && !g_broken){begin(f.ped,true);recoverPose=.55;}
}
}
bool knocked(const Ped& p){return fall.ped.valid() && fall.ped==p;}
void npcImpact(Vector3 v){
    const auto me=game::me();
    if(!game::exists(me) || planeride::active() || game::vehicle().valid() || knocked(me))return;
    if(!duelfx::opt.playerRagdoll || len(v)<=16 || duelfx::blocking || !(PED::IS_PED_HUMAN(me)&255) ||
       ENTITY::IS_ENTITY_DEAD(me) || ENTITY::IS_ENTITY_ATTACHED(me) || (!active() && !PED::IS_PED_ON_FOOT(me))){
        if(active())g_sim.vel=g_sim.vel+toSim(v);
        else ENTITY::SET_ENTITY_VELOCITY(me,mul(v,.68f));
        return;
    }
    const bool air=active() && !g_sim.ground;
    const int hp=ENTITY::GET_ENTITY_HEALTH(me);
    if(g_phase!=Phase::Off)stop();
    strike::reset();
    fall={me,v,hp,0,air,false};
    superhuman::guardFor(.45);
    PED::SET_PED_CAN_RAGDOLL(me,TRUE);
    if(player::state().noRagdoll){
        PED::SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT(me,TRUE);
        PED::CLEAR_RAGDOLL_BLOCKING_FLAGS(me,Hash(0x3FFFF & ~(1<<12)));
    }
    TASK::TASK_KNOCKED_OUT(me,0,FALSE);
    restoreHP(fall);
    ENTITY::SET_ENTITY_VELOCITY(me,v);
    ENTITY::SET_ENTITY_ANGULAR_VELOCITY(me,v3(2.5f,1.8f,-1.3f));
}
bool busy(){return g_phase!=Phase::Off || fall.ped.valid();}

void step(Ped me,float dt,bool fly_=false){
    if(fall.ped.valid()){
        if(!knocked(me) || !game::exists(me) || ENTITY::IS_ENTITY_DEAD(me) || game::vehicle().valid())return endFall(false);
        fall.age+=dt;
        restoreHP(fall);
        if(fall.age>=duelfx::opt.playerRecoveryMs*.001f || !duelfx::opt.playerRagdoll || fly_)return endFall(fall.resume && *hero::flightOn() && !fly_);
        PED::SET_PED_CAN_RAGDOLL(me,TRUE);
        if(fall.age<.09f)ENTITY::SET_ENTITY_VELOCITY(me,fall.speed);
        superhuman::guardFor(.45);
        if(fall.age>=fall.retryAt && !PED::IS_PED_RAGDOLL(me)){
            fall.retryAt=fall.age+.45f;
            fall.retried=true;
            TASK::TASK_KNOCKED_OUT(me,0,FALSE);
            restoreHP(fall);
        }
        return;
    }

}
enum {Recover};
struct Actor{float ragTime=0,guard=.79f,retryAt=.18f,scan=-1;int ragHp=250;bool physicsHit=true;Ped p{2};Vector3 motion{};
 void recoverPhysics(){physicsHit=false;rag=false;}void stop(float,int){}
};
int npc(Actor& a,float dt){
 for(int frame=1;frame<1000;frame++){
        if(a.physicsHit){
            a.ragTime+=dt;a.guard-=dt;
            
            if(a.ragHp>10 && ENTITY::GET_ENTITY_HEALTH(a.p)<=10)
                ENTITY::SET_ENTITY_HEALTH(a.p,a.ragHp,Entity{},FALSE,FALSE);
            if(a.ragTime<duelfx::opt.npcRecoveryMs*.001f && duelfx::opt.physics){
                if(a.ragTime<.09f)ENTITY::SET_ENTITY_VELOCITY(a.p,a.motion);
                if(a.ragTime>=a.retryAt && !PED::IS_PED_RAGDOLL(a.p)){
                    PED::SET_PED_CAN_RAGDOLL(a.p,TRUE);
                    TASK::TASK_KNOCKED_OUT(a.p,0,FALSE);
                    a.retryAt=a.ragTime+.35f;
                }
                continue;
            }else{
                a.recoverPhysics();a.stop(.095f,Recover);
                a.motion=up(4.8f);a.scan=0;
            }
        }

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
