#include "rlift.h"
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
void bumpAside(const Entity& e,Vector3 v){
    if(!game::exists(e) || planeride::controlling(Ped(e)) || supers::special(e))return;
    if(ENTITY::IS_ENTITY_A_PED(e)&255){
        if(!(PED::IS_PED_HUMAN(e)&255) || (PED::IS_PED_IN_ANY_VEHICLE(e,FALSE,FALSE,FALSE)&255))return;
        if(!(PED::IS_PED_RAGDOLL(e)&255) && !(ENTITY::IS_ENTITY_DEAD(e)&255)){
            PED::SET_PED_CAN_RAGDOLL(e,TRUE);
            vh::invoke<void>(kTaskKnockedOut,e,1.f,FALSE);
        }
    }else{
        vh::invoke<void>(kSetEntityDynamic,e,TRUE);
        vh::invoke<void>(kActivatePhysics,e);
    }
    ENTITY::SET_ENTITY_VELOCITY(e,v);
}

 void finishDive(int,int p,V){assert(proof[p]==37);++finish;}
 void shockwave(V,float,int,bool){++waveCount;}void npcProps(V,int){++propsFx;}
}
namespace flightfx{enum class DustAudio{Silent};void hit(V,V,float,bool,double,float,DustAudio){++fx;}}
namespace flightsound{void groundBlast(float,float,float){++blast;}}
namespace util{void log(...){} }
void rumble(...){}
V toSim(V p){return p;}V toGame(V p){return p;}
enum class Move { None, Tail, Ram, Hammer, Swat, Feet, Lift, Tear, Spike, Dive, Count };
enum class Doing { Off, Come, Act, Out, Rush };  // flying up to it, at it, over into flying again

struct Way {  // where a move happens: its own frame in the world, turned about the upright only
    V o;
    double yaw = 0;
    double pitch=0;
    Q q() const { return pitch==0?rt::turnY(yaw):rflight::mul(rt::turnY(yaw),rflight::axis({1,0,0},pitch)); }
    V dir(const V& v) const { return rot(q(), v); }
    V out(const V& v) const { return o + dir(v); }
    V dirIn(const V& v) const { return rot(conj(q()), v); }
    V in(const V& v) const { return dirIn(sub(v, o)); }
    Q turnIn(const Q& t) const { return rflight::mul(conj(q()), t); }
};
struct NeckSafety68 {
    Ped who{};int proofs=0;bool active=false;
    void begin(const Ped& p){
        release();if(supers::special(p) || !game::exists(p))return;
        who=p;proofs=int(ENTITY::GET_ENTITY_PROOFS(p));active=true;
        ENTITY::SET_ENTITY_PROOFS(p,0xFFFF,FALSE);
    }
    void release(){
        if(active && game::exists(who))ENTITY::SET_ENTITY_PROOFS(who,proofs,FALSE);
        active=false;who={};
    }
};

struct AirMove{
 NeckSafety68 neckSafety;bool slam68=false,committed=false,neckBoost=false,man=true;
 double slamAge68=0,slamSpeed68=0,crowdAt=-1,k2=1;int boostGear=1;Ped who=3;
 V slamPoint68{},slamNormal68{},gripVel{},lastPos{};Body last{};Q lastTurn{};Way f;rt::Nab nab;
 Move move=Move::Feet;V heldOffset{};V crowdOrigin{};std::vector<Ped> crowd,traffic;struct Bump68{Entity who;double until;};std::vector<Bump68> bumps68;Doing at=Doing::Act;
}g_air;
namespace flightpose{struct Fit{V hips{};};bool ok=true;bool showOther(int,Body,float,Fit* fit){fit->hips={.08,.1,.03};return ok;}}
void turnTo(V*,Q){}
using rfight::Fighter;
void showLimp(const Ped& who, const rt::Rag& r, const Way& f, double much, bool freeze) {  // our own limp body on their bones
    const Q whole = rflight::mul(f.q(), r.bones.pelvis);
    rflight::Body b = r.bones;
    Fighter::turnBody(b, conj(r.bones.pelvis));
    flightpose::Fit fit;
    const bool grip=g_air.move==Move::Feet && g_air.man && g_air.who==who;
    if(flightpose::showOther(who,b,float(much),&fit)){
        if(grip)g_air.heldOffset=fit.hips;
    }else if(grip)fit.hips=g_air.heldOffset;
    else return;
    const Vector3 right = toGame(rot(whole, {-1, 0, 0})), ahead = toGame(rot(whole, {0, 0, 1})), up = toGame(rot(whole, {0, 1, 0})), h = fit.hips;
    const V at = sub(f.out(r.hips), toSim(right) * h.x + toSim(ahead) * h.y + toSim(up) * h.z);
    Vector3 turn;
    turnTo(&turn, whole);
    // The grip already froze this actor and disabled collision once at pickup.
    if(freeze && !grip)ENTITY::FREEZE_ENTITY_POSITION(who,TRUE);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(who,toGame(at),FALSE,FALSE,FALSE,0.f);
    ENTITY::SET_ENTITY_ROTATION(who, turn, 2, FALSE);
}

