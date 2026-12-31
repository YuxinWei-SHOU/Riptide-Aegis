#define NOMINMAX
#include <windows.h>
#include "aegis.h"
#include "rfight.h"
#include <string>
#include <cassert>
#include <cstdio>
#include <map>
#include <utility>
using Vector3=aegis::V;
struct Ped {int id=0;uint64_t a=1,b=2;bool valid()const{return id>0;}bool operator!=(Ped a)const{return a.id!=id;}bool operator==(Ped a)const{return a.id==id;}};
bool fp=false,keyDown=false,air=false,enabled=true,dead=false,inCar=false;
int state=2,person=1,snd=0,taps=0,alerts=0,releases=0;
namespace hero {std::map<std::string,int> tags;int boneTag(std::string name){if(!tags.count(name))tags[name]=int(tags.size()+1);return tags[name];}}
namespace game {Ped me(){return {1};}Ped vehicle(){return {inCar?2:0};} int lead(){return person;}std::map<int,Vector3> sk;
Vector3 coords(Ped){return {0,0,1};}Vector3 bone(Ped,int id){return sk[id];}}
namespace shkeys {int Suit=0;bool pressed(int){return std::exchange(keyDown,false);}}
namespace superhuman {bool allOn(){return enabled;}}
namespace rfly {bool busy(){return air;}}
namespace strike {bool active(){return false;}}
namespace duelfx {bool blocking=false;}
namespace hulk {bool active(){return false;}}
namespace firstperson{bool on(){return fp;}}
int levels=0;int alpha=255;bool recent=true;

namespace player {struct Player{bool invisible=false;};Player& state(){static Player p;return p;}}
namespace noclip {bool active(){return false;}}
namespace game {bool exists(Ped p){return p.valid();}}
namespace STREAMING {bool IS_PLAYER_SWITCH_IN_PROGRESS(){return false;}}
namespace MISC {float GET_WIND_SPEED(){return 5;}float GET_RAIN_LEVEL(){return .18f;}}

namespace CAM {bool IS_SCREEN_FADED_OUT(){return false;}}
namespace ENTITY {int GET_ENTITY_ALPHA(Ped){return alpha;}bool IS_ENTITY_VISIBLE(Ped){return alpha!=0;}
void RESET_ENTITY_ALPHA(Ped){alpha=255;}void SET_ENTITY_ALPHA(Ped,int a,int){alpha=a;levels|=1<<(a/51);}
int IS_ENTITY_DEAD(Ped){return dead;} bool IS_ENTITY_IN_AIR(Ped){return air;}float GET_ENTITY_SPEED(Ped){return 0;}}
namespace PED {bool IS_PED_ON_FOOT(Ped){return !air;}bool IS_PED_RAGDOLL(Ped){return false;}}
namespace flightpose {struct Fit{};void end(){++releases;}bool chestTap(Ped,const rflight::Body&,float v){assert(v>=0&&v<=1);++taps;return true;}}
namespace flightsound {enum Sound{Car,Whoosh};void ready(){}void play(Sound,float,float){++snd;}}
namespace util {void notify(const char*,...){++alerts;}}
namespace i18n {std::string tr(const char* text){return text;}}

int hp=200,cleanCalls=0;
namespace ENTITY {int GET_ENTITY_HEALTH(Ped){return hp;}}
namespace PED {void CLEAR_PED_BLOOD_DAMAGE(Ped){cleanCalls++;}}
int configured=1,equipped=0,calls=0,lamps=0;
namespace GRAPHICS {void DRAW_LIGHT_WITH_RANGE(Vector3 a,int,int g,int,float radius,float intensity){assert(std::isfinite(a.x+a.y+a.z+intensity));if(g==32){assert(radius<=.0261f && intensity>0 && intensity<270);lamps++;}}}

