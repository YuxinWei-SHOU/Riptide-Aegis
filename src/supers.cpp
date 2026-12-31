#include "optics61.h"
#include "duelfx.h"
#include "kerosene.h"
#include "aegis_bus.h"
#include "supers.h"
#include "supers_logic.h"
#include "persist.h"
#include "planeride.h"
#include "rfight.h"
#include "duelpose.h"
#include "rtoss.h"
#include <memory>
namespace supers {
bool squadPose(int,const Ped&,const rflight::Body*,double,double,rfight::Rig*);
namespace {
using V=Vector3;
V add(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
V sub(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
V mul(V a,float k){return {a.x*k,a.y*k,a.z*k};}
V up(float z){return {0,0,z};}
float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
float len(V a){return std::sqrt(dot(a,a));}
V unit(V a){float d=len(a);return d>.001f?mul(a,1/d):V{0,1,0};}
V side(V v){return unit({v.y,-v.x,0});}
bool live(Entity p){return p.valid() && game::exists(p) && !(ENTITY::IS_ENTITY_DEAD(p)&255);}
bool vehicle(Entity p){return (ENTITY::IS_ENTITY_A_VEHICLE(p)&255)!=0;}
bool foot(Ped p){return (ENTITY::IS_ENTITY_A_PED(p)&255) && (PED::IS_PED_HUMAN(p)&255) && !(PED::IS_PED_IN_ANY_VEHICLE(p,FALSE,FALSE,FALSE)&255);}
bool wall(V a,V b,Ped p,V* at=nullptr){return game::rayHit(a,b,1|16,p,nullptr,at,nullptr);}
bool floorAt(V a,Ped p,V& g,V* normal=nullptr){return game::rayHit(add(a,up(.45f)),sub(a,up(125)),1,p,nullptr,&g,normal);}
void place(Entity e,V at){ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e,at,FALSE,FALSE,FALSE,0.f);}
enum Phase { Watch, Approach, Cast, Recover, Stunned, Falling };
struct Config {
    int health[2]={10000,12000},avatar[2]={0,1},style[2]={0,0},power[2]={100,100};
    int outfit[2]={0,0};
    int self=12000,range=85,batch=1,capeRange=20;
    bool lock=true;
    int allies=3,enemies=3,bosses=1,delay=10,difficulty=1;
    bool watch=true,clean=false,respawn=false,cars=true,damage=true;
    bool duel=true,marker=true,bars=true,aim=false,dodge=true;
    bool allow[Total]={true,true,true,true,true,true,true,true,true,true,true,true};
} opt;
struct Match {
    bool active=false,finished=false;
    int desired[2]{},score[2]{},bosses=0;
    float next[2]{};
} match;
bool watching(){return match.active && opt.watch;}
bool scenery(){return !match.active || opt.damage;}
// This anchor depends on translation, never on the player's yaw or camera.
V guardSpot(V leader,int slot){
    const float angle=.48f+2.39996323f*slot, radius=3.75f+.72f*(slot%3);
    return add(leader,{radius*std::cos(angle),radius*std::sin(angle),.85f+.26f*(slot%3)});
}
struct Escort{
    V anchor{};
    bool ready=false,moving=false;
    V follow(V leader,V here,int slot){
        V gap=sub(here,leader);
        const float range=std::hypot(gap.x,gap.y);
        if(!ready){anchor=leader;ready=true;}
        const float move=len(sub(leader,anchor));
        if(move>3.8f || range>7.7f || range<1.85f || std::abs(gap.z)>3.5f)moving=true;
        if(moving){
            anchor=leader;
            if(len(sub(here,guardSpot(leader,slot)))<.7f)moving=false;
        }
        return guardSpot(anchor,slot);
    }
};
struct Actor {
    int index=0,slot=0; // team, independent rig/beam slot
    int suit=0;
    Escort escort;
    Ped p{},target{},held{};
    Life life;
    Brain brain;
    Phase phase=Watch;
    Skill skill=Idle;
    V motion{},face{0,1,0},start{},ground{},floorNormal{0,0,1},impact{},left{},right{},end{};
    float stride=0,hitDelay=0,wait=0,scan=0,age=0,pulse=0,guard=0,dodge=0,blocked=0;
    bool running=false,casting=false,tossing=false,beam=false,borrowed=false,car=false,carrying=false;

    float ragTime=0,retryAt=0;int ragHp=0;bool physicsHit=false;
    bool hurl=false,boss=false,rolling=false,landed=false,pendingShot=false,opposed=false;
    float parry=0,parryCD=0,clashTime=0,crashCD=0,flank=0;
    int maxLife()const{return opt.health[index]*(boss?3:1);}
    bool rage()const{return life.hp>0 && life.hp<.27f*life.cap;}
    bool defend(float amount,V push){
        if(!duelfx::opt.guard || len(push)<4 || amount>1100 || parryCD>0 || phase!=Watch || wait>0 ||
           brain.roll()>(boss?.52f:.08f+opt.difficulty*.10f))return false;
        parry=.34f;parryCD=2.7f;wait=.36f;
        life.take(amount*.12f);motion=mul(push,.12f);
        return true;
    }
    rflight::Flyer flight;
    rfight::Rig rig=rfight::kStandIn;
    rfight::Fighter fight;
    rtoss::Act act;
    void pose(const rflight::Body* b,double t=0,double k=0) {
        squadPose(slot,p,b,t,k,&rig);
    }
    void release(){
        if (held.valid() && game::exists(held) && !planeride::controlling(held)){
            ENTITY::FREEZE_ENTITY_POSITION(held,FALSE);
            ENTITY::SET_ENTITY_COLLISION(held,TRUE,TRUE,FALSE);
            if (vehicle(held)) ENTITY::SET_ENTITY_DYNAMIC(held,TRUE),PHYSICS::ACTIVATE_PHYSICS(held);
        }
        held={}; carrying=false;hurl=false;
    }
    void recoverPhysics(){
        if(!physicsHit)return;
        physicsHit=false;
        if(!live(p))return;
        if(ragHp>10 && ENTITY::GET_ENTITY_HEALTH(p)<=10)ENTITY::SET_ENTITY_HEALTH(p,ragHp,Entity{},FALSE,FALSE);
        TASK::CLEAR_PED_TASKS_IMMEDIATELY(p,FALSE,FALSE);
        PED::SET_PED_CAN_RAGDOLL(p,FALSE);
        ENTITY::SET_ENTITY_INVINCIBLE(p,TRUE);
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p,TRUE);
        ENTITY::SET_ENTITY_VELOCITY(p,{});
    }
    void stop(float t,Phase next=Recover){
        recoverPhysics();
        release(); rolling=false;landed=false;parry=0;phase=next; age=0; wait=t; skill=Idle; casting=tossing=beam=false;
    }
    void hurt(float amount,V push){
        if(life.hp<=0) return;
        life.take(amount);
        if (len(push)>2 && guard<=0 && !physicsHit) {
            const bool hard=duelfx::opt.physics && len(push)>16;
            stop(hard?duelfx::opt.npcRecoveryMs*.001f:.30f,Stunned);rolling=hard;
            motion=mul(unit(push),std::min(62.f,len(push)));guard=.79f;
            if(hard && live(p) && !planeride::controlling(p) && life.hp>0){
                pose(nullptr);beam=pendingShot=false;opposed=false;
                ragHp=ENTITY::GET_ENTITY_HEALTH(p);physicsHit=true;ragTime=0;retryAt=.18f;
                ENTITY::FREEZE_ENTITY_POSITION(p,FALSE);
                ENTITY::SET_ENTITY_COLLISION(p,TRUE,TRUE,FALSE);
                PED::SET_PED_CAN_RAGDOLL(p,TRUE);
                TASK::TASK_KNOCKED_OUT(p,0,FALSE);
                ENTITY::SET_ENTITY_VELOCITY(p,motion);
            }
        }
    }
};
std::unique_ptr<Actor> actors[capacity];
unsigned generation[capacity]{};
int pending[capacity]{}; // team+1 while queued or loading
Ped selected{};
int count(int team=-1,bool includeQueued=true){
    int total=0;
    for(int i=0;i<capacity;++i){
        int role=actors[i]?actors[i]->index:includeQueued?pending[i]-1:-1;
        if(role>=0 && (team<0 || role==team))++total;
    }
    return total;
}
V formation(int team,int slot){
    if(!team)return guardSpot(game::coords(game::me()),slot);
    const float sign=slot%2?1.f:-1.f;
    return game::offset(game::me(),sign*(2.8f+(slot/2%3)*3.1f),
        team?14.f+(slot/6)*5.f:-3.5f-(slot/6)*4.f,team?2.4f+(slot%3):1.15f);
}
Ped owner{};
Life player;
double clockNow=0;
float grace=0;
bool defeat=false;
struct Projectile { Entity car{},victim{};V last{};float age=0; };
Projectile thrown[capacity]{};

Actor* find(Entity p){
    for(auto& a:actors) if(a && a->p==p) return a.get();
    return nullptr;
}
void message(const char* en){util::notify("%s",i18n::tr(en).c_str());}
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
int bossesAlive(){
    int n=0;for(auto& a:actors)if(a && a->boss)n++;return n;
}
bool queueOne(int team){
    Ped me=game::me();
    if(!live(me))return false;
    int i=0;
    while(i<capacity && (actors[i] || pending[i]))++i;
    if(i==capacity)return false;
    owner=me;
    const unsigned g=generation[i];
    pending[i]=team+1;
    if(!jobs::post("Super NPCs",[i,g,me,team]{
        if(g!=generation[i]) return;
        const char* names[]={"s_m_x_aa_privatesecurityhighend_00","g_m_m_penthouse_security_00","s_m_x_aa_elitecoastguardheavy_00"};
        Ped ped{};
        int choice=std::clamp(opt.outfit[team],0,5);
        int suit=choice==5?0:choice==0?1+int((GetTickCount64()+17ull*g+5ull*i)%3):choice;
        if(suit && suitbus::send(0)==-2)suit=0;
        for(int k=suit?-1:0;k<3 && !ped.valid() && g==generation[i] && live(me);++k){
            if(k>=0)suit=0;
            const auto model=k<0?0xFBF1DAE41545B75Dull:util::modelKey(names[(std::clamp(opt.avatar[team],0,2)+k)%3]);
            if(!game::modelIsPed(model))continue;
            if(!game::loadModel(model,5500)){game::releaseModel(model);continue;}
            if(g==generation[i] && live(me) && me==game::me()){
                V spot=formation(team,i);
                if(wall(game::coords(me),spot,me)) spot=game::offset(me,i%2?1.8f:-1.8f,1.f-(i/2)*1.4f,1.0f);
                if(!game::createPed(model,spot,0,&ped) && game::exists(ped)) game::deleteEntity(ped);
            }
            game::releaseModel(model);
        }
        if(g!=generation[i] || !live(me) || !(me==game::me()) || !live(ped)){
            if(game::exists(ped)) game::deleteEntity(ped);
            if(g==generation[i]) { pending[i]=false; message("Super NPC spawn failed."); }
            return;
        }
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ped,TRUE,TRUE);
        ENTITY::SET_ENTITY_INVINCIBLE(ped,TRUE);
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped,TRUE);
        PED::SET_PED_CAN_RAGDOLL(ped,FALSE);
        if(!team) PED::SET_PED_RELATIONSHIP_GROUP_HASH(ped,PED::GET_PED_RELATIONSHIP_GROUP_HASH(me));
        auto a=std::make_unique<Actor>();
        a->index=team; a->slot=i; a->p=ped;
        if(suit && suitbus::send(team?6:3,i,suit,ped)==1){
            a->suit=suit;
            ENTITY::SET_ENTITY_LOD_DIST(ped,1000); // beyond the 210 m squad recall radius
            util::log("Aegis58: super NPC %d team %d cape variant %d",i,team,suit);
        }
        a->boss=match.active && team && bossesAlive()<match.bosses;
        a->life.heal(a->maxLife());a->flank=i%2?1.f:-1.f; a->brain.seed=uint32_t(GetTickCount64())+31337*i;
        a->fight.reset(a->rig); a->wait=(team?1.8f:.6f)+i*.09f;
        if(team && !match.active && !count(1,false)){player.heal(opt.self);grace=1;defeat=false;}
        actors[i]=std::move(a);pending[i]=false;
        flightfx::ready(game::coords(ped));flightsound::ready();flightsound::playAt(flightsound::TakeOff,game::coords(ped),.8f);
    })){pending[i]=0;message("Super NPC spawn failed.");return false;}
    return true;
}
void summon(int team){
    if(match.active)return message("End the battle before changing teams.");
    int available=capacity-count();
    if(available<=0)return message("Super NPC limit reached (10 total).");
    for(int n=0;n<std::min(available,opt.batch);++n)if(!queueOne(team))break;
}
bool taken(Entity e,const Actor& a){
    for(auto& b:actors)if(b && b.get()!=&a && (b->held==e || (!b->hurl && b->carrying && b->target==e)))return true;
    return false;
}

