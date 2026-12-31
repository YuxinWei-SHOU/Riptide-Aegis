#include <vector>
#include <cstdio>
#include <cmath>
#include <cassert>
#include <string>
#include <algorithm>
struct Entity{int id;bool valid()const{return id!=0;}bool operator==(Entity e)const{return id==e.id;}};
using Ped=Entity;using Vehicle=Entity;
struct Vector3{float x,y,z;};
struct Options{int landForce=0;}g_o;
std::vector<Entity> g_launches;
std::string g_last;
constexpr int FALSE=0,TRUE=1,VH_WORLD_OBJECTS=0;
float clampf(float x,float l,float h){return std::clamp(x,l,h);}
float len2d(Vector3 v){return std::hypot(v.x,v.y);}
namespace game{
Vector3 vec(float x,float y,float z){return {x,y,z};}
Entity me(){return {1};}bool exists(Entity){return true;}
Vector3 coords(Entity e){
 switch(e.id){case 3:return {100,103,0};case 4:return {96,100,0};case 5:return {155,100,0};
 case 6:return {100,100,10};case 7:return {102,100,0};default:return {101,101,0};}
}
bool rayHit(Vector3,Vector3 p,...){return p.x==102;}
std::vector<Entity> everyone(bool p,double){return p?std::vector<Entity>{{1},{2},{3},{5},{6},{7},{8},{9}}:std::vector<Entity>{{4},{10}};}
std::vector<Entity> nearbyPeds(...){assert(false);return {};}std::vector<Entity> nearbyVehicles(...){assert(false);return {};}
}
namespace ENTITY{
bool IS_ENTITY_ATTACHED(Entity e){return e.id==10;}
bool _IS_ENTITY_FROZEN(...){return false;}
bool IS_ENTITY_AN_OBJECT(...){return false;}bool IS_ENTITY_STATIC(...){return false;}
bool IS_ENTITY_A_MISSION_ENTITY(...){return false;}int IS_ENTITY_A_PED(...){return true;}}
namespace PED{
int IS_PED_HUMAN(...){return true;}int IS_PED_A_PLAYER(Entity e){return e.id==8;}
int IS_PED_IN_ANY_VEHICLE(Entity e,...){return e.id==9;}}
namespace rfly{int hammerPedRadius(){return 0;}}
namespace fun{bool fairTarget(Entity){return true;}}
namespace CAM{void SHAKE_GAMEPLAY_CAM(...){}}
namespace FIRE{void ADD_EXPLOSION(...){assert(false);}}
namespace util{int joaat(...){return 0;}std::string fmt(...){return {};}void log(...){}}
bool getHookFeature(...){assert(false);return false;}
int worldGetAll(...){assert(false);return 0;}
void hammerLegs(...){assert(false);}
void launch(Entity e,Vector3 v,Vector3,bool wave){
 assert(v.z>0);
 if(e.id==3)assert(!wave && v.y>0 && !v.x);
 else assert(e.id==4 && v.x<0 && !v.y);
 g_launches.push_back(e);
}
Vector3 v3(float x, float y, float z) { return game::vec(x, y, z); }
Vector3 add(Vector3 a, Vector3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
Vector3 sub(Vector3 a, Vector3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
Vector3 mul(Vector3 a, float k) { return v3(a.x * k, a.y * k, a.z * k); }
void shockwave(Vector3 ground, float speed, Ped pinned, bool thrown) {
    if(thrown && !pinned.valid())return;
    const bool spike=pinned.valid();
    if (spike && !thrown && g_o.landForce<=0) return;
    const float k = thrown ? clampf(speed/53.f,.85f,1.65f) : clampf(speed / 40.f, 0.5f, 2.f) * float(g_o.landForce) / 100.f;
    const float radius = 8.f + 10.f * k, force = 16.f * k;
    int n = 0;
    const float pedestrianRadius=spike && !thrown ? float(rfly::hammerPedRadius()) : radius;
    auto hit = [&](const Entity& e,bool prop=false,bool bystander=false) {
        const float reach=bystander ? pedestrianRadius : radius;
        if (reach<=0.f) return;
        if (spike && (e==pinned || e==game::me() || g_launches.size()>=64)) return;
        if (!game::exists(e)) return;
        const Vector3 pos=game::coords(e), d=sub(pos,ground);
        const float dist=len2d(d);
        if (dist>reach || std::fabs(d.z)>6.f || !fun::fairTarget(e)) return;
        if (spike) {
            if (ENTITY::IS_ENTITY_ATTACHED(e) || ENTITY::_IS_ENTITY_FROZEN(e)) return;
            if (prop && (!ENTITY::IS_ENTITY_AN_OBJECT(e) || ENTITY::IS_ENTITY_STATIC(e) || ENTITY::IS_ENTITY_A_MISSION_ENTITY(e))) return;
            if (bystander && (!(ENTITY::IS_ENTITY_A_PED(e)&0xff) || !(PED::IS_PED_HUMAN(e)&0xff) ||
                (PED::IS_PED_A_PLAYER(e)&0xff) || (PED::IS_PED_IN_ANY_VEHICLE(e,FALSE,FALSE,FALSE)&0xff))) return;
            // Ignore bodies behind solid world geometry, including the floor above/below.
            if ((bystander || dist>1.f) && game::rayHit(add(ground,v3(0,0,.65f)),add(pos,v3(0,0,.15f)),1,pinned,nullptr,nullptr,nullptr)) return;
        }
        const float f = force * clampf(1.15f - dist / reach, 0.3f, 1.f);
        const Vector3 out = dist > 0.01f ? v3(d.x / dist, d.y / dist, 0.f) : v3(0, 1, 0);
        // G resolves both legs once at contact; do not roll the normal landing's random limb again.
        launch(e, add(mul(out, f), v3(0, 0, f * 0.5f)),{},!bystander);
        if (bystander && !thrown) hammerLegs(game::me(),e);
        ++n;
    };
    if (spike) {
        // Nearby lists are centred on the player, who can still be high above the impact.
        if (pedestrianRadius>0.f) for (const Entity& p:game::everyone(true,1.)) hit(p,false,true);
        for (const Entity& v:game::everyone(false,1.)) hit(v);
        if (!thrown && getHookFeature("worldGetAll") && g_launches.size()<64) {
            static std::vector<Entity> props(2048);
            const int total=std::min(int(props.size()),worldGetAll(VH_WORLD_OBJECTS,props.data(),int(props.size())));
            for (int i=0;i<total && g_launches.size()<64;++i) hit(props[i],true);
        }
    } else {
        for (const Ped& p : game::nearbyPeds(radius + 2.f, 40)) hit(p);
        for (const Vehicle& v : game::nearbyVehicles(radius + 4.f, 24)) hit(v);
        FIRE::ADD_EXPLOSION(v3(ground.x, ground.y, ground.z - 1.5f), 3, 0.f, TRUE, TRUE, 0.f);
    }
    CAM::SHAKE_GAMEPLAY_CAM(int(util::joaat("JOLT_SHAKE")), clampf(0.6f * k, 0.3f, 2.2f));
    g_last = util::fmt(thrown?"Throw impact: %d displaced":"Superhero landing: %d thrown", n);
    util::log("hero: %s (%.0f m/s)", g_last.c_str(), speed);
}

int main(){
 for(float speed:{12.f,51.f,72.f,104.f})for(int setting:{0,100}){
  g_launches.clear();g_o.landForce=setting;
  shockwave({100,100,0},speed,{2},true);
  assert(g_launches.size()==2 && g_launches[0].id==3 && g_launches[1].id==4);
 }
 puts("8 impact waves OK: outward and upward forces on pedestrians and cars, victim, player, cabin, height and wall exclusions, no explosion");
}
