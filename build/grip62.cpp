#include "rlift.h"
#include "carry68.h"
#include <cassert>
#include <cstdio>
#include <vector>
namespace rt=rtoss;
using namespace rtoss;
using namespace rflight;
using Ped=int;using Entity=int;using Vector3=V;
constexpr int FALSE=0,TRUE=1;using Any=uintptr_t;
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
struct Flung { Ped who; V was; double t=0; Entity foe; bool spiked=false; V at{};bool neck=false; }; // at: last centre on the way down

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
void releaseGrip67(const AirMove& a,const Ped& who){
    if(supers::special(who))PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(who,FALSE);
    if(a.limp){
        flightpose::endOther();
        const V at=toSim(game::coords(who));
        const bool ordinary=!supers::special(who) && !a.wasFrozen && !a.wasGhost;
        const bool falling=ordinary && !game::rayHit(toGame(at),toGame(at+V{0,-1.35,0}),1|16,who,nullptr,nullptr,nullptr);
        if(!falling)ENTITY::SET_ENTITY_ROTATION(who,game::vec(0,0,a.originalHeading),2,FALSE);
        ENTITY::SET_ENTITY_COLLISION(who,!a.wasGhost,TRUE,FALSE);
        ENTITY::FREEZE_ENTITY_POSITION(who,a.wasFrozen);
        ENTITY::SET_ENTITY_VELOCITY(who,{});
        ENTITY::SET_ENTITY_ANGULAR_VELOCITY(who,{});
        if(falling){
            PED::SET_PED_CAN_RAGDOLL(who,TRUE);
            vh::invoke<void>(0xF5B6A5D706FBD80Full,who,1.f,FALSE);
        }
    }
    if(!a.owned){
        Entity ref=who;
        ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&ref));
    }
}

void letManGo(V v,V,bool){assert(g_air.committed);thrown=v;drops++;g_air.man=false;}
void endAir(){}void dropAll(V){assert(!g_air.committed);releaseGrip67(g_air,g_air.who);}