int available=1,phase=1000,sparks=0;
namespace util {uint32_t joaat(const char*){return 1;}}
namespace pfx {void timed(uint32_t,Vector3 v,float scale,double seconds){++sparks;assert(std::isfinite(v.x+v.y+v.z)&&scale<.12&&seconds<=.069);}}
namespace ENTITY {
bool DOES_ENTITY_HAVE_DRAWABLE(Ped){return true;}
int GET_ENTITY_BONE_INDEX_BY_NAME(Ped,int h){return h==1774255576?225:h==556388013?226:h==812664339?231:-1;}
Vector3 GET_WORLD_POSITION_OF_ENTITY_BONE(Ped,int i){return game::sk[i];}
}
namespace CAM {Vector3 camera{0,2,1.7};Vector3 GET_FINAL_RENDERED_CAM_COORD(){return camera;}}
namespace util {void log(const char*,...){}}
static int alive=0,created=0,stopped=0,attempts=0,peak=0;static bool fail=false;
static int hour=14;
namespace CLOCK {int GET_CLOCK_HOURS(){return hour;}}
namespace GRAPHICS {
int DOES_PARTICLE_FX_LOOPED_EXIST(int h){return h>0;}
void SET_PARTICLE_FX_LOOPED_COLOUR(int h,float r,float g,float b,int){assert(h>0 && r>g && r>b);}
void SET_PARTICLE_FX_LOOPED_ALPHA(int h,float a){assert(h>0 && a>=0 && a<=1);}
void SET_PARTICLE_FX_LOOPED_OFFSETS(int h,Vector3 p,Vector3){assert(h>0&&std::isfinite(p.x+p.y+p.z));}
}
namespace pfx {
bool ready(){return true;}
int start(uint32_t,Vector3,float size){++attempts;if(fail)return 0;assert(size<.02f);peak=std::max(peak,++alive);assert(peak<=2);return ++created;}
void stop(int& h){assert(h>0 && alive);--alive;h=0;++stopped;}
}
int lod=90;
namespace ENTITY {void SET_ENTITY_LOD_DIST(Ped,int d){lod=d;}int GET_ENTITY_LOD_DIST(Ped){return lod;}}
namespace INTERIOR{int GET_INTERIOR_FROM_ENTITY(Ped){return 0;}}
namespace aegis {
namespace {
bool cape=true,gesture=true,sounds=true,request=false,wear=false,posing=false;
int fit=100,glow=165,duration=16,lightGain=125,softness=78,shadow=83,smooth=52;
bool lining=true;float progress=0,arming=0;
Ped covered{};int legacyAlpha=0;
constexpr wchar_t marker[]=L"RIPTIDE_AEGIS_V2_ALPHA";
std::wstring identity(Ped p){
    return std::to_wstring(GetCurrentProcessId())+L"/"+std::to_wstring(p.a)+L"/"+std::to_wstring(p.b);
}
void reveal(){
    if(!covered.valid())return;
    if(game::exists(covered) && ENTITY::GET_ENTITY_ALPHA(covered)==legacyAlpha)ENTITY::RESET_ENTITY_ALPHA(covered);
    covered={};SetEnvironmentVariableW(marker,nullptr);
}
Ped owner{};
double pending=-1;
V vec(Vector3 v){return {v.x,v.y,v.z};}
struct Tags{
    int thigh,knee,ankle,toe,shoulder,elbow,wrist,knuckle,eye;
    int finger[5][3];
    Tags(const char* side){
        auto id=[side](const char* name){return hero::boneTag(std::string("SKEL_")+side+"_"+name);};
        thigh=id("Thigh");knee=id("Calf");ankle=id("Foot");toe=id("Toe0");
        shoulder=id("UpperArm");elbow=id("Forearm");wrist=id("Hand");knuckle=id("Finger21");
        for(int f=0;f<5;f++)for(int k=0;k<3;k++)
            finger[f][k]=id(("Finger"+std::to_string(f)+std::to_string(f?k+1:k)).c_str());
        eye=hero::boneTag(std::string("FB_")+side+"_EYEBALL");
    }
};
bool capture(Ped me,Pose& p){
    static const Tags tags[2]={{"L"},{"R"}};
    static const int hips=hero::boneTag("SKEL_Pelvis"),head=hero::boneTag("SKEL_Head");
    auto bone=[&](int tag){return vec(game::bone(me,tag));};
    auto valid=[](V a,V b,float lo,float hi){float l=length(a-b);return l>=lo && l<=hi;};
    p.pelvis=bone(hips);p.head=bone(head);
    V origin=vec(game::coords(me));
    if(!valid(p.pelvis,origin,0,3.2f)||!valid(p.head,p.pelvis,.27f,1.05f))return false;
    for(int i=0;i<2;i++){
        auto& h=p.side[i];auto& t=tags[i];
        h={bone(t.thigh),bone(t.knee),bone(t.ankle),bone(t.toe),bone(t.shoulder),bone(t.elbow),bone(t.wrist),bone(t.knuckle),bone(t.eye)};
        if(!valid(h.thigh,p.pelvis,.015f,.37f)||!valid(h.knee,h.thigh,.18f,.78f)||!valid(h.ankle,h.knee,.17f,.76f)||
           !valid(h.shoulder,p.pelvis,.25f,.92f)||!valid(h.elbow,h.shoulder,.11f,.66f)||!valid(h.wrist,h.elbow,.09f,.57f))return false;
        if(!valid(h.knuckle,h.wrist,.025f,.18f))h.knuckle=h.wrist+unit(h.wrist-h.elbow)*.087f;
    }
    const auto& l=p.side[0];const auto& r=p.side[1];
    if(!valid(l.shoulder,r.shoulder,.12f,.8f))return false;
    Basis upper=axes(p.pelvis,(l.shoulder+r.shoulder)*.5f-p.pelvis,r.shoulder-l.shoulder);
    p.forward=upper.y;
    for(auto& h:p.side)if(!valid(h.ankle,h.toe,.055f,.34f))h.toe=h.ankle+upper.dir({0,.17f,-.053f});
    return true;
}
// Reuse the transformation pose only. Keep lengths, never positions or game geometry.
struct Tap : rfight::Fighter{
    void shape(){
        using namespace rflight;
        double a[kJoints];std::copy_n(kPose[p_stand],kJoints,a);
        a[j_Rraise]=41;a[j_RelbowOut]=60;a[j_Relbow]=115;a[j_Rfist]=.13;
        solve(a,body);
        reach(1,hips+rflight::V{-.026,.403,.214},1.,false);
    }
};
bool native=false;
int target=0,wearer=-1;
int wardrobe(int op=0){
 if(op==4)return equipped;
 if(op){configured=op;calls++;if(op==1)equipped=0;}
 return configured;
}
int formation(int op){
 if(op==-2)return available;
 if(op==-3)phase=0;
 else if(op==-1)phase=1000;
 else phase=op;
 assert(phase>=0&&phase<=1000);
 return available;
}
// Formation light is separate from the emissive visor.
void illuminate(V at,int green,float radius,float intensity){
    GRAPHICS::DRAW_LIGHT_WITH_RANGE({at.x,at.y,at.z},255,green,green/3,radius,intensity);
}
// The wardrobe chooses a material tile on the actual skull mesh.
int lampValue=0;void lensLevel(int n){lampValue=n;}
// The red core and halo are baked into the skull-weighted lens only.
struct LODScope {
 Ped ped{};int original=-1;double check=0;
 void clear(){
    if(ped.valid() && game::exists(ped) && original>=0 && ENTITY::GET_ENTITY_LOD_DIST(ped)==1000)
        ENTITY::SET_ENTITY_LOD_DIST(ped,original);
    ped={};original=-1;check=0;
 }
 void update(Ped me,double now){
    if(ped!=me){clear();ped=me;original=ENTITY::GET_ENTITY_LOD_DIST(me);}
    if(now<check)return;
    check=now+.8;
    int d=ENTITY::GET_ENTITY_LOD_DIST(me);
    if(original>=0 && d>=0 && d<1000)ENTITY::SET_ENTITY_LOD_DIST(me,1000);
 }
} lod59;
void nanowave(const Pose& p,float t,float old){
    V top=(p.side[0].shoulder+p.side[1].shoulder)*.5f,sternum=mix(p.pelvis,top,.82f)+p.forward*.18f;
    auto ease=[](float u){u=std::clamp(u,0.f,1.f);return u*u*(3-2*u);};
    float power=ease(t*14)*ease((1-t)*11);
    static const auto ember=util::joaat("ent_amb_scrape_sparks_loop"),
        flash=util::joaat("ent_anm_electric_sparks_burst_loop"),arc=util::joaat("ent_amb_electric_crackle");
    int beat=int(t*38);
    bool emit=beat!=int(old*38) && t>.014f && t<.968f;
    auto fleck=[&](uint32_t fx,V q,float size){
        pfx::timed(fx,{q.x,q.y,q.z},size,.028+.007*(beat%3));
    };
    auto edge=[&](V q,float fade){
        if(fade<.02f)return;
        illuminate(q,115,.128f,6.1f*fade);
        V trail=q-p.forward*.032f;
        GRAPHICS::DRAW_LIGHT_WITH_RANGE({trail.x,trail.y,trail.z},49,159,255,.103f,4.1f*fade);
    };
    if(emit && t<.08f)fleck(flash,sternum,.056f);
    for(int i=0;i<2;i++){
        const auto& a=p.side[i];
        V arm=t<.25f?mix(sternum,a.shoulder,ease(t*4)):t<.44f?mix(a.shoulder,a.elbow,ease((t-.25f)/.19f)):mix(a.elbow,a.knuckle,ease((t-.44f)/.23f));
        arm=arm+p.forward*.054f;
        edge(arm,power*ease((.67f-t)*10));
        V leg=t<.36f?mix(sternum,a.thigh+p.forward*.12f,ease(t/.36f)):t<.57f?mix(a.thigh+p.forward*.12f,a.knee,ease((t-.36f)/.21f)):mix(a.knee,a.toe,ease((t-.57f)/.23f));
        leg=leg+p.forward*.059f;
        edge(leg,power*ease((.81f-t)*10)*ease((t-.13f)*10));
        V rim=mix(a.shoulder,p.head,ease((t-.74f)/.24f))+p.forward*.078f;
        if(t>.74f)edge(rim,power*ease((t-.74f)*9)*.52f);
        if(!emit || t<.06f || (i && beat%3==1))continue;
        bool hands=t<.25f || (t<.66f && (beat+i)%2==0);
        V front=t>.8f?rim:hands?arm:leg;
        V bend=unit(a.shoulder-top)*(.014f*sinf(beat*2.37f+i));
        if((beat+i)%3!=0 || t<=.07f || t>=.95f)fleck((beat+2*i)%5==0?flash:ember,front+bend,t>.8f?.026f:.038f+.008f*cosf(beat*1.8f+i));
        // Branch along the moving edge, never leave a loop on the body.
        if((beat+i)%3==0 && t>.07f && t<.95f){
            V across=unit(a.shoulder-top);
            V q=front+across*(.017f*cosf(beat*2.7f))+p.forward*.009f;
            fleck(arc,q,t>.75f?.033f:.054f);
            V tip=q+across*.022f+p.forward*.007f;

            GRAPHICS::DRAW_LIGHT_WITH_RANGE({tip.x,tip.y,tip.z},91,176,255,.091f,3.8f*power);
        }
    }
}
void release(){
    if(posing && !rfly::busy() && !strike::active() && !duelfx::blocking && !hulk::active())flightpose::end();
    posing=false;
}
void sound(flightsound::Sound s,float level,float rate){
    if(sounds){flightsound::ready();flightsound::play(s,level,rate);}
}
void tell(const char* text){util::notify("%s",i18n::tr(text).c_str());}
}
void recover(){
    wchar_t buf[128]{};
    DWORD n=GetEnvironmentVariableW(marker,buf,128);
    if(n>0 && n<128 && identity(game::me())==buf){
        covered=game::me();legacyAlpha=ENTITY::GET_ENTITY_ALPHA(covered);
        reveal();
    }
}
void stop(){
    lod59.clear();
    if(native){if(target)wardrobe(1);formation(target?-3:-1);}
    native=false;target=0;wearer=-1;
    reveal();release();wear=request=false;owner={};progress=arming=0;pending=-1;
}
bool snapshot(Pose&){return false;} // Native formation and retraction never submit an overlay mesh.
void tick(double now,float dt,bool blocked,bool poseFree){
    const auto me=game::me();
    const int lead=game::lead();
    if(native && lead!=wearer){stop();return;}
    const int worn=lead==1?wardrobe(4):0;
    int light=native?int(glow*std::clamp((progress-.93f)/.065f,0.f,1.f)+.5f):glow;
    if(worn>=2)lensLevel(light);
    if(worn>=2 && lead==1 && game::exists(me) && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()){
        int hp=ENTITY::GET_ENTITY_HEALTH(me);
        if(hp>0)lod59.update(me,now);else lod59.clear();
    }else lod59.clear();
    bool press=shkeys::pressed(shkeys::Suit);
    // Only one wardrobe action can start per interval, including the menu path.
    // Hold the active outfit through a reversal, without unloading the drawables.
    static double lastToggle=-100;
    bool toggle=(request || (press && !blocked)) && (now<lastToggle || now-lastToggle>=.32);
    request=false;
    if(!native && !toggle && !wear && progress<=0 && !posing){
        return;
    }
    if(!superhuman::allOn() || game::vehicle().valid() || hulk::active() || (ENTITY::IS_ENTITY_DEAD(me)&255) ||
        (owner.valid() && !(owner==me))){
        stop();if(toggle)tell("Enable Superhuman on foot first.");return;
    }
    if(lead!=1){
        stop();if(toggle)tell("Aegis requires Jason.");return;
    }
    if(!native){
        if(!toggle)return;
        int active=wardrobe();
        if(!active || formation(-2)<0){tell("Wardrobe unavailable.");return;}
        lastToggle=now;wearer=lead;native=true;owner=me;arming=0;pending=now;
        wear=active==1;progress=wear?0.f:1.f;
        target=wear?(cape?2:3):active;
        flightsound::ready();
        formation(wear?0:1000);
        if(wear)wardrobe(target);
        else sound(flightsound::Whoosh,.45f,.78f);
    }else if(toggle){
        lastToggle=now;
        if(progress>=1 && wear){formation(1000);pending=now;}
        wear=!wear;
        if(!wear){release();sound(flightsound::Whoosh,.45f,.78f);}
        else sound(flightsound::Whoosh,.5f,1.22f);
    }
    if(!wear && progress<=0){stop();return;}
    const int active=wardrobe();
    if(!active || formation(-2)<0){stop();return;}
    if(active!=target || wardrobe(4)!=target || (pending>=0 && formation(-2)==0)){
        if(pending<0){target=0;stop();return;}
        if(now-pending>10){stop();tell("Wardrobe unavailable.");}
        return;
    }
    pending=-1;
    if(progress>=1 && wear){
        if(target!=(cape?2:3)){target=cape?2:3;wardrobe(target);pending=now;return;}
        return;
    }
    if(wear && arming<.84f){
        bool canTap=gesture && poseFree && !duelfx::blocking && !rfly::busy() && !strike::active() &&
            PED::IS_PED_ON_FOOT(me) && !ENTITY::IS_ENTITY_IN_AIR(me) && !PED::IS_PED_RAGDOLL(me) && ENTITY::GET_ENTITY_SPEED(me)<.25f;
        arming+=std::clamp(dt,0.f,.1f);
        if(canTap && arming<.84f){
            static const Tap tap=[](){Tap t;t.shape();return t;}();
            float t=std::clamp(std::min(arming/.34f,(.84f-arming)/.38f),0.f,1.f);
            posing=flightpose::chestTap(me,tap.body,t*t*t*(t*(6*t-15)+10));
            if(posing && arming<.34f)return;
        }else{release();arming=.84f;}
    }
    if(wear && progress==0)sound(flightsound::Whoosh,.64f,1.31f);
    float old=progress;
    progress=std::clamp(progress+std::clamp(dt,0.f,.075f)*(wear?10.f:-12.f)/duration,0.f,1.f);
    formation(int(progress*1000+.5f));
    if(progress>=1 && wear){release();formation(-1);sound(flightsound::Car,.29f,1.55f);lensLevel(glow);return;}
    if(progress<=0 && !wear){stop();return;}
    if(!firstperson::on() && !CAM::IS_SCREEN_FADED_OUT() && !player::state().invisible && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()){
        // Only the light and the short-lived flecks use sampled positions. The suit stays on the game skeleton.
        Pose p;
        if(capture(me,p)){nanowave(p,progress,old);}
    }
}
}
using namespace aegis;
int main(){
 setvbuf(stdout,nullptr,_IONBF,0);Tap t;t.shape();auto v=t.hand(1);v.x-=t.hips.x;v.y-=t.hips.y;v.z-=t.hips.z;printf("tap xyz %.3f %.3f %.3f\\n",v.x,v.y,v.z);
 assert(std::hypot(v.x+.026,v.y-.403,v.z-.214)<.06);
 game::sk[hero::boneTag("SKEL_Pelvis")]={0,0,1};game::sk[hero::boneTag("SKEL_Head")]={0,0,1.696f};
 for(int i=0;i<2;i++){
    Tags t(i?"R":"L");float x=i?1.f:-1.f;
    game::sk[t.thigh]={x*.105f,0,1};game::sk[t.knee]={x*.12f,0,.55f};game::sk[t.ankle]={x*.133f,0,.095f};
    game::sk[t.shoulder]={x*.204f,0,1.501f};game::sk[t.elbow]={x*.29f,0,1.21f};game::sk[t.wrist]={x*.31f,0,.93f};
 }
 Pose p;Mesh mesh;double now=0;
 assert(capture(game::me(),p));
 auto step=[&](int n=1,bool blocked=false){while(n--){now+=1./60;tick(now,1.f/60,blocked,!air);assert(!snapshot(p));assert(alpha==255);}};
 for(int i=0;i<2;i++)game::sk[Tags(i?"R":"L").eye]={i?.032f:-.032f,.1f,1.75f};
 keyDown=true;step(1,true);assert(!wear);
 available=0;keyDown=true;step(3);assert(native && wear && phase==0 && configured==2);
 equipped=2;step(8);assert(!taps && !phase);available=1;
 step(50);assert(progress>.1f&&progress<.6f && taps>0 && phase>0 && !lampValue);
 int saved=phase;keyDown=true;step(9);assert(phase<saved && !wear && configured==2);
 keyDown=true;step(1);assert(!wear);step(10);
 keyDown=true;step(115);assert(phase==1000 && native && wear && progress==1 && !lamps && alive==0 && lampValue>1 && sparks);
 assert(lod==1000 && !attempts);fp=true;step();fp=false;step(75);assert(!attempts);
 glow=0;step();assert(!lampValue);glow=155;
 cape=false;step();assert(configured==3);equipped=3;step(4);assert(progress==1 && lampValue>1);
 keyDown=true;step(25);assert(!wear && phase>0 && phase<1000 && configured==3 && !lampValue);
 step(78);assert(!native && !wear && !phase && configured==1);
 configured=2;equipped=2;step(2);assert(lampValue>1);hp--;step(2);assert(cleanCalls==0 && hp==199);
 glow=0;step();assert(lampValue==0);glow=155;
 keyDown=true;step(100);assert(!native && configured==1);
 keyDown=true;step(1);keyDown=true;step(2);assert(native && configured==3);step(18);keyDown=true;step(2);assert(!native && configured==1);step(20);
 state=3;air=true;keyDown=true;step();equipped=3;int t0=taps;step(110);assert(taps==t0 && progress==1 && lampValue>1);
 inCar=true;step();assert(!wear && !native && configured==1);inCar=false;step(22);
 keyDown=true;step(680);assert(!wear && configured==1 && alerts);
 available=-1;keyDown=true;step();assert(!native && configured==1);
 for(int i=0;i<2;i++){
  auto& e=p.side[i];e.shoulder={i?.18f:-.18f,0,.53f};e.thigh={i?.13f:-.13f,0,.12f};
 }
 for(int fps:{24,60,120})for(int dir:{-1,1}){
  int count=sparks;
  for(int i=0;i<fps;i++){
   float u=float(i)/fps,v=float(i+1)/fps;
   nanowave(p,dir>0?v:1-v,dir>0?u:1-u);
  }
  printf("sparks %d fps: %d\n",fps,sparks-count);assert(sparks-count>=26 && sparks-count<=72);
 }
 puts("Spark budget: equip and retract at 24/60/120 fps OK");
 available=1;air=false;inCar=false;glow=50;duration=25;
 for(int k=0;k<120;k++){
    hour=k%24;person=0;step(25);keyDown=true;step();assert(!native && !wear && lod==90);person=1;
    step(24);keyDown=true;step();equipped=configured;step(185);
    assert(wear && !alive && wearer==person && lod==1000);keyDown=true;step(158);
    assert(!native && !wear && !alive && created==stopped);
 }
 assert(!attempts && lod==90);
 keyDown=true;step();equipped=configured;step(180);person=1-person;step();assert(!native && lod==90);person=1;
 for(int k=0;k<1000;k++){
    keyDown=true;step();equipped=configured>1?configured:0;
 }
 stop();assert(!alive && created==stopped);
 printf("120 wear cycles, 1000 rapid inputs, max %d free cores; %d allocations / %d releases; switch OK\\n",peak,created,stopped);
 puts("Native only: load, chest, no DLSS mesh, sparks, reversal, visor, cape, F5, cancel, air, vehicle and timeout OK");
}
