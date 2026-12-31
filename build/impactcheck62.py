from pathlib import Path
import subprocess
s=Path('src/airmoves.inc').read_text(encoding='utf8')
test=r'''#include "rlift.h"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace rtoss;using namespace rflight;
using Vector3=V;
struct Entity{int id=0;bool valid()const{return id>0;}operator int()const{return id;}Entity(int k=0):id(k){}};
using Ped=Entity;
constexpr bool TRUE=true,FALSE=false;
double g_now=0;namespace duelfx{struct Options{int npcRecoveryMs=1600;}opt;}
int fx=0,dents=0,ring=0,cuts=0,pushes=0,kind=0;
float engine=600;
V car{},v0{};bool blocked=false;
V velocityOf(int p){return p==4?car:v0;}
V toSim(V p){return p;}V toGame(V p){return p;}
namespace game{
V coords(int k){return k==5?V{2,0,0}:k==6?V{7,0,0}:V{};}
bool exists(int){return true;}bool nativeOk(...){return true;}
std::vector<Ped> nearbyPeds(...){return {1,3,5,6};}
bool rayHit(V,V,int flags,Ped,Entity* other,V* hit,V* n){
 if(flags==1)return blocked;
 if(!kind)return false;
 *other=kind==1?0:4;*hit={};*n=blocked?V{1,0,0}:V{0,0,1};return true;
}}
namespace ENTITY{
bool IS_ENTITY_DEAD(...){return false;}int HAS_ENTITY_COLLIDED_WITH_ANYTHING(...){return false;}
void SET_ENTITY_VELOCITY(int k,V v){if(k==4)car=v;}
bool IS_ENTITY_A_VEHICLE(int k){return k==4;}
V GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(...){return {};}
void SET_ENTITY_HEALTH(...){}
}
namespace VEHICLE{
float GET_VEHICLE_ENGINE_HEALTH(...){return engine;}
void SET_VEHICLE_ENGINE_HEALTH(int,float h){engine=h;}
void SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(...){}
}
namespace vh{template<typename T>void invoke(...){dents++;engine-=90;}}
namespace PED{bool IS_PED_A_PLAYER(...){return false;}bool IS_PED_IN_ANY_VEHICLE(...){return false;}}
namespace hero{
void finishAirTear(int me,int p){assert(me==1 && p==3);cuts++;}
void shockwave(V,float speed,int p,bool thrown){assert(speed>=9 && p==3 && thrown);pushes++;}
void throwAt(int p,V,V,bool){assert(p==5);pushes++;}
bool burstLimbOf(int p,int k){if(p==3)cuts++;return true;}
}
namespace laser{void punchShock(...){ring++;}}
namespace flightsound{int sounds=0;void throwImpact(V,float x){assert(x>=0&&x<=1);++sounds;}enum {Car,Wall};void playAt(...){}void groundBlast(...){}}
namespace flightfx{void hit(V,V,float k,bool landing,double){assert(landing!=blocked && k>.4f);fx++;}}
namespace supers{bool hit(...){return false;}bool special(...){return false;}}
''' + s[s.index('struct Flung'):s.index('// Let go of:')]+s[s.index('bool neckImpact61('):s.index('void flung(')]+r'''
int main(){
 int n=0;
 for(int k:{0,1,2})for(double speed:{12.,51.,62.,104.})for(bool wall:{false,true}){
   flightsound::sounds=0;kind=k;fx=dents=ring=cuts=pushes=0;car={};v0={speed,0,0};blocked=wall;
   Flung f{3,v0,.1,0};f.neck=true;
   bool done=neckImpact61(1,f,.016);
   assert(done==bool(k));assert(flightsound::sounds==int(bool(k)));
   assert(dents==(k==2)&&fx==(k==1)&&ring==int(bool(k)));
   assert(engine==600&&length(car)<3.11);
   assert((length(car)>0)==(k==2));
   assert(cuts==int(bool(k)));
   assert(pushes==int(bool(k)));n++;
 }
 printf("%d collision paths OK including car impulse, engine, walls, single ring, wave and tear only on contact\n",n);
}
'''
Path('build/impact62.cpp').write_text(test,encoding='utf8')
Path('build/impact62.cmd').write_text(Path('build/motion61.cmd').read_text().replace('motion61','impact62'))
subprocess.run(['cmd.exe','/c',r'build\impact62.cmd'],check=True)
