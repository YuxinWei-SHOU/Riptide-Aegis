#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <memory>
#include <cstdio>
#include <iterator>
using Ped=int;using Any=uintptr_t;using ULONGLONG=unsigned long long;
constexpr bool TRUE=true,FALSE=false;
int selected=0,generation[1],pending[1],thrown[1],suits[32],kills,deleted,retired;
bool dead[32];
struct Actor{int p,index=0,target=0,motion=0,suit;void release(){}void recoverPhysics(){}void pose(...){}void stop(...){}};
std::unique_ptr<Actor> actors[1];
struct {bool active=true;int score[2];float next[2];}match;
struct {int delay=1;}opt;
namespace game{bool exists(int p){return p>0;}int me(){return 30;}int basePed(){return 31;}void deleteEntity(int){++deleted;}}
namespace PED{void SET_PED_CAN_RAGDOLL(...){}void SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(...){}}
namespace ENTITY{
 int IS_ENTITY_DEAD(int p){return dead[p];}
 void SET_ENTITY_HEALTH(int p,int h,...){assert(!h);dead[p]=true;++kills;}
 void SET_ENTITY_AS_NO_LONGER_NEEDED(Any a){int& p=*(int*)a;assert(dead[p]);p=0;++retired;}
 void SET_ENTITY_INVINCIBLE(...){}void SET_ENTITY_COLLISION(...){}void FREEZE_ENTITY_POSITION(...){}void SET_ENTITY_VELOCITY(...){}
}
namespace suitbus{void send(int,int,int suit,int p){suits[p]=suit;}}
struct Vector3 {float x,y,z;};
namespace laser{void npcBeam(int,Vector3,Vector3,Vector3,bool){}}
void removeOne(int i,bool lost=false){
    ++generation[i]; pending[i]=false;thrown[i]={};
    auto& a=actors[i];
    laser::npcBeam(i,{},{},{},false);
    if(!a) return;
    if(match.active){
        if(lost)++match.score[1-a->index];
        if(match.next[a->index]<=0)match.next[a->index]=float(opt.delay);
    }
    a->recoverPhysics();a->pose(nullptr); a->release(); 
    Ped p=a->p;
    // The costume belongs to the entity GUID, not to its reusable battle slot.
    // Keep it on a corpse until the framework loses the actual entity.
    const bool corpse=lost || (game::exists(p) && (ENTITY::IS_ENTITY_DEAD(p)&255));
    if(a->suit && !corpse)suitbus::send(3,i,0,p);
    if(p==selected)selected={};
    for(auto& other:actors)if(other && other->target==p){other->stop(.15f);other->target={};}
    if (game::exists(p) && !(p==game::me()) && !(p==game::basePed())) {
        ENTITY::FREEZE_ENTITY_POSITION(p,FALSE);
        ENTITY::SET_ENTITY_COLLISION(p,TRUE,TRUE,FALSE);
        ENTITY::SET_ENTITY_INVINCIBLE(p,FALSE);
        PED::SET_PED_CAN_RAGDOLL(p,TRUE);
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p,FALSE);
        if(corpse){
            if(!(ENTITY::IS_ENTITY_DEAD(p)&255)){
                ENTITY::SET_ENTITY_HEALTH(p,0,game::me(),FALSE,FALSE);
                ENTITY::SET_ENTITY_VELOCITY(p,a->motion);
            }
            ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&p));
        }else game::deleteEntity(p);
    }
    a.reset();
}