bool legal(Actor& a,Entity e){
    if(!live(e) || e==a.p || planeride::controlling(e)) return false;
    if(e==owner || e==game::vehicle())return !watching() && a.index==1 && (e==owner || !match.active || opt.cars);
    if(auto* b=find(e)) return b->index!=a.index && b->life.hp>0;
    if(match.active && (vehicle(e)?!opt.cars:watching()))return false;
    if(taken(e,a) || !fun::fairTarget(e) || (ENTITY::IS_ENTITY_ATTACHED(e)&255)) return false;
    if(vehicle(e)) {
        auto driver=VEHICLE::GET_PED_IN_VEHICLE_SEAT(e,-1);
        return !game::exists(driver) || (fun::fairTarget(driver) && !(driver==owner));
    }
    return foot(e) && !(PED::IS_PED_A_PLAYER(e)&255) && !hero::pendingCut(e);
}
Ped acquire(Actor& a,V here){
    Actor* other=nullptr;
    float bestScore=1e8f;
    for(auto& b:actors)if(b && b->index!=a.index && legal(a,b->p)){
        float score=len(sub(game::coords(b->p),here));
        if(!a.index && !watching() && b->target==owner && (b->skill==Rush || b->skill==Pierce || b->skill==Beam))score-=20.f;
        for(auto& mate:actors)if(mate && mate.get()!=&a && mate->index==a.index && mate->target==b->p)score+=10.f;
        if(score<bestScore)other=b.get(),bestScore=score;
    }
    if(watching())return other?other->p:Ped{};
    if(a.index){
        if(other && (a.brain.roll()<.42f || bestScore+8<len(sub(game::coords(owner),here))))return other->p;
        return live(game::vehicle()) && (!match.active || opt.cars)?game::vehicle():owner;
    }
    if(opt.aim){
        Entity e{};V at{};
        if(!hero::lockedOn(&e,&at))e=game::aimedEntity();
        if(legal(a,e) && len(sub(game::coords(e),here))<opt.range) return e;
    }
    if(other && legal(a,other->p)) return other->p;
    float best=float(opt.range); Ped nearest{};
    for(auto p:game::nearbyPeds(best,48)){
        if(p==owner || p==a.p || !live(p) || !((PED::IS_PED_IN_COMBAT(p,owner)&255)||(PED::IS_PED_IN_COMBAT(p,a.p)&255))) continue;
        auto e=PED::GET_VEHICLE_PED_IS_USING(p,FALSE);
        if(!game::exists(e))e=p;
        if(!legal(a,e))continue;
        float d=len(sub(game::coords(e),here));
        if(d<best) nearest=e,best=d;
    }
    return nearest;
}
void hurt(Actor& a,Entity e,float points,V push,Skill how,bool splash=false){
    if(!legal(a,e))return;
    points*=opt.power[a.index]*.01f*(a.boss?1.45f:1.f)*(a.rage()?1.25f:1.f)*(.8f+.2f*opt.difficulty);
    if(e==owner || e==game::vehicle()){
        if(e==owner && duelfx::blocking && how!=Beam && !splash){
            if(duelfx::perfect)return;
            points*=.14f;push=mul(push,.12f);
        }
        if(opt.duel && grace<=0){
            player.take(points);
            if(player.hp<=0) defeat=true;
        }
        if(len(push)>1 && !planeride::active() && !(e==owner && game::vehicle().valid())){
            if(e==owner)rfly::npcImpact(push);
            else ENTITY::SET_ENTITY_VELOCITY(e,mul(push,.68f));
        }
        return;
    }
    if(auto* b=find(e)){
        if(!splash && b->defend(points,push))flightsound::playAt(flightsound::Clap,game::coords(e),.8f,1.2f);
        else b->hurt(points,push);
        return;
    }
    if(vehicle(e)){
        if(how==Beam || how==Pierce) hero::npcVehicle(e,points,how==Pierce);
    }else{
        if(how==Beam){hero::npcLaser(a.p,e,a.end);return;}
        if(how==Pierce || how==Tear || how==Swat || (how==Spike && !splash))hero::finishAirTear(a.p,e);
        else if(how==Spike && splash)hero::npcLegs(a.p,e);
        else if(a.brain.roll()<(splash?.32f:.6f))hero::strengthCut(a.p,e,a.brain.roll()<.5f?2:6);
    }
    if(len(push)>1 && game::exists(e))hero::throwAt(e,push,{3,2,1},splash);
}
void area(Actor& a,V at,V forward,Skill k){
    const auto& lane=planeride::pierceArea();
    const float radius=k==Spike?float(rfly::hammerPedRadius()):k==Clap?16.f:11.f;
    auto affect=[&](Entity e){
        if(e==a.target || e==a.p || !game::exists(e))return;
        V v=sub(game::coords(e),at);
        float dist=len(v),along=dot(v,forward);
        if(k==Pierce){
            if(!corridor(along,dot(v,v)-along*along,float(lane.reach),float(lane.halfWidth)))return;
        }else if(dist>(k==Spike && vehicle(e)?18.f:radius) || (k==Clap && along<.5f*dist))return;
        if(!legal(a,e) || wall(add(at,up(.55f)),add(game::coords(e),up(.2f)),a.p))return;
        hurt(a,e,k==Pierce?900.f:440.f,add(mul(unit(v),32.f),up(10)),k,true);
    };
    for(auto p:game::nearbyPeds(220,96)) if(!special(p) && !(p==owner))affect(p);
    if(k!=Pierce)for(auto e:game::nearbyVehicles(220,48))if(!(e==game::vehicle()))affect(e);
    if(a.index)affect(live(game::vehicle()) && (!match.active || opt.cars)?game::vehicle():owner);
    for(auto& b:actors)if(b && b->index!=a.index)affect(b->p);
}
void impact(Actor& a,V dest){
    Skill k=a.skill;
    const bool slam=k==Spike || k==Dive || k==Smash;
    V dir=a.face;
    V push=add(mul(dir,k==Rush?56.f:k==Toss?62.f:38.f),up(11));
    if(k==Spike)push=up(-26);
    if(k==Pierce)push=add(mul(dir,17),up(3));
    a.release();
    if(a.target==owner && duelfx::perfect && !watching()){
        duelfx::perfect=false;duelfx::spent=true;
        a.guard=0;a.hurt(900.f,add(mul(dir,-48),up(10)));
        flightsound::playAt(flightsound::Clap,dest,1,1.12f);
        laser::impactBoom(dest,mul(dir,-1),.1f);
        return;
    }
    const float damage[Total]={105,500,750,630,800,1200,1450,1250,950,660,900,570};
    hurt(a,a.target,damage[k],push,k);
    V at=slam?a.ground:k==Clap?game::coords(a.p):dest;
    if(k==Clap && scenery()){V ground{};if(floorAt(at,a.p,ground) && at.z-ground.z<4)flightfx::hit(ground,up(1),.16f,true,clockNow);}
    if(slam && scenery()){
        hero::npcProps(at,a.p);
        flightfx::hit(at,up(1),1.f,true,clockNow);
        flightsound::playAt(flightsound::Land,at,1.f,.8f);
    }
    if(slam || k==Pierce || k==Clap)area(a,at,dir,k);
    if(k==Clap || slam)flightsound::playAt(flightsound::Clap,at,1,.92f);
    flightsound::playAt(flightsound::Punch,dest,1,.83f);
    // One effect per skill contact, never per bystander or on a missed wind-up.
    if(slam)laser::npcSlamShock(at,a.floorNormal);
    else if(k==Punch || k==Swat || k==Rush || k==Leap || k==Pierce || k==Clap){
        const bool air=k==Rush || k==Leap || k==Pierce || k==Clap;
        V center=k==Clap?add(at,mul(dir,.82f)):dest;
        laser::npcShock(add(center,up(a.car?.12f:.28f)),dir,air);
    }
    a.motion=k==Pierce?mul(dir,48):k==Rush?mul(dir,18):mul(dir,-4);
    a.stop((.58f+.45f*a.brain.roll())*(a.rage()?.60f:1.f)*(a.boss?.72f:1.f)/( .8f+.2f*opt.difficulty));
}
void laserEyes(Actor& a,V at,V to,float dt){
    static int l=hero::boneTag("FB_L_EYEBALL"),r=hero::boneTag("FB_R_EYEBALL");
    V head=game::bone(a.p,21030);
    if(len(sub(head,at))>1.8f)head=add(at,up(.68f));
    a.left=game::bone(a.p,l);a.right=game::bone(a.p,r);
    float sep=len(sub(a.left,a.right));
    if(sep<.03f || sep>.12f || len(sub(a.left,head))>.35f){
        V mid=add(head,mul(a.face,.1f)),dx=mul(side(a.face),.032f);
        a.left=sub(mid,dx);a.right=add(mid,dx);
    }
    a.end=add(to,up(a.car?.22f:.46f));
    if(wall(head,a.end,a.p)){a.stop(.3f);return;}
    a.beam=true;
    V ray=unit(sub(a.end,head));
    a.left=add(a.left,mul(ray,.012f));a.right=add(a.right,mul(ray,.012f));
    laser::npcBeam(a.slot,a.left,a.right,a.end,true,a.index!=0);

    a.pulse-=dt;
    if(a.pulse<=0){a.pulse+=.12f;a.pendingShot=true;}
}
float beamDt=0;
void converge(Actor& a,V mid){
    a.opposed=true;a.pendingShot=false;a.end=mid;
    laser::npcBeam(a.slot,a.left,a.right,a.end,true,a.index!=0);

}
void resolvePairs(float dt){
    beamDt=dt;
    for(auto& ptr:actors)if(ptr){
        auto& a=*ptr;
        if(!a.beam || !duelfx::opt.duelBeam){a.clashTime=0;continue;}
        if(a.opposed)continue;
        auto* b=find(a.target);
        if(!b || !b->beam || b->opposed || !(b->target==a.p) || b->index==a.index)continue;
        a.clashTime+=dt;b->clashTime=a.clashTime;
        const V src=mul(add(a.left,a.right),.5f),dst=mul(add(b->left,b->right),.5f);
        const float adv=(a.boss?.2f:0)-(b->boss?.2f:0)+.001f*(opt.power[a.index]-opt.power[b->index]);
        V mid=add(src,mul(sub(dst,src),std::clamp(.5f+adv+.09f*float(std::sin(11*clockNow)),.18f,.82f)));
        converge(a,mid);converge(*b,mid);
        GRAPHICS::DRAW_LIGHT_WITH_RANGE(mid,255,155,85,8.f,350.f);
        if(a.clashTime<=dt)flightsound::playAt(flightsound::Blast,mid,.82f,1.2f);
        if(a.clashTime>.67f){
            const V recoil=mul(unit(sub(dst,src)),33);
            a.hurt(250*(1-adv),mul(recoil,-1));b->hurt(250*(1+adv),recoil);
            duelfx::flashAt(mid,1.2f);laser::impactBoom(mid,unit(recoil),.08f);
            a.clashTime=b->clashTime=0;
        }
    }
}
void advance(Actor& a,V here,float dt){
    V delta=mul(a.motion,dt);
    if(len(delta)<.0005f){a.running=false;return;}
    V dest=add(here,delta),hit{};
    if(a.rolling && !a.landed && a.crashCD<=0){
        V n{};Entity e{};
        if(game::rayHit(here,add(dest,mul(unit(delta),.65f)),1|2|16,a.p,&e,&hit,&n)){
            const float speed=len(a.motion);
            if(len(n)<.5f)n=mul(unit(delta),-1);
            bool floor=n.z>.54f;
            if(game::exists(e) && vehicle(e)){
                if(legal(a,e)){
                    hero::throwAt(e,add(mul(a.motion,.55f),up(5)),{1,2,0},false);
                    flightsound::playAt(flightsound::Car,hit,1.f,.8f);
                }
            }else if(scenery())duelfx::collision(hit,n,speed,clockNow,floor);
            a.crashCD=.32f;
            a.landed=floor;
            a.motion=floor?V{a.motion.x*.52f,a.motion.y*.52f,0}:add(mul(n,9),up(3));
            a.wait=.36f;return;
        }
    }
    if(wall(here,add(dest,mul(unit(delta),.48f)),a.p,&hit)){
        if(scenery() && len(a.motion)>27){
            flightsound::playAt(flightsound::Wall,hit,.85f);
            flightfx::hit(hit,mul(unit(delta),-1),.6f,false,clockNow);
        }
        a.motion={};a.blocked=.45f;
        if(a.phase==Stunned)a.wait=.2f;
        return;
    }
    V g{};
    bool floor=floorAt(dest,a.p,g);
    if(a.rolling && floor && dest.z<g.z+1.02f){
        if(!a.landed && scenery())duelfx::collision(g,up(1),len(a.motion),clockNow,true);
        a.landed=true;a.motion.z=0;
        if(scenery() && a.crashCD<=0 && len(a.motion)>7){
            if(duelfx::opt.quality){pfx::once(util::joaat("wheel_disp_dirt_dry"),g,.9f);duelfx::dustSound(g,.68f);}
            flightfx::scorch(g,up(1),unit(a.motion),.68f,7);
            a.crashCD=.08f;
        }
    }
    a.running=floor && dest.z-g.z<1.45f && std::fabs(a.motion.z)<4 && len(a.motion)>4 && dot(a.motion,a.face)>3 &&
        (a.phase==Watch || (a.phase==Approach && (a.skill==Punch || a.skill==Clap || a.skill==Smash)));
    if(a.running){
        a.stride+=dt*std::min(22.f,9.f+len(a.motion)*.55f);
        dest.z=g.z+.97f+.06f*std::cos(2.f*a.stride);
    }else if(floor)dest.z=std::max(dest.z,g.z+1.02f);
    place(a.p,dest);
}
void steer(Actor& a,V delta,float top,float dt){
    float d=len(delta);
    V want=mul(unit(delta),std::min(top,d*7));
    if(a.blocked>0) want=add(up(9),mul(side(a.face),a.index?7.f:-7.f));
    a.motion=add(a.motion,mul(sub(want,a.motion),1-std::exp(-dt*13.f)));
    if(len(a.motion)*dt>d && dot(a.motion,delta)>0 && a.blocked<=0)a.motion=mul(delta,1/std::max(.001f,dt));
}
void sprintBody(float phase,rflight::Body& body){
    using namespace rflight;
    double x[kJoints];
    std::copy_n(kPose[p_stand],kJoints,x);
    x[j_bend]=18;x[j_headPitch]=-12;x[j_twist]=std::sin(phase)*17;
    for(int n=0;n<2;n++){
        int off=n*(j_Rhip-j_Lhip);
        double f=std::sin(phase)*(n?-1:1), recovery=std::cos(phase)*(n?-1:1);
        x[j_Lhip+off]=23+51*f;
        x[j_Lknee+off]=20+std::max(0.,recovery)*83+std::max(f,0.)*32;
        x[j_Lflat+off]=.6;x[j_Lpoint+off]=15;
        x[j_Lraise+off]=-14-41*f;x[j_Lswing+off]=5;
        x[j_Lelbow+off]=80-12*f;x[j_Lfist+off]=.95;
    }
    rflight::solve(x,body);
}
void animate(Actor& a,float dt){
    rflight::Sense s{};
    s.ground=false; s.vel={0,a.motion.z,std::hypot(a.motion.x,a.motion.y)};
    s.boost=len(a.motion)>34?1:0;
    a.flight.step(dt,s);
    rflight::Body b;
    double tilt=0,bank=0,yaw=0;
    if(a.phase==Cast && a.casting && a.tossing){
        b=a.act.build(nullptr,dt);yaw=a.act.yaw;
    }else if(a.phase==Cast && a.casting)b=a.fight.body;
    else if(a.running)sprintBody(a.stride,b);
    else{
        rflight::solve(a.flight.x,b);
        if(dot(a.motion,a.face)>4 && a.skill!=Beam)tilt=a.flight.tilt,bank=a.flight.bank;
    }
    if(a.parry>0)duelfx::cover(b);
    float scale=game::rotIsDegrees()?57.29578f:1.f;
    float heading=std::atan2(-a.face.x,a.face.y)+float(yaw);
    // Flight lean is measured in degrees. Heading from atan2 is in radians.
    float lean=game::rotIsDegrees()?1.f:.017453293f;
    ENTITY::SET_ENTITY_ROTATION(a.p,{-float(tilt)*lean,float(bank)*lean,heading*scale},2,FALSE);
    a.pose(&b,tilt,bank);
}

