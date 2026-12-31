#include <algorithm>
#include <cmath>
#include <vector>
#include <cstdio>
#include <string>
#include <list>
#include <fstream>
#include <map>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <immintrin.h>
#include "ttpf.cpp"
using u8=uint8_t;using u16=uint16_t;using u32=uint32_t;using u64=uint64_t;using i32=int;
#include "checkasset.h"
#include "AegisWardrobe.cpp"
static std::string choice="other",luc="before",packet;
static vise_status_t VISE_CALL mock(void*,vise_str_view_t name,vise_str_view_t msg,uint32_t){
 std::string s(msg.data,msg.len);
 if(std::string(name.data,name.len)=="hero_models:glow" || std::string(name.data,name.len)=="companion_parts:head"){packet=s;return VISE_OK;}
 if(std::string(name.data,name.len)=="companion_parts:choose"){
  if(s.substr(0,7)=="\"jason ")choice=s.substr(7,s.size()-8);
  else {assert(s.substr(0,7)=="\"lucia ");luc=s.substr(7,s.size()-8);}
 }
 std::string result="\""+choice+" "+luc+" 1|aegis;jason;Aegis V4|aegislite;jason;Aegis V4 (no cape)\"";
 characters(nullptr,{},{result.data(),result.size()});return VISE_OK;
}
auto& state=leads[0].state;
void smoke(){
 vise_host_api_v1 api{};api.emit_event=mock;host=&api;
 tick(nullptr,.016);assert(state==1);
 for(int op:{2,3,1}){AegisWardrobeV4(op);tick(nullptr,.016);assert(state==op);}
 assert(choice=="other");AegisWardrobeV4(2);AegisWardrobeV4(1);tick(nullptr,.016);assert(choice=="other");
 for(int i=0;i<60;i++){
  for(int op:{2,3,1}){
   assert(!AegisWardrobe59(0,op));tick(nullptr,.016);
   assert(luc=="before" && !AegisWardrobe59(0,4));
   AegisWardrobe59(1,op);tick(nullptr,.016);
   assert(choice==(op==1?"other":op==2?"aegis":"aegislite"));
   std::string message="\"head on jason "+choice+" 3\"";
   wearing(nullptr,{},{message.data(),message.size()});
   assert(AegisWardrobe59(1,4)==(op==1?0:op));
  }
 }
 assert(!AegisWardrobe59(-1,2));
 puts("Only Jason: 60 separate equip/variant/revert loops, Lucia blocked");
 for(int i=0;i<10;++i){
  assert(AegisSend57(3,i,i%4+1,0x0807060504030201ull,0x100f0e0d0c0b0a09ull));
  dispatch57();assert(packet.find("\"0102030405060708090a0b0c0d0e0f10 aegis")==0);
  assert(packet.find(" rival")==packet.npos);
  assert(AegisSend57(6,i,i%4+1,0x0807060504030201ull,0x100f0e0d0c0b0a09ull));
  dispatch57();assert(packet.find(" rival")!=packet.npos);
  assert(AegisSend57(3,i,0,0x0807060504030201ull,0x100f0e0d0c0b0a09ull));
  dispatch57();assert(packet.find(" off\"")!=packet.npos);
 }
 for(int op:{1,2,4,5})assert(!AegisSend57(op,0,1,1,1));
 puts("VISE: 10 NPC slots, 4 outfits, detach and rejected legacy lamp operations OK");

}
int main(int argc,char**argv){
 std::string base="native/plugins/companion-parts/characters/aegis/";
 if(argc>1){
  std::string f=base+"pictures/"+argv[1]+".ttpf",why;
  if(!ttpf::open(std::wstring(f.begin(),f.end()),&why)){puts(why.c_str());return 1;}
  for(int i=0;i<3;i++){
   ttpf::Picture pic;
   if(!ttpf::decode(0x4352697074001600ull+16*atoi(argv[2])+i,&pic,1,&why)){puts(why.c_str());return 2;}
   assert(pic.width==2048&&pic.height==2048);
   {std::ofstream o(std::string(i==1?"build/decoded":i==2?"build/mr":"build/bump")+std::string(argv[2])+".bgra",std::ios::binary);o.write((char*)pic.bgra.data(),pic.bgra.size()*4);}
  }
  printf("%s 3x2048 OK\n",argv[1]);return 0;
 }
 smoke();
 auto notice=[](const std::string& s){wearing(nullptr,{},{s.data(),s.size()});};
 state=2;notice("\"head waits jason aegis 0\"");assert(AegisWardrobeV4(4)==0);
 notice("\"head on jason aegis 3\"");assert(AegisWardrobeV4(4)==2);
 state=3;assert(!AegisWardrobeV4(4));notice("\"head on jason aegislite 3\"");assert(AegisWardrobeV4(4)==3);
 puts("equip confirmation OK");for(auto name:{"aegis","aegislite"}){
  std::ifstream file(base+name+".costume",std::ios::binary);
  std::vector<u8> d((std::istreambuf_iterator<char>(file)),{});Costume c{};
  assert(costumeFile(c,d));
  std::vector<u32> cape;for(u32 i=0;i<c.v.size();++i)if(c.v[i].kind==K_CAPE)cape.push_back(i);
  if(std::string(name)=="aegis"){Net n{};assert(netOf(c,cape,n));Hang h{};Limbs body{};for(int k=0;k<15;k++){body.a[k]=caps()[k].a;body.b[k]=caps()[k].b;}Air air{};air.ground=-1.f;for(int i=0;i<900;i++){air.wind={float(sin(i*.06)*3),i<450?5.f:20.f,0};hangStep(n,h,n.rest,body,air,1.f/60);assert(sound(h.x,Net::N));}puts("900 cloth frames OK");printf("cloak %d nodes, %zu links\n",Net::N,n.links.size());}
  else assert(cape.empty());
  printf("%s %zu vertices, %zu faces OK\n",name,c.v.size(),c.t.size()/3);
 }
}