void pressStep68(...){}
void impactCarry68(Ped,V,V,double,Sim&){++impact68Count;g_air.slam68=true;g_air.at=Doing::Out;}
void carrySweep68(...){}
bool g_wet=false;
void neckStep61(const Ped& me,double dt,const Buttons& in,rflight::Sim& sim){
    auto& a=g_air;auto& n=a.nab;
    if(a.slam68)return pressStep68(me,dt,sim);
    const V gripWorld=a.f.out(n.gripBase);
    double h=std::hypot(g_lookTo.x,g_lookTo.z);
    if(h>.01)a.f.yaw+=std::remainder(std::atan2(g_lookTo.x,g_lookTo.z)-a.f.yaw,2*kPi)*(1-std::exp(-18*dt));
    double lean=0;
    if(a.boostGear>0 && !a.toss61 && !a.fire61){
        lean=clampd(86.-std::asin(clampd(g_lookTo.y,-1.,1.))/kD,-16.,112.);
    }
    a.f.pitch+=(lean-a.f.pitch)*(1-std::exp(-8.*dt));
    a.f.o=sub(gripWorld,a.f.dir(n.gripBase));
    V want=g_drive*36;
    if(a.boostGear>0)want=g_lookTo*(rflight::gearSpeed(a.boostGear,in.top,in.scale));
    else if(in.forward)want.y+=g_lookTo.y*32.;
    if(a.toss61){
        a.throwSpeed=std::max(a.throwSpeed,length(a.gripVel));
        want=want*(1-rt::soft3(a.wind62/.51));
    }
    double lengthWant=length(want);
    a.gripVel=a.gripVel+sub(want,a.gripVel)*(1-std::exp(-(lengthWant>1?3.6:8.)*dt));
    V start=a.f.out(n.gripBase),next=start+a.gripVel*dt,on,normal;
    const V margin=length(a.gripVel)>1?unit(a.gripVel)*.58:V{};
    // The captive reaches the floor before the player's boots during a steep dive.
    if(carry68::groundSlam(a.gripVel,{0,1,0},false,a.toss61 || a.fire61)){
        for(const V offset:{V{},a.f.dir(sub(n.man.p[rt::Rag::mid],n.gripBase)),a.f.dir(sub(n.man.p[rt::Rag::Lhip],n.gripBase))}){
            if(worldHit(a.who,start+offset,next+offset+margin+V{0,-1.65*a.k2,0},&on,&normal) &&
               carry68::groundSlam(a.gripVel,normal,g_wet,false))
                return impactCarry68(me,on,normal,length(a.gripVel),sim);
        }
    }
    const V lower=a.f.dir({0,-.96,0}),back=a.f.dir({.12,-.3,-.56});
    if(length(a.gripVel)>1 && (worldHit(a.who,start,next+margin,&on,&normal) ||
       worldHit(a.who,start+lower,next+lower+margin,&on,&normal) ||
       worldHit(me,start+back,next+back+margin,&on,&normal))){
        next=start;a.gripVel={};a.boostGear=0;
    }
    const V boots=a.f.dir({0,-1.58,-.66});
    if(length(a.gripVel)>1 && worldHit(me,start+boots,next+boots+margin,&on,&normal)){
        next=start;a.gripVel={};a.boostGear=0;
    }
    if(worldHit(a.who,next+V{0,.32,0},next+V{0,-2.,0},&on,&normal) && normal.y>.5)
        next.y=std::max(next.y,on.y+1.62*a.k2);
    a.f.o=sub(next,a.f.dir(n.gripBase));
    a.gripAge+=dt;
    if(!a.fire61 && a.gripAge>=a.screamAt && !supers::special(a.who)){
        a.screamAt=a.gripAge+2.7+.48*std::sin(a.gripAge*2.1);
        if(!AUDIO::IS_ANY_SPEECH_PLAYING(a.who))AUDIO::PLAY_PAIN(a.who,2,0.f,FALSE,FALSE);
    }
    if(a.toss61 && a.gripAge>.22){
        double prev=a.wind62;
        a.wind62=std::min(rt::Nab::releaseTime,a.wind62+dt);
        if(prev<rt::Nab::driveAt && a.wind62>=rt::Nab::driveAt)flightsound::play(flightsound::Whoosh,.8f,1.15f);
    }
    n.carryNeck(dt,a.gripAge,a.wind62,a.f.dirIn(a.gripVel),g_lookTo.y);
    next=a.f.out(n.neckGrip);
    sim.ground=false;sim.yaw=a.f.yaw;sim.vel=a.gripVel;sim.lift=0;
    if(!a.fire61 && a.wind62<rt::Nab::releaseTime)return;

    const bool fire=a.fire61;
    if(fire && a.laserTime<.40){
        a.laserTime+=dt;
        auto at=game::bone(a.who,hero::boneTag("SKEL_Head"));
        if(length(sub(toSim(at),next))>.6)at=toGame(next+V{0,.16,0});
        auto left=game::bone(me,hero::boneTag("FB_L_EYEBALL")),right=game::bone(me,hero::boneTag("FB_R_EYEBALL"));
        if(length(sub(toSim(left),next))>1.4 || length(sub(toSim(right),next))>1.4){
            left=toGame(a.f.out(n.hips+V{-.032,.602,.105}));right=toGame(a.f.out(n.hips+V{.032,.602,.105}));
        }
        laser::npcBeam(supers::capacity,left,right,at,true);
        GRAPHICS::DRAW_LIGHT_WITH_RANGE(at,255,28,9,.4f,8.f);
        return;
    }
    showMan(float(dt)); // Release from the last extended hand position.
    Show out{};showPose(*n.bones,n.act.root,n.hips,&out);
    a.last=out.body;a.lastTurn=out.turn;a.lastPos=out.hips;
    Ped victim=a.who;V origin=toSim(game::coords(victim));
    double force=clampd(51+a.throwSpeed*.32,51,104);
    V goal=g_lookFrom+g_lookTo*210;
    Vector3 aim{};
    if(game::rayHit(toGame(g_lookFrom),toGame(goal),1|2|16,me,nullptr,&aim,nullptr)
       && rflight::dot(sub(toSim(aim),origin),g_lookTo)>.35)goal=toSim(aim);
    V launch=fire?V{0,-2,0}:unit(sub(goal,origin))*force;
    const V spin=fire?V{}:a.f.dir({2.7,-.8,1.35});
    a.committed=true;
    letManGo(launch,spin,false);
    if(fire){
        laser::npcBeam(supers::capacity,{},{},{},false);
        if(!supers::hit(victim,1800.f)){
            features::burstHeadOf(me,victim,0);
            if(game::exists(victim))ENTITY::SET_ENTITY_HEALTH(victim,0,me,FALSE,FALSE);
        }
        flightsound::play(flightsound::Punch,.86f,1.24f);
    }else{
        Flung f{victim,launch,0,{}};
        f.at=origin;f.neck=true;
        g_flung.push_back(f);
        if(supers::special(victim))supers::throwHeld(victim,toGame(launch));
        flightsound::play(flightsound::Punch,.76f,.86f);
        flightsound::play(flightsound::Whoosh,.85f,.88f);
    }
    rumble(.5,105);
    flyOff(sim,n.act.x,n.act.v,out.hips,a.gripVel*.12+V{0,1.8,0},a.f.yaw,a.f.pitch);
    a.at=Doing::Out;
}

bool input(Buttons in){Sim sim{};auto& a=g_air;
    if(a.move==Move::Feet && a.at!=Doing::Out && !a.slam68){
        if(in.neck && a.t>0 && !a.fire61){
            const V carry=a.limp?a.gripVel:sim.vel;
            if(a.limp){
                sim.fl.tilt=a.f.pitch;sim.fl.bank=0;sim.yaw=a.f.yaw;
                for(int j=0;j<kJoints;j++){sim.fl.x[j]=a.nab.act.x[j];sim.fl.v[j]=a.nab.act.v[j];}
            }
            dropAll({});
            endAir();
            sim.vel=carry;sim.acc={};
            return false;
        }
        if(!a.man || !game::exists(a.who) || (ENTITY::IS_ENTITY_DEAD(a.who)&255) ||
            PED::IS_PED_IN_ANY_VEHICLE(a.who,FALSE,FALSE,FALSE)){
            dropAll({});endAir();return false;
        }
        if(a.at==Doing::Act){
            if(in.toss && !a.fire61)a.toss61=true;
            const bool releasedShift=a.neckBoost && !in.boost;
            a.neckBoost=in.boost && !a.toss61 && !a.fire61;
            if(releasedShift || (!a.neckBoost && (!in.forward || a.toss61 || a.fire61)))a.boostGear=0;
            else if(a.neckBoost && !a.boostGear){
                a.boostGear=1;
                flightsound::play(flightsound::Whoosh,.67f,1.14f);
            }
            else if(in.faster && a.boostGear<rflight::sonicGear(in.scale)){
                ++a.boostGear;flightsound::play(flightsound::Whoosh,.67f,1.14f);
            }
            if(in.execute && !a.b61 && !a.toss61 && !a.fire61){
                a.fire61=true;flightsound::play(flightsound::Blast,.8f,1.4f);
            }
        }
        a.b61=in.execute;
    }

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