struct Show{Body body;Q turn;V hips;};
void showPose(const Body& b,Q q,V h,Show* out){*out={b,q,g_air.f.out(h)};}
void showMan(float){for(auto p:g_air.nab.man.p)assert(p.y>=g_air.nab.ground[0]+.119);}
void letManGo(V,V,bool){g_air.neckSafety.release();g_air.man=false;++released;}
void flyOff(Sim&,const double*,const double*,V,V,double,double){}
// Sweep both bodies once per rendered frame, including the approach and the pickup frame.
void carrySweep68(const Ped& me,V from,V to,V velocity,V heldFrom,V heldTo,bool carrying){
    auto& a=g_air;
    if(g_now>=a.crowdAt || g_now<a.crowdAt-.11 || length(sub(from,a.crowdOrigin))>18){
        a.crowdAt=g_now+.10;a.crowdOrigin=from;
        a.crowd=game::nearbyPeds(65.f,24);
        a.traffic=game::nearbyVehicles(80.f,16);
    }
    a.bumps68.erase(std::remove_if(a.bumps68.begin(),a.bumps68.end(),[](const AirMove::Bump68& b){return b.until<=g_now;}),a.bumps68.end());
    const double speed=length(velocity);
    const V lead=velocity*std::min(.016,2.5/std::max(1.,speed));
    to=to+lead;
    if(length(sub(heldTo,heldFrom))>.001)heldTo=heldTo+lead;
    const auto push=[&](const Entity& e,bool ped,bool prop){
        if(e==me || e==a.who || !game::exists(e))return;
        const V centre=toSim(game::coords(e));
        const auto closest=[&](V start,V end){
            const V d=sub(end,start);
            return start+d*clampd(rflight::dot(sub(centre,start),d)/std::max(1e-9,rflight::dot(d,d)),0,1);
        };
        V at=closest(from,to);
        if(carrying){
            const V other=closest(heldFrom,heldTo);
            if(length(sub(centre,other))<length(sub(centre,at)))at=other;
        }
        const V diff=sub(centre,at);
        if(ped){
            if(std::abs(diff.y)>1.75 || diff.x*diff.x+diff.z*diff.z>1.15*1.15)return;
        }else{
            if(length(diff)>18)return;
            engine::Vec3 low{},high{};V lo{-1.,-2.3,-.6},hi{1.,2.3,1.6};
            if(hitbox::bounds(game::modelOf(e),&low,&high)){
                lo={low.x,low.y,low.z};hi={high.x,high.y,high.z};
            }
            const auto crosses=[&](V start,V end){
                const Vector3 p=ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(e,toGame(start));
                const Vector3 q=ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(e,toGame(end));
                return carry68::box({p.x,p.y,p.z},{q.x,q.y,q.z},lo,hi,.93);
            };
            if(!crosses(from,to) && !(carrying && crosses(heldFrom,heldTo)))return;
        }
        // Only suppress this pair for this frame. A cooldown must never skip this.
        ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(me,e,TRUE);
        if(carrying)ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(a.who,e,TRUE);
        for(auto& b:a.bumps68)if(b.who==e){b.until=g_now+.55;return;}
        if(!fun::fairTarget(e) || ENTITY::_IS_ENTITY_FROZEN(e) || ENTITY::IS_ENTITY_ATTACHED(e))return;
        if(ped && ((PED::IS_PED_A_PLAYER(e)&255) || PED::IS_PED_IN_ANY_VEHICLE(e,FALSE,FALSE,FALSE) || planeride::controlling(Ped(e))))return;
        if(prop && (ENTITY::IS_ENTITY_STATIC(e) || ENTITY::IS_ENTITY_A_MISSION_ENTITY(e)))return;
        const double impact=std::max(speed,double(ENTITY::GET_ENTITY_SPEED(e)));
        if(impact<2.5 || game::rayHit(toGame(at),toGame(centre),1,me,nullptr,nullptr,nullptr))return;
        V out{diff.x,0,diff.z};
        if(length(out)<.1)out={-velocity.z,0,velocity.x};
        if(length(out)<.1)out={1,0,0};
        const double power=clampd(impact*.34,3.,ped?16.:20.);
        const V fly=unit(out)*power+V{0,power*.38,0}+V{velocity.x,0,velocity.z}*(.18*power/std::max(1.,speed));
        hero::bumpAside(e,toGame(fly));
        if(a.bumps68.size()<96)a.bumps68.push_back({e,g_now+.55});
    };
    for(const auto& p:a.crowd)push(p,true,false);
    for(const auto& v:a.traffic)push(v,false,false);
    const auto probe=[&](V start,V end){
        Entity e{};
        if(length(sub(end,start))<.05 || !game::rayHit(toGame(start),toGame(end),2|4|8|16,me,&e,nullptr,nullptr)
           || !game::exists(e) || e==a.who)return;
        if(ENTITY::IS_ENTITY_AN_OBJECT(e)&255)push(e,false,true);
        else if(ENTITY::IS_ENTITY_A_VEHICLE(e)&255)push(e,false,false);
        else if(ENTITY::IS_ENTITY_A_PED(e)&255)push(e,true,false);
    };
    probe(from,to);
    if(carrying)probe(heldFrom,heldTo);
}
void pressStep68(const Ped& me,double dt,rflight::Sim& sim){
    auto& a=g_air;auto& n=a.nab;
    a.slamAge68+=dt;n.groundPress68(dt,a.slamAge68,false);
    sim.vel=sim.acc={};sim.ground=false;sim.lift=0;sim.yaw=a.f.yaw;
    if(a.slamAge68<.86)return;
    Show out{};showPose(*n.bones,n.act.root,n.hips,&out);
    a.last=out.body;a.lastTurn=out.turn;a.lastPos=out.hips;
    flyOff(sim,n.act.x,n.act.v,out.hips,V{0,2.8,0},a.f.yaw,0);
    a.at=Doing::Out;(void)me;
}
void impactCarry68(const Ped& me,V contact,V normal,double speed,rflight::Sim& sim){
    auto& a=g_air;auto& n=a.nab;
    a.slam68=a.committed=true;a.slamPoint68=contact;a.slamNormal68=normal;a.slamSpeed68=speed;
    a.slamAge68=0;a.gripVel={};a.boostGear=0;a.neckBoost=false;
    a.f.pitch=0;a.f.o=sub(contact+V{0,.21*n.act.k,0},a.f.dir(n.gripBase));
    n.groundPress68(1./60.,0,true);showMan(1.f);
    const Ped victim=a.who;
    letManGo({}, {},false);
    hero::finishDive(me,victim,{});
    const float force=float(clampd(speed/52.,.9,1.8));
    flightfx::hit(toGame(contact),toGame(normal),force,true,g_now,force,flightfx::DustAudio::Silent);
    hero::shockwave(toGame(contact),float(speed),victim,true);
    hero::npcProps(toGame(contact),victim);
    flightsound::groundBlast(force,1.f,.78f);rumble(1,340);g_shake=std::max(g_shake,1.1);
    sim.vel=sim.acc={};sim.ground=false;sim.lift=0;
    util::log("Aegis V6.8.1: carry ground impact %.1f m/s",speed);
}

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
