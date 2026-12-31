// Aegis V4. VISE public event client. Do not call the host from a ViceHook thread.
#include <windows.h>
#include "vise.h"
#include <atomic>
#include <string>
#include <cstring>
namespace {
const vise_host_api_v1* host=nullptr;
struct Lead {
 const char* name;const char* cape;const char* light;
 std::atomic<int> state{0},command{0},equipped{0};
 std::string current,previous="off";
 int which(const std::string& id)const{return id==cape?2:id==light?3:1;}
 int request(int op){
  int active=state.load();
  if(op==4)return active==equipped.load()?active:0;
  if(op>0 && op<=3 && active)command=op;
  return active;
 }
};
Lead leads[]={{"jason","aegis","aegislite"}};
double askIn=0;
void VISE_CALL wearing(void*,vise_str_view_t,vise_str_view_t msg){
 if(!msg.data || msg.len<10)return;
 const std::string line(msg.data,msg.len);
 for(auto& l:leads){
  std::string key=std::string("\"head on ")+l.name+" ";
  if(line.rfind(key,0)==0){
    auto end=line.find(' ',key.size());
    int code=l.which(line.substr(key.size(),end-key.size()));
    l.equipped=code>=2?code:0;
  }else for(auto what:{"waits","gone","off"})if(line.rfind(std::string("\"head ")+what+" "+l.name,0)==0)l.equipped=0;
 }
}
void VISE_CALL characters(void*,vise_str_view_t,vise_str_view_t msg){
 if(!msg.data||msg.len<7||msg.data[0]!='"')return;
 std::string s(msg.data+1,msg.len-2);
 auto first=s.find(' '),last=s.find('|');
 if(first==s.npos||last==s.npos||last<first+4||s[last-1]!='1'||s[last-2]!=' '){for(auto& l:leads)l.state=0;return;}
 for(auto& l:leads){
  auto known=[&](const char* id){return s.find(std::string("|")+id+";"+l.name+";")!=s.npos;};
  if(!known(l.cape)||!known(l.light)){l.state=0;l.equipped=0;continue;}
  l.current=s.substr(0,first);
  int code=l.which(l.current);
  if(code==1)l.equipped=0;
  l.state=code;
 }
}
void emit(const char* name,const std::string& value){
 host->emit_event(host->ctx,{name,strlen(name)},{value.data(),value.size()},VISE_EVENT_EMIT_EXCLUDE_SELF);
}
// ABI 57. Riptide owns the entities. Events are dispatched on the VISE tick.
struct Request{int op,slot,value;uint64_t a,b;};
SRWLOCK lock57=SRWLOCK_INIT;
Request pending57[128]{};
unsigned count57=0;
struct Fx61{int team=0,level=0;float p[9]{};ULONGLONG time=0;};
Fx61 fx[12]{};
void dispatch61(){
 Fx61 local[12];
 AcquireSRWLockShared(&lock57);memcpy(local,fx,sizeof(local));ReleaseSRWLockShared(&lock57);
 ULONGLONG now=GetTickCount64();
 static ULONGLONG last=0;static bool shown=false;
 if(now-last<12)return;
 char data[2400];int n=0;
 for(int i=0;i<=11;i++){
    auto& a=local[i];
    if(now-a.time>250 || !a.level)continue;
    n+=sprintf_s(data+n,sizeof(data)-n,"%d %d %d",i,a.team,a.level);
    if(a.level>0)for(float f:a.p)n+=sprintf_s(data+n,sizeof(data)-n," %d",int(f*1000));
    data[n++]=';';
 }
 if(n || shown){emit("aegis:optics61",std::string("\"")+std::string(data,n)+"\"");shown=n>0;last=now;}
}
void dispatch57(){
 Request list[128];unsigned n;
 AcquireSRWLockExclusive(&lock57);n=count57;memcpy(list,pending57,n*sizeof(Request));count57=0;ReleaseSRWLockExclusive(&lock57);
 const char* suits[]={"off","aegisonyx","aegispolar","aegisruby","aegisclassic"};
 for(unsigned i=0;i<n;i++){
  const auto& q=list[i];char s[144]{};
  if(q.op==3 || q.op==6){
   const unsigned char* bytes=(const unsigned char*)&q.a;
   for(int k=0;k<16;k++)sprintf_s(s+1+2*k,sizeof(s)-1-2*k,"%02x",unsigned(bytes[k]));
   s[0]='"';sprintf_s(s+33,sizeof(s)-33," %s%s\"",suits[q.value],q.op==6?" rival":"");
   emit("companion_parts:head",s);
   continue;
  }
 }
}
void VISE_CALL tick(void*,double dt){
 if(!host)return;
 dispatch57();dispatch61();
 if((askIn-=dt)<=0){askIn=leads[0].state?5.:1.;emit("companion_parts:ask","\"\"");}
 for(auto& l:leads){
  int op=l.command.exchange(0);
  if(!op||!l.state)continue;
  bool ours=l.which(l.current)>1;
  if(op==1&&!ours)continue;
  if(op>=2&&!ours)l.previous=l.current=="-"?"off":l.current;
  std::string id=op==1?l.previous:op==2?l.cape:l.light;
  if(id!=l.current)emit("companion_parts:choose",std::string("\"")+l.name+" "+id+"\"");
  askIn=.3;
 }
}
}
extern "C" __declspec(dllexport) void AegisOptics61(int slot,int team,int level,const float* p){
 if(slot<0||slot==10||slot>11||team<0||team>1||level < -1||level>400)return;
 Fx61 a{};a.team=team;a.level=level;a.time=GetTickCount64();
 if(level>0){
    if(!p)return;
    for(int j=0;j<9;j++){if(!(p[j]>-100000 && p[j]<100000))return;a.p[j]=p[j];}
 }
 AcquireSRWLockExclusive(&lock57);fx[slot]=a;ReleaseSRWLockExclusive(&lock57);
}
extern "C" __declspec(dllexport) int AegisWardrobe59(int lead,int op){
 return lead==1?leads[0].request(op):0;
}
extern "C" __declspec(dllexport) int AegisWardrobeV4(int op){return AegisWardrobe59(1,op);}
extern "C" __declspec(dllexport) int AegisSend57(int op,int slot,int value,uint64_t a,uint64_t b){
 if(op==0)return 0;
 if((op!=3 && op!=6) || (op==6 && !value) || slot<0 || slot>9 || value<0 || value>4 || !(a||b))return 0;
 AcquireSRWLockExclusive(&lock57);
 bool ok=count57<128;
 if(ok)pending57[count57++]={op,slot,value,a,b};
 ReleaseSRWLockExclusive(&lock57);
 return ok;
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* api,vise_plugin_info_v1* info){
 if(!api||!info||api->abi_major!=1||api->abi_minor<6||api->size<offsetof(vise_host_api_v1,register_script)||!api->subscribe_event||!api->emit_event||!api->register_tick)return VISE_ERR_ABI_MISMATCH;
 *info={};info->size=sizeof(*info);info->abi_major=1;info->abi_minor=6;info->name={"Aegis Wardrobe",14};info->version={"6.6",3};info->author={"Riptide",7};
 host=api;vise_handle_t h{};
 auto result=api->subscribe_event(api->ctx,{"companion_parts:characters",26},characters,nullptr,&h);
 if(result==VISE_OK)result=api->subscribe_event(api->ctx,{"companion_parts:state",21},wearing,nullptr,&h);
 return result==VISE_OK?api->register_tick(api->ctx,tick,nullptr,&h):result;
}
