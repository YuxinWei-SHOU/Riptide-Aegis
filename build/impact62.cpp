#include "rlift.h"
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
struct Flung { Ped who; V was; double t=0; Entity foe; bool spiked=false; V at{};bool neck=false; }; // at: last centre on the way down
bool neckImpact61(const Ped& me,Flung& f,double dt){
    V p=toSim(game::coords(f.who)),v=velocityOf(f.who),d=sub(p,f.at);
    double had=length(f.was),speed=length(v);
    if(length(d)>std::max(16.,had*(dt+.12)))return true;
    Vector3 hit{},normal{};Entity other{};
    V dir=had>.1?unit(f.was):V{0,-1,0};
    bool found=game::rayHit(toGame(f.at),toGame(p+dir*.47),1|2|16,f.who,&other,&hit,&normal);
    bool stopped=f.t>.08 && (ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING(f.who)&255) && speed<had*.65;
    if(!found && !stopped){
        if((f.t>duelfx::opt.npcRecoveryMs*.001 && supers::special(f.who)) || (f.t>.24 && speed<3 && length(d)<.035))return true;
        f.at=p;
        if(f.t<.095 && speed<had*.42 && !supers::special(f.who))ENTITY::SET_ENTITY_VELOCITY(f.who,toGame(f.was));
        else if(speed>4)f.was=v;
        return false;
    }
    if(!found){hit=toGame(p);normal=toGame(dir*(-1));}
    if(had<9)return true;
    double severity=clampd((had-18.)/65.,0,1);
    bool car=other.valid() && game::exists(other) && ENTITY::IS_ENTITY_A_VEHICLE(other);
    if(car){
        Vector3 offset=ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(other,hit);
        float health=VEHICLE::GET_VEHICLE_ENGINE_HEALTH(other);
        if(health>0 && game::nativeOk(0xA1DD317EA8FD4F29ull)){
            VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(other,TRUE);
            vh::invoke<void>(0xA1DD317EA8FD4F29ull,other,offset.x,offset.y,offset.z,float(55+severity*65),.62f,TRUE);
            if(VEHICLE::GET_VEHICLE_ENGINE_HEALTH(other)<health)VEHICLE::SET_VEHICLE_ENGINE_HEALTH(other,health);
        }
        V impulse=dir*(1.4+severity*1.7);impulse.y=clampd(impulse.y,-.25,.42);
        ENTITY::SET_ENTITY_VELOCITY(other,toGame(velocityOf(other)+impulse));
        flightsound::playAt(flightsound::Car,hit,1.f,.72f);
    }else{
        flightfx::hit(hit,normal,float(.6+.4*severity),normal.z>.4f,g_now);
        flightsound::playAt(flightsound::Wall,hit,.93f,.81f);
    }
    flightsound::throwImpact(hit,float(severity));
    if(!(length(toSim(normal))>.01))normal=toGame(V{0,1,0});
    laser::punchShock(hit,normal,true);
    hero::shockwave(toGame(toSim(hit)+toSim(normal)*.16),float(had),f.who,true);
    hero::finishAirTear(me,f.who);
    return true;
}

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
