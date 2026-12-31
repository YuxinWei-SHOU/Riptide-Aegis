#include "kerosene.h"
#include "duelfx.h"
#include "shkeys.h"
#include "superhuman.h"
#include "persist.h"
#include "supers.h"
#include "planeride.h"
#include <cmath>
namespace duelfx {
namespace {
Ped owner{};
double guardStart=-10,nextDust=0,nextWind=0,lastCrash=-1;
int swirl=0;
using V=Vector3;
V add(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
V sub(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
V mul(V a,float f){return {a.x*f,a.y*f,a.z*f};}
float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
const persist::Reg prefs([]{
    persist::addBool("flight_hold_launch",&opt.launch);
    persist::addBool("flight_dive_drag",&opt.dive);
    persist::addInt("dive_wave_metres",&opt.dragRadius,0,20);
    persist::addInt("dive_slide_metres",&opt.dragLength,6,36);
    persist::addInt("punch_cloud_size",&opt.punchSize,0,150);
    persist::addInt("punch_blast_volume",&opt.punchVolume,0,150);
    persist::addInt("dust_audio_percent",&opt.dustVolume,0,150);
    persist::addBool("arena_charge",&opt.charge);
    persist::addBool("arena_clap",&opt.clap);
    persist::addBool("arena_wake",&opt.wind);
    persist::addBool("arena_hover",&opt.hover);
    persist::addBool("arena_beams",&opt.duelBeam);
    persist::addInt("arena_npc_recovery_ms",&opt.npcRecoveryMs,400,6000);
    persist::addInt("arena_player_recovery_ms",&opt.playerRecoveryMs,400,6000);
    persist::addBool("arena_player_ragdoll",&opt.playerRagdoll);
    persist::addBool("arena_physics",&opt.physics);
    persist::addBool("arena_block",&opt.guard);
    persist::addInt("arena_chain",&opt.chain,1,10);
    persist::addInt("arena_sites",&opt.sites,1,10);
    persist::addInt("arena_life",&opt.lifetime,5,90);
    persist::addInt("arena_fx",&opt.quality,0,2);
});
}
// One sound per impact, not per particle. Heavy hits bypass the wake cooldown.
void dustSound(V at,float power,bool stream,bool localAudio){
    if(opt.dustVolume<=0 || power<=0)return;
    flightsound::ready();
    // Player takeoff is a single cue. Match the non-spatial launch sound even in freecam.
    if(localAudio){
        const float k=std::clamp(power,.05f,1.35f),vol=.01f*opt.dustVolume;
        flightsound::play(flightsound::Clap,vol*(.34f+.36f*k),1.06f-.21f*k);
        flightsound::play(k>=.94f?flightsound::Boom:flightsound::Crash,vol*(.22f+.36f*k),.95f-.14f*k);
        return;
    }
    static ULONGLONG next[4]{};
    const auto now=GetTickCount64();
    const int kind=stream?0:power<.56f?1:power<.94f?2:3;
    if(now<next[kind])return;
    next[kind]=now+(stream?(power<.32f?690:275):kind==1?155:kind==2?175:95);
    float k=std::clamp(power,.05f,1.35f),vol=.01f*opt.dustVolume;
    using namespace flightsound;
    if(stream){
        playAt(Whoosh,at,vol*(.11f+.29f*k),.67f+.28f*k);
        playAt(Step,at,vol*(.09f+.36f*k),.74f+.14f*k);
    }else if(kind==1){
        playAt(Step,at,vol*(.24f+.55f*k),.84f+.33f*k);
        playAt(Land,at,vol*(.11f+.43f*k),.86f);
    }else if(kind==2){
        playAt(Crash,at,vol*(.16f+.37f*k),.79f+.19f*k);
        playAt(Land,at,vol*.39f,.86f);
    }else{
        playAt(Clap,at,vol*(.34f+.36f*k),1.06f-.21f*k);
        playAt(Boom,at,vol*(.22f+.36f*k),.95f-.14f*k);
    }
}
void flashAt(V at,float k){
    GRAPHICS::DRAW_LIGHT_WITH_RANGE(at,255,162,86,4.f+3.f*k,185.f*k);
    if(opt.quality){pfx::once(util::joaat("ent_dst_concrete"),at,.45f*k);dustSound(at,.38f*k);}
}
void reset(){
    owner={};blocking=perfect=spent=false;guardStart=-10;tumble=0;
    nextDust=nextWind=0;lastCrash=-1;
}
void tick(double t,float dt){
    now=t;
    const auto me=game::me();
    if(!game::exists(me) || (ENTITY::IS_ENTITY_DEAD(me)&255) || !superhuman::allOn()){
        reset();return;
    }
    if(!(owner==me)){reset();owner=me;}
    tumble=std::max(0.f,tumble-dt);
    bool held=opt.guard && shkeys::down(shkeys::Block) && !ui::isOpen() && !ui::textInputActive() &&
        !ui::capturingKey() && !builder::active() && !game::vehicle().valid() && !planeride::active() && !shkeys::down(shkeys::Laser);
    if(held && !blocking)guardStart=t,spent=false;
    blocking=held;perfect=held && !spent && t-guardStart<.22;
}
void wake(const Ped& me,V at,V v,float floor,float high,double t){
    if(high<-.2f || high>5.f || floor < -10000 || t<nextDust)return;
    float speed=std::hypot(v.x,v.y);
    bool fast=speed>=18;
    if(fast?!opt.wind:(!opt.hover || speed>6 || high>2.8f || std::abs(v.z)>5))return;
    nextDust=t+(fast?.065:.20)*(opt.quality==0?2.:opt.quality==1?1.:.72);
    V forward=fast?V{v.x/speed,v.y/speed,0}:V{0,1,0};
    V right={forward.y,-forward.x,0},base={at.x,at.y,floor+.16f};
    if(flightfx::settings().dust && flightfx::settings().dustAmount>0){
        const float scale=(fast?.74f:.34f)*std::sqrt(flightfx::settings().dustAmount)*(1-high*.11f);
        for(int sign:{-1,1}){
            float a=float(swirl%96)*.46f;
            V off=fast?add(mul(forward,-1.2f),mul(right,sign*1.55f)):V{sign*std::sin(a),sign*std::cos(a),0};
            pfx::once(util::joaat("wheel_disp_dirt_dry"),add(base,off),scale);
        }
        dustSound(base,fast?.72f:.22f,true);
        ++swirl;
    }
    if(!fast || speed<30 || t<nextWind)return;
    nextWind=t+.21;
    auto push=[&](Entity e,bool car){
        if(!fun::fairTarget(e) || supers::special(e) || ENTITY::_IS_ENTITY_FROZEN(e) || ENTITY::IS_ENTITY_ATTACHED(e) || ENTITY::IS_ENTITY_DEAD(e))return;
        V p=game::coords(e),d=sub(p,base);
        float side=dot(d,right);
        if(std::abs(side)>5.8f || std::abs(d.z)>2.4f || std::abs(dot(d,forward))>6 ||
            game::rayHit(at,p,1|16,me,nullptr,nullptr,nullptr))return;
        float k=std::clamp(speed/90.f,.45f,1.f)*(1-std::abs(side)*.095f);
        V lateral=mul(right,side>=0?k:-k);
        if(car){
            const auto driver=VEHICLE::GET_PED_IN_VEHICLE_SEAT(e,-1);
            if(game::exists(driver)&&!fun::fairTarget(driver))return;
            auto vel=vh::invoke<V>(0x95BE623A0D24F67Eull,e,FALSE);
            ENTITY::SET_ENTITY_VELOCITY(e,add(vel,add(mul(lateral,1.45f),V{0,0,.65f*k})));
        }else if(PED::IS_PED_HUMAN(e) && !PED::IS_PED_IN_ANY_VEHICLE(e,FALSE,FALSE,FALSE))
            hero::throwAt(e,add(mul(lateral,10),V{0,0,3.3f*k}));
    };
    for(auto p:game::nearbyPeds(10,18))push(p,false);
    for(auto e:game::nearbyVehicles(11,10))push(e,true);
}
void collision(V at,V normal,float speed,double t,bool floor){
    if(!opt.physics || speed<12 || t-lastCrash<.075)return;
    lastCrash=t;
    const float k=std::clamp(speed/43.f,.42f,1.f);
    flightfx::hit(at,normal,k,floor,t);
    if(!floor){
        V along=std::abs(normal.z)<.85f?V{0,0,1}:V{1,0,0};
        flightfx::scorch(at,normal,along,2.25f*k,float(opt.lifetime));
        if(opt.quality)pfx::once(util::joaat("ent_dst_concrete"),at,1.3f*k);
    }
    flightsound::playAt(floor?flightsound::Land:flightsound::Wall,at,.9f,.86f);
}
int menu(){
    int id=ui::create("Combat and Effects","combat_fx");
    const int battle=supers::battleMenu();
    ui::get(id).link("Super Battle",battle,"Set up two teams for an automatic battle.")
      .integer("Punch Cloud Size",&opt.punchSize,0,150,5,"%d%%","Cloud rings on punches, knockbacks and ground impacts for you and super NPCs. Zero disables them.")
      .integer("Punch Blast Volume",&opt.punchVolume,0,150,5,"%d%%","Blast volume for your hits and super NPC hits. Zero keeps the original impact sounds.")
      .integer("Dust Sound Volume",&opt.dustVolume,0,150,5,"%d%%","Takeoff, ground strikes, drag rumble, fractures and low flight dust. Zero keeps the original action sounds.")
      .toggle("Charged Takeoff",&opt.launch,"Hold Take Off on the ground to crouch. Release to launch. Full charge in two seconds.")
      .toggle("Dive and Drag",&opt.dive,"Use Dive and Drag in flight on a locked pedestrian. Bind the key under Flying Hotkeys.")
      .integer("Dive Shockwave Radius",&opt.dragRadius,0,20,1,"%d m","Range ahead of the impact and along the slide. Zero disables collateral hits.")
      .integer("Ground Slide Distance",&opt.dragLength,6,36,1,"%d m","Maximum slide distance. Walls and ledges stop the slide.")
      .integer("Air Punch Chain",&opt.chain,1,10,1,"%d","Hold Air Punch to attack distinct nearby targets. One disables chaining.")
      .toggle("Super Block",&opt.guard,"Hold the block key during super combat. The first 0.22 seconds counter a melee strike.")
      .toggle("Impact Recovery",&opt.physics,"Tumble, ricochet and recover after a powerful hit.")
      .integer("NPC击飞恢复时间",&opt.npcRecoveryMs,400,6000,100,"%d ms","开启击飞与恢复后，保镖和敌方超能力者被重击后保持布娃娃的时间。默认1600毫秒。")
      .toggle("主角被击飞时布娃娃",&opt.playerRagdoll,"NPC重击命中时暂时解除防倒地，空中受击后自动恢复飞行。成功格挡可抵消。")
      .integer("主角击飞恢复时间",&opt.playerRecoveryMs,400,6000,50,"%d ms","主角被超能力NPC击飞后的布娃娃时长。默认1050毫秒，空中受击后恢复飞行。")
      .toggle("Charged Laser",&opt.charge,"Hold Laser Eyes for two seconds to increase beam width, brightness and damage.")
      .toggle("Charged Clap",&opt.clap,"Hold the assigned Thunderclap key, then release. Full power at 1.5 seconds.")
      .toggle("Beam Clash",&opt.duelBeam,"Opposing eye beams meet between fighters. Maintain fire to push back.")
      .toggle("Ground Wake",&opt.wind,"Fast low flight blows dust, pedestrians and vehicles sideways.")
      .toggle("Hover Dust",&opt.hover,"Light dust when hovering near the ground.")
      .integer("Retained Cracks",&opt.sites,1,10,1,"%d","Maximum number of ground impact sites kept at once.")
      .integer("Crack Duration",&opt.lifetime,5,90,5,"%d s","Duration of new impact decals in seconds.")
      .list("Combat Effects Quality",&opt.quality,{"Low","Medium","High"},"Controls wake density, impact debris and distant combat effects.");
    return id;
}
}
