from pathlib import Path
import subprocess
s=Path('src/airmoves.inc').read_text(encoding='utf8')
assert 'a.neckDetail.begin(who);' in s
assert s.index('a.neckDetail.release();',s.index('void letManGo(')) < s.index('a.man = false;',s.index('void letManGo('))
assert s.count('g_air.neckDetail.release();')==2
code=r'''#include <cassert>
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
''' + s[s.index('struct NeckDetail661'):s.index('struct AirMove {')]+r'''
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
'''
Path('build/head661.cpp').write_text(code,encoding='utf8')
Path('build/head661.cmd').write_text(Path('build/motion61.cmd').read_text().replace('motion61','head661'))
subprocess.run(['cmd.exe','/c',r'build\head661.cmd'],check=True)