void beginCast(Actor& a,V here){
    a.phase=Cast;a.age=0;a.start=here;a.motion={};a.pulse=0;
    a.brain.used(a.skill);
    if(a.skill==Beam){flightsound::playAt(flightsound::Blast,here,.35f,1.5f);return;}
    a.casting=true;
    a.tossing=a.skill==Pierce || (a.skill>=Tear && a.skill<=Toss);
    if(a.tossing){
        int id=a.skill==Pierce?rtoss::a_ram:a.skill==Tear?rtoss::a_tear:a.skill==Spike?(a.car?rtoss::a_hammer:rtoss::a_spike):a.skill==Toss?rtoss::a_feet:rtoss::a_swat;
        a.act.of(a.rig);
        a.act.begin(id,{a.flight.x,a.flight.v,{}, {0,a.rig.h,0}, {}});
    }else{
        int id=a.skill==Clap?rfight::m_clap:a.skill==Dive || a.skill==Smash?rfight::m_smash:a.skill==Leap?rfight::m_kick:a.skill==Rush?rfight::m_dash:int(a.brain.roll()*6);
        a.fight.reset(a.rig);a.fight.begin(id,nullptr,0);
    }
    flightsound::playAt(flightsound::Whoosh,here,.78f,1.12f);
}
// A parked car follows the hand only during the wind-up. Once thrown it
// belongs to normal game physics. Damage requires a swept near-contact.
bool emptyCar(Entity e){
    return live(e) && vehicle(e) && !(e==game::vehicle()) && !(ENTITY::IS_ENTITY_A_MISSION_ENTITY(e)&255)
        && !(ENTITY::IS_ENTITY_ATTACHED(e)&255) && (VEHICLE::IS_VEHICLE_SEAT_FREE(e,-1)&255)
        && VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(e)==0;
}
bool fetchCar(Actor& a,V at){
    if(!match.active || !opt.cars || a.car || thrown[a.slot].car.valid() || (!special(a.target) && !(a.target==owner)))return false;
    for(auto car:game::nearbyVehicles(180,32)){
        if(!emptyCar(car) || !legal(a,car) || ENTITY::_IS_ENTITY_FROZEN(car) || ENTITY::GET_ENTITY_SPEED(car)>1.f)continue;
        V p=game::coords(car);
        if(len(sub(p,at))>5.f || wall(at,p,a.p) || wall(p,add(at,up(3.6f)),a.p))continue;
        a.held=car;a.hurl=a.carrying=true;
        ENTITY::FREEZE_ENTITY_POSITION(car,TRUE);
        ENTITY::SET_ENTITY_COLLISION(car,FALSE,TRUE,FALSE);
        beginCast(a,at);return true;
    }
    return false;
}
void trackThrow(Actor& a,float dt){
    Projectile& t=thrown[a.slot];if(!t.car.valid())return;
    t.age+=dt;
    if(!match.active || !opt.cars || t.age>2 || !live(t.car) || !legal(a,t.victim)){t={};return;}
    V p=game::coords(t.car),d=sub(p,t.last),target=game::coords(t.victim);
    float progress=std::clamp(dot(sub(target,t.last),d)/std::max(.001f,dot(d,d)),0.f,1.f);
    V contact=add(t.last,mul(d,progress));
    if(len(sub(contact,target))<2.5f && !wall(t.last,target,a.p)){
        hurt(a,t.victim,850,add(mul(unit(d),38),up(9)),Toss);
        flightsound::playAt(flightsound::Crash,contact,.95f,.9f);
        laser::npcShock(contact,unit(d),true);
        duelfx::flashAt(contact,.8f);t={};return;
    }
    t.last=p;
}
void cast(Actor& a,V here,V dest,float distance,float dt){
    Skill k=a.skill;
    if(k==Beam){
        if(a.age>1.38f)a.stop(.65f);
        else if(a.age>.17f)laserEyes(a,here,dest,dt);
        return;
    }
    if(a.hurl){
        if(!opt.cars || !emptyCar(a.held) || distance<5){a.stop(.5f);return;}
        a.act.step(dt);
        V hand=add(add(here,up(2.65f)),mul(a.face,1.1f));
        V from=game::coords(a.held);
        V spot=add(from,mul(sub(hand,from),std::min(1.f,dt*9)));
        if(wall(from,spot,a.p)){a.stop(.5f);return;}
        place(a.held,spot);
        if(a.age>=.78f){
            if(wall(spot,dest,a.p)){a.stop(.45f);return;}
            Entity car=a.held;
            a.release();
            const float sec=std::clamp(distance/57.f,.18f,1.6f);
            V v=add(mul(sub(dest,spot),1/sec),up(4.9f*sec));
            ENTITY::SET_ENTITY_VELOCITY(car,v);
            thrown[a.slot]={car,a.target,spot,0};
            flightsound::playAt(flightsound::Whoosh,spot,.96f,.8f);a.stop(.72f);
        }
        return;
    }
    if(a.age>4.2f || (!a.held.valid() && wall(here,dest,a.p))){a.stop(.4f);return;}
    bool contact=false;
    if(a.tossing){
        a.act.step(dt);
        contact=(a.act.events&(rtoss::e_hit|rtoss::e_thrown)) || a.act.done || a.age>2.45f;
        if(k!=Pierce && a.age>.12f){
            if(!a.carrying && distance<(a.car?4.9f:2.9f)){
                if(taken(a.target,a)){a.stop(.28f);return;}
                a.carrying=true;a.motion={};
                if(!special(a.target) && !(a.target==owner) && !(a.target==game::vehicle()) && !(ENTITY::IS_ENTITY_A_MISSION_ENTITY(a.target)&255)){
                    a.held=a.target;
                    ENTITY::FREEZE_ENTITY_POSITION(a.held,TRUE);
                    ENTITY::SET_ENTITY_COLLISION(a.held,FALSE,TRUE,FALSE);
                }
            }
            if(a.carrying){
                a.motion={};
                V reach=mul(a.face,a.car?2.65f:1.03f);
                if(k==Toss){
                    float angle=std::clamp((a.age-.35f)*5.f,0.f,6.2831853f);
                    reach=add(mul(a.face,std::cos(angle)*(a.car?3.3f:1.65f)),mul(side(a.face),std::sin(angle)*(a.car?3.3f:1.65f)));
                }
                V grip=add(add(here,reach),up(k==Spike?-.45f:.2f));
                if(a.held.valid()){
                    if(wall(here,grip,a.p)){a.stop(.5f);return;}
                    place(a.held,grip);dest=grip;distance=len(reach);
                    if(k==Spike || k==Tear || k==Toss)a.motion=up(a.age<.95f?6.f:0.f);
                }else if(auto* b=find(a.target)){
                    if(b->physicsHit){a.stop(.3f);return;}
                    if(b->phase!=Stunned && b->guard<=0)b->stop(.2f,Stunned);
                    if(b->phase==Stunned){
                        b->wait=.2f;b->motion={};
                        if(!wall(dest,grip,b->p))place(b->p,grip),dest=grip,distance=len(reach);
                        if(k==Spike)a.motion=up(a.age<.95f?6.f:0.f);
                    }
                }else if(a.target==owner && !rfly::knocked(owner) && !game::vehicle().valid() && !duelfx::blocking && !planeride::active() && distance<3.6f){
                    // A short tug leaves the player free to break contact by boosting.
                    if((k==Spike || k==Tear) && a.age<.95f)a.motion=up(5.5f);
                    V tug=add(a.motion,mul(sub(grip,dest),5));
                    if(rfly::active()){
                        V speed=vh::invoke<Vector3>(0x95BE623A0D24F67Eull,owner,FALSE);
                        V pull=sub(tug,speed);
                        rfly::npcImpact(mul(unit(pull),std::min(36.f,len(pull)*5.f)*dt));
                    }else ENTITY::SET_ENTITY_VELOCITY(owner,tug);
                }
            }
        }
    }else{
        a.fight.step(dt);
        contact=a.fight.done || a.fight.t>=rfight::kMove[a.fight.last].hit;
    }
    if(!a.held.valid() && !a.carrying && k!=Clap){
        float gap=a.car?2.95f:1.27f;
        steer(a,mul(a.face,std::max(0.f,distance-gap)),k==Rush?45.f:10.f,dt);
    }
    if(!contact)return;
    if(distance>(k==Clap?15.f:a.car?5.5f:3.75f)){a.stop(.46f);return;}
    if(k==Spike || k==Smash || k==Dive){
        a.floorNormal=up(1);
        if(!floorAt(dest,a.target,a.ground,&a.floorNormal) || dest.z-a.ground.z>25){a.stop(.5f);return;}
        if(k==Spike && dest.z-a.ground.z>1.65f){
            a.phase=Falling;a.age=0;a.impact=dest;a.motion={};
            if(a.target==owner && !game::vehicle().valid() && !duelfx::blocking){rfly::npcImpact(up(-36));}
            return;
        }
    }
    impact(a,dest);
}
void think(Actor& a,float dt){
    V here=game::coords(a.p);
    a.age+=dt;a.scan-=dt;a.wait-=dt;a.guard-=dt;a.hitDelay-=dt;a.dodge-=dt;a.blocked-=dt;
    a.parry-=dt;a.parryCD-=dt;a.crashCD-=dt;
    a.brain.step(dt*(a.rage()?1.4f:1.f)*(a.boss?1.18f:1.f));
    if(a.rolling && !a.landed)a.motion.z-=dt*32;
    if(a.phase==Stunned || a.phase==Recover){
        a.motion=mul(a.motion,std::exp(-dt*(a.rolling?(a.landed?4.5f:1.15f):a.phase==Stunned?3.f:5.f)));
        if(a.wait<=0) a.phase=Watch,a.scan=0,a.age=0,a.rolling=false,a.landed=false;
        return;
    }
    if(a.phase==Watch){
        if(a.scan<=0){a.target=acquire(a,here);a.scan=.32f;}
        if(a.wait>0 && a.target.valid() && (a.brain.last!=Idle || len(a.motion)>25)){
            a.motion=mul(a.motion,std::exp(-dt*8));return;
        }
        if(!legal(a,a.target) || a.wait>0){
            if(a.index){
                V delta=sub(formation(a.index,a.slot),here);
                if(len(delta)>1)a.face=unit(delta);
                steer(a,delta,95,dt);return;
            }
            V leader=game::coords(owner),delta=sub(a.escort.follow(leader,here,a.slot),here);
            float d=len(delta);
            V look=d>1.25f?delta:sub(leader,here);
            look.z=0;
            if(len(look)>.15f){
                float angle=std::atan2(a.face.y,a.face.x);
                float turn=std::remainder(std::atan2(look.y,look.x)-angle,6.2831853f);
                angle+=std::clamp(turn,-4.4f*dt,4.4f*dt);
                a.face={std::cos(angle),std::sin(angle),0};
            }
            if(d<.18f && a.blocked<=0){a.motion={};return;}
            steer(a,delta,std::clamp(4.f+2.4f*(d-2.f),4.f,95.f),dt);return;
        }
    }
    if(!legal(a,a.target) || (a.target==owner && game::vehicle().valid() && (!match.active || opt.cars)) || (a.index && a.car && a.phase!=Watch && !(a.target==game::vehicle()))){
        a.stop(.2f);a.target={};return;
    }
    a.escort.ready=false;
    V dest=game::coords(a.target);
    V delta=sub(dest,here);
    float d=len(delta);
    if(a.phase==Falling){
        if(!a.held.valid() && !find(a.target) && len(sub(dest,a.impact))>6.f){a.stop(.5f);return;}
        a.impact.z=std::max(a.ground.z+.55f,a.impact.z-55*dt);
        if(a.held.valid())place(a.held,a.impact);
        else if(auto* b=find(a.target)){
            if(!b->physicsHit && b->phase==Stunned){b->wait=.2f;place(b->p,a.impact);}
        }
        if(a.impact.z<=a.ground.z+.56f || a.age>1)impact(a,a.impact);
        return;
    }
    if(!a.carrying && d>.15f)a.face=unit(delta);
    if(a.phase==Cast){cast(a,here,dest,d,dt);return;}
    if(!a.index && !special(a.target) && len(sub(dest,game::coords(owner)))>opt.range+10){a.stop(.3f);return;}
    if(wall(here,dest,a.p)){
        if(a.age>3)a.stop(.3f);
        else steer(a,add(up(5),mul(side(a.face),4)),15,dt);
        return;
    }
    if(a.phase==Watch){
        bool threatened=false;
        for(auto& f:actors)if(f && f->index!=a.index && f->target==a.p && f->skill==Beam && f->phase==Cast)threatened=true;
        if(opt.dodge && d<65 && a.dodge<=0 && a.brain.roll()<(threatened?.78f:.18f+.12f*opt.difficulty)){
            a.dodge=3.4f;a.motion=add(mul(side(a.face),a.brain.roll()<.5f?29.f:-29.f),up(5));a.stop(.34f);return;
        }
        V floor{};bool has=floorAt(dest,a.target,floor);
        a.car=vehicle(a.target);
        a.skill=a.brain.pick(d,a.car,has,has && dest.z-floor.z>3.5f,opt.style[a.index],opt.allow);
        if(a.skill==Idle){a.wait=.24f;a.motion=d>40?mul(a.face,36):V{};return;}
        if(a.skill==Toss && d>9 && d<65 && fetchCar(a,here))return;
        a.phase=Approach;a.age=0;a.start=here;a.ground=floor;
        if(a.skill==Dive || a.skill==Leap)flightsound::playAt(flightsound::TakeOff,here,.8f);
        if(a.skill==Rush || a.skill==Pierce)flightsound::playAt(flightsound::Whoosh,here,.9f);
    }
    Skill k=a.skill;
    float reach=k==Beam?86.f:k==Clap?11.f:a.car?3.75f:2.12f;
    if(a.age>4.5f){a.stop(.3f);return;}
    if((k==Dive || k==Leap) && a.age<.48f){
        steer(a,sub(add(a.start,up(k==Dive?12.f:5.f)),here),34,dt);return;
    }
    if(d<=reach){beginCast(a,here);return;}
    float top=k==Rush || k==Pierce || k==Dive?98.f:k==Leap?62.f:45.f;
    V aim=mul(a.face,d-reach*.74f);
    if(d>10 && a.index && a.target==owner && count(1,false)>1 && k!=Beam)
        aim=add(aim,mul(side(a.face),a.flank*std::min(7.f,(d-10)*.55f)));
    steer(a,aim,top*(a.rage()?1.25f:1.f),dt);
}
void bar(float x,float y,float w,const Life& l,uint32_t color){
    float f=l.hp/std::max(1,l.cap);
    ui::rect(x-w*.5f-ui::PX(1.5f),y-ui::PY(4),w+ui::PX(3),ui::PY(8),0x090B10DD);
    if(f>0)ui::rect(x-w*.5f,y-ui::PY(2.5f),w*f,ui::PY(5),color);
}
} // internal
bool clash(const Ped& p,Vector3 from,Vector3* end){
    if(!duelfx::opt.duelBeam || watching())return false;
    Actor* a=find(p);
    if(!a || !a->index || !a->beam || a->opposed || !(a->target==owner))return false;
    a->clashTime+=beamDt;
    const V src=mul(add(a->left,a->right),.5f),delta=sub(src,from);
    *end=add(from,mul(delta,.43f+.42f*a->clashTime+.045f*float(std::sin(clockNow*13))));
    converge(*a,*end);
    GRAPHICS::DRAW_LIGHT_WITH_RANGE(*end,255,154,95,9.f,410.f);
    if(a->clashTime<=beamDt)flightsound::playAt(flightsound::Blast,*end,.9f,1.22f);
    if(a->clashTime>.62f){
        duelfx::flashAt(*end,1.2f);laser::impactBoom(*end,unit(delta),.08f);
        a->guard=0;a->hurt(700,mul(unit(delta),42));a->clashTime=0;
    }
    return true;
}
void finishBeams(){
    for(auto& a:actors)if(a && !a->opposed){
        a->clashTime=0;
        if(a->pendingShot && a->beam && a->life.hp>0 && live(a->p))hurt(*a,a->target,105,{},Beam);
        a->pendingShot=false;
    }
}
bool spectator(){return watching();}
bool hasRivals(){return !watching() && opt.lock && count(1,false)>0;}
Ped focus(){
    Actor* a=opt.lock?find(selected):nullptr;
    if(!a || !a->index || a->life.hp<=0 || !live(a->p) || planeride::controlling(a->p))return {};
    return selected;
}
Ped selectRival(V cam,V dir){
    if(!hasRivals() || !live(owner) || game::vehicle().valid() || len(dir)<.1f)return selected={};
    V origin=add(game::coords(owner),up(.48f));
    dir=unit(dir);
    Ped best{};float rank=1e6f;
    for(auto& b:actors){
        if(!b || !b->index || b->life.hp<=0 || !live(b->p) || planeride::controlling(b->p))continue;
        const V pt=add(game::coords(b->p),up(.30f)),v=sub(pt,cam);
        float dist=len(sub(pt,origin)),front=dot(dir,v);
        if(front<.1f || dist>150)continue;
        const bool held=selected==b->p;
        const float angle=std::atan2(len(sub(v,mul(dir,front))),front)*57.29578f;
        if(angle>(held?19.f:12.f)+std::max(0.f,7-dist)*1.6f)continue;
        float score=angle+.021f*dist-(held?3.2f:0.f);
        if(score>=rank)continue;
        if(game::rayHit(cam,pt,1|2|16,owner,nullptr,nullptr,nullptr) ||
           game::rayHit(origin,pt,1|2|16,owner,nullptr,nullptr,nullptr))continue;
        rank=score;best=b->p;
    }
    return selected=best;
}
bool ally(const Entity& e){auto* a=find(e);return a && !a->index;}
bool special(const Entity& e){return find(e)!=nullptr;}
void throwHeld(const Ped& p,V push){
    auto* a=find(p);
    if(!a || watching() || !a->index || !live(p))return;
    // The grab ended this frame. Do not run the generic release reset over the throw.
    a->borrowed=false;a->guard=0;a->hitDelay=0;
    ENTITY::SET_ENTITY_INVINCIBLE(p,TRUE);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p,TRUE);
    a->hurt(340.f,push);
}
bool hit(const Entity& e,float amount,V push){
    auto* a=find(e);
    if(!a)return false;
    if(watching())return true;
    if(a->index && (a->hitDelay<=0 || amount>1000)){
        if(amount>0 && amount<=325 && len(push)<1 && opt.dodge && a->dodge<=0 && a->phase==Watch &&
           !planeride::controlling(e) && a->brain.roll()<.28f+.15f*opt.difficulty){
            a->stop(.31f);a->motion=mul(side(a->face),a->flank*33);a->dodge=2.6f;
        }
        if(!a->defend(amount,push))a->hurt(amount,push);
        else flightsound::playAt(flightsound::Clap,game::coords(e),.8f,1.2f);
        a->hitDelay=.095f;
    }
    return true;
}
void reset(){
    match={};
    for(auto& t:thrown)t={};
    for(int i=0;i<capacity;++i)removeOne(i);
    owner={};selected={};defeat=false;grace=0;
}
void syncCape65(){
    static int sent=-1;static ULONGLONG retry=0;
    const auto ms=GetTickCount64();
    if(sent==opt.capeRange || ms<retry)return;
    HMODULE mod=nullptr;
    if(GetModuleHandleExW(0,L"CompanionParts.asi",&mod)){
        auto fn=reinterpret_cast<void(*)(int)>(GetProcAddress(mod,"AegisCapeRange65"));
        if(fn){fn(opt.capeRange);sent=opt.capeRange;}
        FreeLibrary(mod);
    }
    if(sent!=opt.capeRange)retry=ms+1000;
}
void tick(double now,float dt){
    syncCape65();
    if(!count() && !match.active)return;
    clockNow=now;
    if(!(game::me()==owner) || !live(owner)){reset();return;}
    dt=std::clamp(dt*world::speed(),0.f,.10f);
    player.resize(opt.self);grace-=dt;
    if(match.active && opt.respawn){
        match.finished=false;
        for(int team=0;team<2;++team){
            int missing=match.desired[team]-count(team);
            if(missing<=0){match.next[team]=0;continue;}
            if(match.next[team]<=0)match.next[team]=float(opt.delay);
            match.next[team]-=dt;
            if(match.next[team]<=0)for(int j=0;j<missing;j++)if(!queueOne(team))break;
        }
    }
    for(int i=0;i<capacity;i++){
        if(!actors[i]){thrown[i]={};continue;}
        Actor& a=*actors[i];
        a.pendingShot=a.opposed=false;a.beam=false;laser::npcBeam(i,{},{},{},false);
        if(!live(a.p)){removeOne(i,game::exists(a.p));continue;}
        if(planeride::controlling(a.p)){
            if(!a.borrowed){a.stop(.4f);a.pose(nullptr);a.borrowed=true; }
            continue;
        }
        if(a.borrowed){
            ENTITY::FREEZE_ENTITY_POSITION(a.p,FALSE);
            ENTITY::SET_ENTITY_COLLISION(a.p,TRUE,TRUE,FALSE);
            ENTITY::SET_ENTITY_INVINCIBLE(a.p,TRUE);PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(a.p,TRUE);a.borrowed=false;
            a.stop(.55f,Stunned);a.motion=vh::invoke<Vector3>(0x95BE623A0D24F67Eull,a.p,FALSE);
            if(len(a.motion)>65)a.motion=mul(unit(a.motion),65);
        }
        if(a.life.hp<=0){int team=a.index;removeOne(i,true);if(!match.active)message(team?"Rival defeated.":"Bodyguard defeated.");continue;}
        a.life.resize(a.maxLife());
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
        PED::SET_PED_CAN_RAGDOLL(a.p,FALSE);
        ENTITY::SET_ENTITY_VELOCITY(a.p,{});
        if(len(sub(game::coords(a.p),game::coords(owner)))>210){
            a.stop(.7f);a.motion={};a.escort={};place(a.p,formation(a.index,a.slot));
        }
        if(dt>0){
            trackThrow(a,dt);
            think(a,dt);
            advance(a,game::coords(a.p),dt);
            animate(a,dt);
        }
    
    }
    resolvePairs(dt);
    if(match.active && !opt.respawn && !match.finished && (!count(1) || (!count(0) && watching()))){
        match.finished=true;
        if(!opt.clean)message(!count(1)?"Allied victory.":"Rival victory.");
    }
    if(defeat){
        match={};
        for(int i=0;i<capacity;++i)if(pending[i]==2 || (actors[i] && actors[i]->index)) {
            if(actors[i] && planeride::controlling(actors[i]->p))actors[i]->life.hp=0;
            else removeOne(i);
        }
        defeat=false;message("Duel lost. All rivals dismissed.");
    }
}
void draw(){
    if(match.active && opt.clean)return;
    for(auto& a:actors)if(a && game::exists(a->p)){

        V head=game::bone(a->p,21030),at=game::coords(a->p);
        if(len(sub(head,at))>2)head=add(at,up(.72f));
        float x,y;
        if(!game::worldToScreen(add(head,up(.42f)),&x,&y) || x<=0 || y<=0 || x>=1 || y>=1)continue;
        uint32_t c=a->boss?0xFF8D26FF:a->index?0xFF3636FF:0x28F889FF;
        if(opt.lock && a->p==selected){
            float cx,cy;
            if(game::worldToScreen(add(at,up(.30f)),&cx,&cy)){
                for(int sx:{-1,1})for(int sy:{-1,1}){
                    float x1=cx+sx*ui::PX(15),y1=cy+sy*ui::PY(18);
                    ui::line(x1,y1,x1-sx*ui::PX(7),y1,2.2f,0xFF5853FF);
                    ui::line(x1,y1,x1,y1-sy*ui::PY(7),2.2f,0xFF5853FF);
                }
            }
        }
        if(opt.marker){
            for(int i=0;i<2;i++)for(int j:{-1,1})
                ui::line(x+j*ui::PX(9),y-ui::PY(10),x,y,i?3.5f:6.f,i?c:0x080A0CDB);
        }
        if(opt.bars)bar(x,y-ui::PY(opt.marker?20.f:0.f),ui::PX(70),a->life,c);
    }
    if(!watching() && count(1,false) && opt.duel && opt.bars)bar(.5f,.917f,ui::PX(224),player,0x54CFFBFF);
}

