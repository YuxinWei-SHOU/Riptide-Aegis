from pathlib import Path
import subprocess
s=Path('src/hero.cpp').read_text(encoding='utf8')
code=r'''#include <vector>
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
''' + s[s.index('Vector3 v3('):s.index('\n',s.index('Vector3 mul('))] + '\n' +s[s.index('void shockwave(Vector3'):s.index('int boneTag(')]+r'''
int main(){
 for(float speed:{12.f,51.f,72.f,104.f})for(int setting:{0,100}){
  g_launches.clear();g_o.landForce=setting;
  shockwave({100,100,0},speed,{2},true);
  assert(g_launches.size()==2 && g_launches[0].id==3 && g_launches[1].id==4);
 }
 puts("8 impact waves OK: outward and upward forces on pedestrians and cars, victim, player, cabin, height and wall exclusions, no explosion");
}
'''
Path('build/wave66.cpp').write_text(code,encoding='utf8')
Path('build/wave66.cmd').write_text(Path('build/motion61.cmd').read_text().replace('motion61','wave66'))
subprocess.run(['cmd.exe','/c',r'build\wave66.cmd'],check=True)
