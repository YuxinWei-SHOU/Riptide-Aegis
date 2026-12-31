#include <cassert>
#include <cstdio>
using Ped=int;
int lod[10]={0,100,55,45,1000,-1,300,0,88},writes=0;
bool missing=false;
namespace game{bool exists(int x){return x>0 && !(missing && x==2);}int me(){return 1;}}
namespace supers{bool special(int x){return x==3;}}
namespace ENTITY{
 int GET_ENTITY_LOD_DIST(int x){assert(game::exists(x));return lod[x];}
 void SET_ENTITY_LOD_DIST(int x,int n){assert(game::exists(x));lod[x]=n;writes++;}
}
struct NeckDetail661 {
    Ped target{};int saved=-1;
    static constexpr int distance=300;
    void release(){
        if(saved>=0 && game::exists(target) && ENTITY::GET_ENTITY_LOD_DIST(target)==distance)
            ENTITY::SET_ENTITY_LOD_DIST(target,saved);
        saved=-1;target={};
    }
    void begin(const Ped& who){
        release();
        if(!game::exists(who) || who==game::me() || supers::special(who))return;
        const int before=ENTITY::GET_ENTITY_LOD_DIST(who);
        if(before<0 || before>=distance)return;
        target=who;saved=before;ENTITY::SET_ENTITY_LOD_DIST(who,distance);
    }
};

int main(){
 NeckDetail661 a;
 for(int i=0;i<100;i++){
  a.begin(2);assert(lod[2]==300);a.release();a.release();assert(lod[2]==55);
 }
 assert(writes==200);
 for(int k=0;k<=6;k++)if(k!=2){a.begin(k);a.release();}
 assert(writes==200);
 a.begin(7);a.begin(2);assert(!lod[7] && lod[2]==300);
 lod[2]=255;a.release();assert(lod[2]==255);
 a.begin(2);missing=true;a.release();missing=false;lod[2]=66;
 a.begin(8);a.release();assert(lod[2]==66 && lod[8]==88);
 puts("100 grab/release cycles, retarget, removal, external change, player, special NPC and LOD limits OK");
}