namespace {
const char* names[Total]={"NPC Laser Eyes","NPC Melee Combo","NPC Flying Punch","NPC Thunderclap","NPC Ground Smash","NPC Piercing Rush","NPC Air Tear","NPC Hammer Slam","NPC Swat","NPC Swing Throw","NPC Dive Impact","NPC Leaping Kick"};
const persist::Reg keys([]{
    for(int i=0;i<2;++i){
        persist::addInt(i?"rival_hp":"guard_super_hp",opt.health+i,500,100000);
        persist::addInt(i?"rival_aegis":"guard_aegis",opt.outfit+i,0,5);
        persist::addInt(i?"rival_model":"guard_super_model",opt.avatar+i,0,2);
        persist::addInt(i?"rival_style":"guard_super_style",opt.style+i,0,3);
        persist::addInt(i?"rival_power":"guard_super_power",opt.power+i,10,300);
    }
    persist::addInt("battle_allies",&opt.allies,1,9);
    persist::addInt("battle_rivals",&opt.enemies,1,9);
    persist::addInt("battle_bosses",&opt.bosses,0,9);
    persist::addInt("battle_delay",&opt.delay,3,60);
    persist::addInt("battle_level",&opt.difficulty,0,2);
    persist::addBool("battle_ignore",&opt.watch);
    persist::addBool("battle_clean",&opt.clean);
    persist::addBool("battle_respawn",&opt.respawn);
    persist::addBool("battle_cars",&opt.cars);
    persist::addBool("battle_damage",&opt.damage);
    persist::addInt("sn_cape_range_m",&opt.capeRange,5,200);
    persist::addInt("sn_batch",&opt.batch,1,capacity);
    persist::addBool("sn_rival_lock",&opt.lock);
    persist::addBool("sn_duel",&opt.duel);
    persist::addBool("sn_arrows",&opt.marker);
    persist::addBool("sn_bars",&opt.bars);
    persist::addBool("sn_dodge",&opt.dodge);
    persist::addBool("sn_focus",&opt.aim);
    persist::addInt("sn_hp",&opt.self,500,100000);
    persist::addInt("sn_range",&opt.range,10,180);
    for(int i=0;i<Total;++i)persist::addBool(("sn_skill_"+std::to_string(i)).c_str(),opt.allow+i);
});
bool canClear(){
    for(auto& a:actors)if(a && planeride::controlling(a->p)){message("Release your target first.");return false;}
    return true;
}
void startBattle(){
    if(!canClear() || !live(game::me()))return;
    reset();owner=game::me();match.active=true;
    match.desired[0]=std::clamp(opt.allies,1,9);
    match.desired[1]=std::clamp(opt.enemies,1,capacity-match.desired[0]);
    match.bosses=std::min(opt.bosses,match.desired[1]);
    player.heal(opt.self);grace=2;
    for(int i=0;i<9;++i)for(int team=0;team<2;++team)if(i<match.desired[team])queueOne(team);
}
void dismiss(int team,bool all=true){
    if(match.active){message("End the battle before changing teams.");return;}
    bool held=false;
    for(int i=capacity-1;i>=0;--i){
        if((actors[i]?actors[i]->index:pending[i]-1)!=team)continue;
        if(actors[i] && planeride::controlling(actors[i]->p)){held=true;continue;}
        removeOne(i);
        if(!all)return;
    }
    if(held)message("Release your target first.");
}
}
int battleMenu(){
    static int id=-1;
    if(id>=0)return id;
    id=ui::create("Super Battle","super_battle");
    ui::get(id)
        .integer("Allied Team",&opt.allies,1,9,1,"%d","Team size for the next battle. Ten fighters total.",[]{opt.enemies=std::min(opt.enemies,10-opt.allies);})
        .integer("Rival Team",&opt.enemies,1,9,1,"%d","Enemy team size including bosses.",[]{opt.allies=std::min(opt.allies,10-opt.enemies);})
        .integer("Rival Bosses",&opt.bosses,0,9,1,"%d","Orange markers. Triple health and stronger attacks. Capped at rival team size.")
        .list("Combat AI",&opt.difficulty,{"Normal","Elite","Extreme AI"},"Controls dodges, defense, damage and attack frequency for all super NPCs.")
        .toggle("Automatic Respawn",&opt.respawn,"Replenish teams after losses.")
        .integer("Respawn Interval",&opt.delay,3,60,1,"%d s","Team reinforcement delay after a loss.")
        .toggle("Ignore Player",&opt.watch,"Both sides focus on each other. Use free camera to film.")
        .toggle("Battle Vehicle Damage",&opt.cars,"Allow vehicle shockwaves and throwing empty parked vehicles at opponents during a battle.")
        .toggle("Battle Environment Damage",&opt.damage,"NPC ground and wall hits leave debris and impact marks.")
        .toggle("Hide Battle HUD",&opt.clean,"Hide the mod's arrows, lock brackets and health bars during a battle.")
        .info("Battle Score","Allied eliminations on the left, rival eliminations on the right.",[]{return std::to_string(match.score[0])+" : "+std::to_string(match.score[1]);})
        .action("Start Battle","Replace current super NPCs with the selected teams.",[]{startBattle();})
        .action("End Battle","Dismiss both teams and stop all reinforcements.",[]{if(canClear())reset();});
    return id;
}
int buildMenu(){
    int id=ui::create("Super NPCs","hero_supernpc"),skills=ui::create("NPC Skill Selection","hero_supernpc");
    const int battle=battleMenu();
    ui::get(id).link("Super Battle",battle,"Set up two teams for an automatic battle.").action("Summon Super Bodyguard","Add flying allies who defend you. Both teams share ten slots.",[]{summon(0);})
        .action("Summon Super Rival","Add enemies without resetting the current duel.",[]{summon(1);})
        .integer("Spawn Count",&opt.batch,1,capacity,1,"%d","How many to add per summon. Stops at ten total.")
        .info("Occupied Slots","Includes fighters being loaded.",[]{return std::to_string(count())+"/10";})
        .integer(i18n::language()=="zh-CN"?"保镖披风动态距离":"Guard Cape Distance",&opt.capeRange,5,200,5,"%d m",i18n::language()=="zh-CN"?"只影响保镖。超出距离固定，靠近4米后恢复。敌人披风持续模拟风力。":"Guards only. Re-enters 4 m inside the limit. Rival capes stay dynamic.")
        .toggle("Auto Lock Super Rivals",&opt.lock,"Prioritize visible super rivals near the crosshair for beams and aerial attacks.");
    for(int i=0;i<2;++i){
        auto title=i?"Rival Setup":"Bodyguard Setup";
        int m=ui::create(title,"hero_supernpc");
        ui::get(id).link(title,m,"Set model, health, damage and fighting style for this side.");
        ui::get(m).integer("Max Super HP",opt.health+i,500,100000,500,"%d","Change maximum health while preserving the remaining percentage.")
            .integer("Skill Damage",opt.power+i,10,300,10,"%d%%","Scale damage against opponents with a duel health bar.")
            .list("Combat Preference",opt.style+i,{"Mixed Combat","Close Combat","Beam Specialist","Grab Specialist"},"Changes the frequency of each attack without disabling other skills.")
            .list(i18n::language()=="zh-CN"?"\u62ab\u98ce\u6218\u8863":"Cape suit",opt.outfit+i,{"\u968f\u673a\u4e09\u5957","\u66dc\u9ed1\u8d64\u94dc","\u6781\u5730\u94f6\u949b","\u7eef\u7ea2\u78b3\u7ea4","\u4e3b\u89d2\u540c\u6b3e","\u5173\u95ed"},"\u4e0b\u6b21\u53ec\u5524\u751f\u6548\uff0c\u5173\u95ed\u540e\u4f7f\u7528\u4e0b\u65b9\u6a21\u578b\u3002")
            .list("Fighter Model",opt.avatar+i,{"Private Guard","Penthouse Guard","Heavy Coast Guard"},"Used on the next summon. Other models are tried if loading fails.");
    }
    for(int i=0;i<Total;++i)ui::get(skills).toggle(names[i],opt.allow+i,"Available to both fighters when range and terrain permit.");
    ui::get(id).link("NPC Skill Selection",skills,"Choose the skills available to both NPCs. Bullet Time stays exclusive to you.")
        .toggle("Super Duel",&opt.duel,"Track separate player HP in blue. At zero the rival leaves. Your real health and God Mode settings are unchanged.")
        .integer("Player Duel HP",&opt.self,500,100000,500,"%d","Maximum duel health. Changes preserve your current health percentage.")
        .toggle("Head Arrows",&opt.marker,"Show a green arrow above the bodyguard and a red arrow above the rival.")
        .toggle("Show Duel Health",&opt.bars,"Show NPC health overhead and your duel health at the bottom.")
        .toggle("Follow My Aim",&opt.aim,"Allow the bodyguard to attack the person or vehicle you lock onto or aim at. Off by default.")
        .integer("Protection Range",&opt.range,10,180,5,"%d m","How far the bodyguard looks for attackers around you in metres.")
        .toggle("Air Dodge",&opt.dodge,"Allow both sides to sidestep before attacking.")
        .action("Heal All Fighters","Restore NPC health and the blue player bar without changing real player health.",[]{
            player.heal(opt.self);for(auto& a:actors)if(a)a->life.heal(a->maxLife());
        })
        .action("Dismiss Super Bodyguard","Remove one ally or cancel a pending summon.",[]{dismiss(0,false);})
        .action("Dismiss Super Rival","Remove one rival or cancel a pending summon.",[]{dismiss(1,false);})
        .action("Clear Super NPCs","Dismiss all fighters and cancel queued summons.",[]{if(canClear())reset();});
    return id;
}

}