struct XAUDIO2_VOICE_STATE{unsigned BuffersQueued;};
constexpr int XAUDIO2_VOICE_NOSAMPLESPLAYED=1;
struct IXAudio2SourceVoice{
 bool busy=false;int stops=0;
 void GetState(XAUDIO2_VOICE_STATE* p,int){p->BuffersQueued=busy;}
 void Stop(){++stops;}void FlushSourceBuffers(){busy=false;}
};
ULONGLONG nowMs=1000;
ULONGLONG GetTickCount64(){return nowMs;}
namespace duelfx{struct {int punchSize=100,punchVolume=100;}opt;}
namespace flightsound{
enum Sound{Punch,Blast,Boom};int calls[2][3]{};
std::atomic<int> g_state{2};float g_volume=1;
struct Way{};void ready(){}
struct Bank {
    IXAudio2SourceVoice* slots[6]{};
    unsigned next=0;
    IXAudio2SourceVoice* take(int& active){
        IXAudio2SourceVoice* idle=nullptr;
        IXAudio2SourceVoice* oldest=nullptr;
        unsigned pick=next;
        for(unsigned j=0;j<std::size(slots);++j){
            unsigned i=(next+j)%std::size(slots);
            auto* v=slots[i];if(!v)continue;
            if(!oldest)oldest=v;
            XAUDIO2_VOICE_STATE state{};v->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if(state.BuffersQueued)++active;
            else if(!idle){idle=v;pick=i;}
        }
        next=(pick+1)%std::size(slots);
        if(idle)return idle;
        if(oldest){oldest->Stop();oldest->FlushSourceBuffers();}
        return oldest;
    }
} g_impact[2][3];
IXAudio2SourceVoice* g_dragVoice=nullptr;
// Gear changes can fill all six shared stereo voices before the cloud opens.

IXAudio2SourceVoice fake[2][3][6];
void start(Sound which,float gain,float,Way,bool,int group){
 int active=0;auto* v=g_impact[group-1][which].take(active);
 assert(v&&!v->busy&&gain>0);v->busy=true;calls[group-1][which]++;
}
void spatial(Sound s,Vector3,float gain,float rate,int group){start(s,gain,rate,{},false,group);}
struct Cue {Vector3 at;bool npc,flying,slam;ULONGLONG ms;};
static Cue pending[12]{};
static unsigned count=0;
void cloudHit(const Vector3& at,bool npc,bool flying,bool slam){
    if(duelfx::opt.punchVolume<=0 || g_volume<=0)return;
    ready();
    const int state=g_state.load();
    if(state==1 && count<std::size(pending))pending[count++]={at,npc,flying,slam,GetTickCount64()};
    if(state!=2)return;
    const float level=duelfx::opt.punchVolume*(flying?.01f:.0086f);
    auto cue=[&](Sound which,float gain,float rate){
        if(npc)spatial(which,at,gain*level,rate,2);
        else start(which,gain*level,rate,{},false,1);
    };
    cue(Blast,slam?1.30f:npc?.99f:1.21f,slam?.88f:flying?1.08f:1.17f);
    if(!slam)cue(Boom,npc?.44f:.58f,flying?.96f:1.09f);
}


}
float dot(Vector3 a,Vector3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
float len(Vector3 v){return std::sqrt(dot(v,v));}
Vector3 mul(Vector3 v,float f){return {v.x*f,v.y*f,v.z*f};}
Vector3 sub(Vector3 a,Vector3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
namespace laser{
void boom(...){}
constexpr int kLocalClouds=3,kNpcClouds=4,kClouds=kLocalClouds+kNpcClouds;struct PunchCloud { Vector3 at{},axis{}; ULONGLONG born=0; float radius=0; };
PunchCloud punches[kClouds]{};
static void contactFx(Vector3 at,Vector3 direction,bool flying,bool slam,bool npc){
    const float mag=len(direction);
    if(!(mag>.001f) || !std::isfinite(mag+at.x+at.y+at.z))return;
    const Vector3 axis=mul(direction,1.f/mag);
    const auto ms=GetTickCount64();
    const int first=npc?kLocalClouds:0,limit=npc?kClouds:kLocalClouds;
    PunchCloud* slot=&punches[first];
    for(int i=first;i<limit;i++){
        auto& p=punches[i];
        if(p.radius>0 && ms-p.born<85 && len(sub(at,p.at))<1.35f && dot(axis,p.axis)>.65f)return;
        if(!p.radius || (slot->radius && p.born<slot->born))slot=&p;
    }
    const float radius=slam?3.6f:flying?2.75f:2.15f;
    if(duelfx::opt.punchSize>0)
        *slot={at,axis,ms,radius*duelfx::opt.punchSize*.01f};
    flightsound::cloudHit(at,npc,flying,slam);
}
void impactBoom(const Vector3& at,const Vector3& way,float age,bool npc){
    boom(at,way,age);
    flightsound::cloudHit(at,npc,true,false);
}

}
int main(){
 for(int p=1;p<=12;p++){
  auto& a=actors[0];a=std::make_unique<Actor>();a->p=p;a->suit=(p-1)%4+1;
  suitbus::send(3,0,a->suit,p);
  dead[p]=p>4&&p<=8;removeOne(0,p<=8);
  assert(!a);
  for(int j=1;j<=p;++j)assert(suits[j]==(j<=8?(j-1)%4+1:0));
 }
 assert(kills==4&&deleted==4&&retired==8&&match.score[1]==8);
 puts("4 outfits: lethal damage, already dead, respawn in same slot and dismissal OK");
 using namespace flightsound;
 for(int i=0;i<2;i++)for(int s=0;s<3;s++)for(int v=0;v<6;v++)g_impact[i][s].slots[v]=&fake[i][s][v];
 Vector3 d{0,1,0};
 for(int i=0;i<20;i++){
  for(int j=0;j<7;j++){
   Vector3 p{float(3*j),0,0};
   for(int n=0;n<2;n++)laser::contactFx(p,d,true,false,j>=3);
  }
  nowMs+=90;
 }
 assert(calls[0][Blast]==60&&calls[1][Blast]==80&&calls[0][Boom]==60&&calls[1][Boom]==80);
 laser::contactFx({},d,true,true,true);assert(calls[1][Blast]==81&&calls[1][Boom]==80);
 laser::impactBoom({},d,.08f,false);assert(calls[0][Blast]==61&&calls[0][Boom]==61);
 duelfx::opt.punchVolume=0;laser::impactBoom({},d,.08f,false);assert(calls[0][Blast]==61);
 puts("140 impact cues, 140 duplicate contacts suppressed, saturated voices, slam, clash and mute OK");
}
