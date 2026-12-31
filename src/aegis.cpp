#include "kerosene.h"
#include "aegis.h"
#include "shkeys.h"
#include "superhuman.h"
#include "persist.h"
#include "rfight.h"
#include "duelfx.h"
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
const persist::Reg prefs([]{
    persist::addBool("aegis_cape",&cape);
    persist::addBool("aegis_tap",&gesture);
    persist::addBool("aegis_sound",&sounds);
    persist::addInt("aegis_width",&fit,90,120);
    persist::addInt("aegis_v2_glow",&glow,0,400);
    persist::addInt("aegis_duration",&duration,8,35);
    persist::addBool("aegis_lining",&lining);
    persist::addInt("aegis_light",&lightGain,60,220);
    persist::addInt("aegis_soft",&softness,0,100);
    persist::addInt("aegis_shadow",&shadow,0,100);
    persist::addInt("aegis_smooth",&smooth,0,100);
});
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
    HMODULE m=nullptr;
    if(!GetModuleHandleExW(0,L"AegisWardrobe.asi",&m))return 0;
    auto api=reinterpret_cast<int(*)(int,int)>(GetProcAddress(m,"AegisWardrobe59"));
    int state=api?api(native?wearer:game::lead(),op):0;FreeLibrary(m);return state;
}
int formation(int value){
    HMODULE m=nullptr;
    if(!GetModuleHandleExW(0,L"CompanionParts.asi",&m))return -1;
    auto fn=reinterpret_cast<int(*)(int)>(GetProcAddress(m,"AegisFormation53"));
    int result=fn?fn(value):-1;FreeLibrary(m);return result;
}
// Formation light is separate from the local visor lighting.
void illuminate(V at,int green,float radius,float intensity){
    GRAPHICS::DRAW_LIGHT_WITH_RANGE({at.x,at.y,at.z},255,green,green/3,radius,intensity);
}
// The wardrobe chooses a material tile on the actual skull mesh.
void lensLevel(int level){
    static int sent=-1;
    level=std::clamp(level,0,400);
    if(level>0)level=std::min(400,125+int(275*std::sqrt(level/400.f)));
    if(level==sent)return;
    HMODULE m=nullptr;
    if(!GetModuleHandleExW(0,L"CompanionParts.asi",&m))return;
    auto fn=reinterpret_cast<void(*)(int)>(GetProcAddress(m,"AegisLens54"));
    if(fn){fn(level);sent=level;}
    FreeLibrary(m);
}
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
int menu(){
    int id=ui::create("Aegis Suit","aegis");
    const bool zh=i18n::language()=="zh-CN";
    ui::get(id).action("Suit Up / Retract",zh?"杰森开启超能力后按K穿脱战衣，再按可反向播放。":"Toggle as Jason with Superhuman on. Press again to reverse.",[]{request=true;})
       .val([]{return shkeys::text(shkeys::Suit);})
       .info("Suit renderer",zh?"展开和收回全程使用游戏骨骼蒙皮。":"The game skins the suit throughout formation and retraction.",[]{return i18n::tr(formation(-2)>=0?"Game wardrobe":"Wardrobe unavailable.");})
       .info("Status",zh?"等待战衣材质和骨骼就绪。":"Wait for materials and bones.",[]{
          if(native && (progress<1 || !wear))return i18n::tr("Changing suit");
          return i18n::tr(wardrobe(4)>=2?"Suit on":"Suit off");})
       .toggle("Cape",&cape,"Show a striped cape that reacts to motion.")
       .toggle("Chest Tap",&gesture,"Reach for the crest when standing still.")
       .toggle("Suit Sounds",&sounds,"Play the formation and helmet sounds.")
       .integer("Eye Light",&glow,0,400,25,"%d%%",zh?"调节目镜亮度与红色光芯，0关闭，不影响激光束。":"Native visor core and rim. Zero switches both off.")
       .integer("Suit Duration",&duration,8,35,1,"%d","Tenths of a second. 16 means 1.6 seconds.");
    return id;
}
}
