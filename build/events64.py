from pathlib import Path
import subprocess
def part(file,start,end):
 s=Path('src/'+file).read_text(encoding='utf8')
 a=s.index(start)
 return s[a:s.index(end,a)]
c=r"""#include <algorithm>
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
"""+part('supers.cpp','void removeOne(','int bossesAlive()')+r"""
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
"""+part('flightsound.cpp','struct Bank {','IXAudio2SourceVoice* g_sonic')+r"""
IXAudio2SourceVoice fake[2][3][6];
void start(Sound which,float gain,float,Way,bool,int group){
 int active=0;auto* v=g_impact[group-1][which].take(active);
 assert(v&&!v->busy&&gain>0);v->busy=true;calls[group-1][which]++;
}
void spatial(Sound s,Vector3,float gain,float rate,int group){start(s,gain,rate,{},false,group);}
"""+part('flightsound.cpp','struct Cue {','// speed: m/s.')+r"""
}
float dot(Vector3 a,Vector3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
float len(Vector3 v){return std::sqrt(dot(v,v));}
Vector3 mul(Vector3 v,float f){return {v.x*f,v.y*f,v.z*f};}
Vector3 sub(Vector3 a,Vector3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
namespace laser{
void boom(...){}
"""+part('laser.cpp','constexpr int kLocalClouds','\n')+part('laser.cpp','struct PunchCloud {','constexpr float cloudMs')+part('laser.cpp','static void contactFx','void punchShock(')+r"""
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
"""
Path('build/events64.cpp').write_text(c,encoding='utf8')
Path('build/events64.cmd').write_text(Path('build/motion62.cmd').read_text().replace('motion62','events64'))
subprocess.run(['cmd','/c',r'build\events64.cmd'],check=True)
