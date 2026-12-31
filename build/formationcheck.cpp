#include "../native/source/framework/CompanionParts.cpp"
#include <fstream>
#include <cassert>
using namespace formation53;
static int counts[steps+1],bins[steps+1],pieces=0;
static size_t cost=0;
static std::vector<std::unique_ptr<u8[]>> pool;
static u64 mock(u32 n,u32 stride,u32 mem,const void* init,u32 flags,u8 a,u8 fmt,u8 b,const char* name){
 auto data=std::make_unique<u8[]>(64+4*n);
 u8* p=data.get();const void* src;memcpy(&src,init,8);memcpy(p+64,src,4*n);
 *(u32*)(p+8)=n;*(u16*)(p+12)=4;
 for(int k:{24,40,56})*(u64*)(p+k)=(u64)(p+64);
 pool.push_back(std::move(data));
 return (u64)p;
}
static u64 sample(u64 like,const void* p,size_t n,int type){return cosBuffer(like,p,n,false,type);}
static u64 donor;
static size_t savedEmpty;
static void checkBuffers(){
 F.create=mock;
 static u64 base[12]{};donor=(u64)base;
 int a[16]={1};u64 b=sample(donor,a,sizeof a,1);
 assert(b && sample(donor,a,sizeof a,1)==b);
 assert(sample(donor,a,sizeof a,2)!=b);
 assert(cosBuffer(donor,a,sizeof a,true,1)!=b);
 a[1]=5;assert(sample(donor,a,sizeof a,1)!=b);a[1]=0;
 *(u32*)(b+64)=100;assert(sample(donor,a,sizeof a,1)!=b);
 fixedBuffers.clear();pool.clear();g_cosBytes=g_reuseBytes=g_newBuf=g_sharedBuf=0;
 puts("Static buffers matched, separate types / bytes / live cloth / changed backing verified");
}
void checkPiece(Costume& c,const CPiece& p){
 if(p.tri.empty())return;
 u32 h[32]={0x4042,38,33,40,40,0,38,38,37,37,0,0,38,38,40,40,0,0,39,0,0,0,0};float sc=2;memcpy(&h[31],&sc,4);
 CMesh m;assert(cosMesh(c,p,h,m));
 Slice slice;assert(slice.init(c,m));++pieces;
 Bank53 b;b.slice=slice;recipe(b,m,p,c);
 for(int stage=1;stage<steps;stage++){
  CMesh e;int n=int(b.born[stage].size()+(bandSteps==2?b.born[stage-1].size():0))/3;
  if(!n)continue;
  assert(bandMesh(b,stage,h,e));assert(e.md[1]==n);
  Slice hot;assert(hot.init(c,e) && hot.first>stage-bandSteps && hot.last<=stage);
  CMesh body;int na=slice.select(stage-bandSteps,body)?body.md[1]:0;
  assert(na+n==std::count_if(slice.gate.begin(),slice.gate.end(),[&](int k){return k<=stage;}));
  for(unsigned i=0;i<e.n;i++){
   u16 uv[2];memcpy(uv,&e.vb[e.off[3]+4*i],4);
   float u=uv[0]*sc/32767,v=uv[1]*sc/32767;
   assert(u>.55 && u<.97 && v>.023 && v<.18);
   const auto& vert=c.v[e.from[i]];
   assert(!memcmp(&e.vb[e.off[6]+4*i],vert.w,4));
  }
  cost+=e.vb.size()+4*e.md.size();
  assert(sample(donor,e.vb.data(),e.vb.size(),1));
  assert(sample(donor,e.md.data(),e.md.size()*4,2));
 }
 for(int q=0;q<=steps;q++){
  CMesh out;int target=int(std::count_if(slice.gate.begin(),slice.gate.end(),[&](int x){return x<=q;}));
  assert(slice.select(q,out)==(target>0));
  if(!target)continue;
  if(q>=slice.first && q<slice.last){
   cost+=out.md.size()*4;
   if(!b.born[q].empty()){
    int split=prefixEnd(b,q);
    CMesh tail;assert(slice.select(q,tail,split));tail.from=m.from;
    Slice delta;assert(delta.init(c,tail) && delta.first>split && delta.last<=q);
    unsigned total=tail.md[1];
    if(split){
     CMesh base;assert(slice.select(split,base));total+=base.md[1];base.from=m.from;
     Slice start;assert(start.init(c,base) && start.last==split);
    }
    assert(total==target);
    assert(sample(donor,tail.md.data(),tail.md.size()*4,2));
   }
   else{CMesh last;assert(slice.select(q-1,last) && out.md==last.md);savedEmpty+=out.md.size()*4;}
  }
  assert(out.md[1]==target);
  if(q==steps)assert(out.md==m.md && out.header==m.header);
  out.from=m.from;Slice confirm;assert(confirm.init(c,out));assert(confirm.last<=q);
  assert((out.header&65535)<=MOST_LUMPS && (out.header>>40)<=MOST_REFS);
  counts[q]+=target;
 }
}
static u64 pick59(u64 entry,u8 dist,u64* d,u64* m,u8* level,u8* close){
 *d=0x101+dist;*m=0x201;*level=dist;*close=1;return 1;
}
static void views59(){
 auto saved=g_pick;g_pick=pick59;
 Live ok{};ok.free=1;
 for(int view=0;view<2;view++)for(int lod=0;lod<3;lod++){
  Row row{};row.first=500+view;row.entry=100+view;row.was=0x101+lod;row.pick=row.ours=0x550+view*8+lod;
  row.live=&ok;row.plain=true;row.material=0x660+view;row.hide=true;
  g_rows.push_back(row);
 }
 publish();
 for(int i=0;i<600;i++){
   int view=i%2,lod=(i/2)%3;u64 d,m;u8 level,close;
   onPick((i%4<2?100:500)+view,lod,&d,&m,&level,&close);
   assert(d==0x550+view*8+lod && m==0x660+view && level==0 && t_whole);
   onPick(106,lod,&d,&m,&level,&close);assert(d==0x101+lod && !t_whole);
 }
 Row residual{};residual.entry=113;residual.first=513;residual.hide=true;residual.was=0x101;residual.live=&ok;residual.nano.cover=38;
 g_rows.push_back(residual);publish();
 auto phase=formation53::frame.load();
 for(int stage:{0,20,37,38,48})for(int e:{113,513}){
  formation53::frame=stage;u64 d,m;u8 level,close;onPick(e,0,&d,&m,&level,&close);
  if(stage<38)assert(d==0x101 && !t_whole);
  else assert(!d && !close && !t_whole && !t_asked.on && !t_draws.on);
 }
 formation53::frame=phase;
 // A changed shader must never blank the original draw in either list.
 std::array<u64,450> inactive{};ok.program[0]=(u64)inactive.data();
 for(int i=0;i<2;i++){u64 d,m;u8 level,close;
  onPick(100+i,2,&d,&m,&level,&close);assert(d==0x103 && m==0x201 && level==2 && close==1 && !t_whole);
 }
 g_rows.clear();publish();g_pick=saved;
 puts("600 primary/secondary draw selections, 3 LODs, unrelated actors and material invalidation OK");
}
static u64 seen661(u64 first,u32,u32){return first;}
static void faces661(){
 auto oldPick=g_pick;auto oldSeen=g_seenList;g_pick=pick59;g_seenList=seen661;
 u64 ped[16]{},dh[64]{},lst[32]{},rec[40]{},base[32]{},secondary[32]{};
 ped[DRAW/8]=(u64)dh;dh[0x150/8]=(u64)lst;lst[RD_REC/8]=(u64)rec;
 lst[RD_ENTRY/8]=(u64)base;lst[RD_FIRST/8]=(u64)secondary;
 *(u32*)((u64)lst+RD_COUNT)=1;rec[2]=0x1FFA54DC;
 Row q{};q.wearer=(u64)ped;q.person=(u64)dh;q.list=(u64)lst;q.entry=(u64)base;q.first=(u64)secondary;q.piece=(u32)rec[2];
 Live ok{};ok.free=1;q.live=&ok;q.hide=true;
 for(int i=0;i<3;++i){q.was=0x101+i;q.pick=q.ours=i==2?0:0x551+i;q.plain=i!=2;g_rows.push_back(q);}
 publish();
 auto selectDraw=[&](u64 e,int lod,bool own){
    u64 d,m;u8 level,close;onPick(e,lod,&d,&m,&level,&close);
    assert(d==(own?(lod==2?0:0x551+lod):0x101+lod));
    assert(onSeen(777,0,lod)==(own && lod!=2?0:777));
    assert(!t_draws.on && !t_asked.on && !t_whole);
    assert(onSeen(999,0,lod)==999);
 };
 for(int pass=0;pass<600;pass++){
    int lod=pass%3;u64 e=pass%2?q.entry:q.first;
    selectDraw(e,lod,true);
    {FaceScope661 face;selectDraw(e,lod,false);}
    selectDraw(e+ENTRY,lod,false);
    ++rec[2];selectDraw(e,lod,false);--rec[2];
    ++ped[DRAW/8];selectDraw(e,lod,false);--ped[DRAW/8];
    dh[0x150/8]=0;selectDraw(e,lod,false);dh[0x150/8]=(u64)lst;
    ++lst[RD_FIRST/8];selectDraw(q.first,lod,false);--lst[RD_FIRST/8];
 }
 Wearer w{};w.lead=true;w.look="aegis";w.own=0x1FFA54DC;
 g_testCopy=0x7777;assert(findCopies(w,(u64)ped,.2).empty());g_testCopy=0;
 g_rows.clear();publish();g_pick=oldPick;g_seenList=oldSeen;
 puts("4200 head draws: helmet, shared faces, secondary lists, slot reuse, hidden rows, original face jobs and one-shot visibility OK");
}
static void continuity65(){
 using namespace suit65;
 u64 dh[64]{},list[32]{},entry[32]{},host[40]{},lod[8]{},models[4]{},model[16]{},palette[4]{};
 dh[0x150/8]=(u64)list;*(u32*)((u64)list+RD_COUNT)=1;list[RD_ENTRY/8]=(u64)entry;
 entry[SLOT[0]/8]=(u64)host;host[0]=123;host[0x50/8]=(u64)lod;lod[0]=(u64)models;models[0]=(u64)model;model[0x28/8]=(u64)palette;
 Live ok{};ok.free=1;
 Wearer w{};w.who="guard";w.look="aegisruby";
 Row q{};q.entry=(u64)entry;q.was=(u64)host;q.person=(u64)dh;q.ours=q.pick=777;q.material=99;q.live=&ok;q.plain=true;
 auto cache=[&](){g_rows={q};keep(w,(u64)dh,0,1000);g_rows.clear();};
 auto test=[&](bool expect,u64 now=1200){keep(w,(u64)dh,0,now);assert(g_rows.size()==size_t(expect));if(expect)assert(g_rows[0].pick==777);g_rows.clear();};
 cache();test(true);test(true,2200);test(false,2251);
 cache();host[0]++;test(false);host[0]--;
 cache();entry[SLOT[0]/8]=0;test(false);entry[SLOT[0]/8]=(u64)host;
 cache();++model[0x28/8];test(false);--model[0x28/8];
 cache();w.look="aegispolar";test(false);
 cache();w.who="replacement";test(false);
 history.clear();
 for(int i=5;i<=200;i+=5){
    AegisCapeRange65(i);assert(!reduced63((i-.1f)*(i-.1f),false) && reduced63(i*i,false));
    assert(reduced63((i-4)*(i-4),true)&&!reduced63((i-4.1f)*(i-4.1f),true));
 }
 AegisCapeRange65(0);assert(capeRange65==5);AegisCapeRange65(500);assert(capeRange65==200);AegisCapeRange65(20);
 puts("40 cape settings, stream gap, expiry, source, slot, palette, owner and outfit changes OK");
}
static void cloth66(const Costume& c,const CPiece& p){
 auto l=std::make_shared<Loose>();l->c=&c;l->what=CAPE;l->bones=3;l->solo=1;
 assert(netOf(c,p.from,l->net));l->m.n=u32(p.from.size());
 memcpy(l->m.lo,FREE_LO,12);memcpy(l->m.sc,FREE_SC,12);
 Stand s;s.pick.assign(c.b.size(),1);
 for(auto j:p.from){l->skin.push_back(skinOf(c.v[j],s));l->hand.push_back(0);}
 l->spots.resize(Net::N);for(auto& pt:l->spots)pt.push_back({1,1.f});
 Folk f;for(int k=0;k<CAPS;k++){f.limbs.a[k]=caps()[k].a;f.limbs.b[k]=caps()[k].b;}
 Motion motion;Where where;Places places{1,3,{0xffff,0,0xffff}};where.now=&places;
 Run r;r.where=&where;r.folk=&f;r.ones.push_back({l,&motion,{}});
 std::vector<u8> buffers[RING];
 for(int i=0;i<RING;i++){buffers[i].resize(128+8*l->m.n);r.ones[0].cpu[i]=(u64)buffers[i].data();}
 M34 primary{{{1,0,0,0},{0,1,0,0},{0,0,1,0}}},shadow=primary;
 for(int i=0;i<60;i++){
  g_testNow=1000+16*i;++g_frameNo;f.air.wind={float(i<30?4:-4),12.f,0};
  int a=clothFrame(r,{(u64)&primary,1});assert(a>=0 && motion.hang.begun);
  double at=motion.at;g_testNow+=5;
  int b=clothFrame(r,{(u64)&shadow,1});assert(b>=0 && motion.at==at && buffers[a]==buffers[b]);
  assert(clothFrame(r,{(u64)&primary,1})==a);
 }
 assert(len(motion.hang.x[Net::N-1]-l->net.rest[Net::N-1])>.02f);
 ++g_frameNo;places.of[1]=0xffff;assert(clothFrame(r,{(u64)&primary,1})==-1);
 g_testNow=0;puts("60 paired body/shadow cloth frames, wind, missing bones and invalid anchor OK");
}
int main(){
 views59();faces661();continuity65();
 assert(!reduced63(19*19,false) && reduced63(21*21,false));
 assert(reduced63(18*18,true) && !reduced63(15*15,true));
 puts("20m / 16m distance switch OK");
 for(auto id:{"aegisonyx","aegispolar","aegisruby","aegisclassic"}){
   Costume c{};c.metal=0x7574B09B;c.look=id;
   assert(squadMetal58(c,false) && !squadMetal58(c,true));
   for(int n=0;n<=3;++n){
     assert(enough58(squadMetal58(c,false),n)==(n>=1));
     assert(enough58(squadMetal58(c,true),n)==(n>=3));
   }
   c.metal=0;assert(!squadMetal58(c,false));
 }
 {
   u64 host[32]{};host[0]=3;host[10]=7;
   Frames f{};assert(source58((u64)host,f.source));f.pair[1]=111;
   Row a{};a.was=(u64)host;a.nano={&f,12};assert(nanoRow(a,1)&&a.ours==111);
   for(int i:{0,2,10,11,12,13,22}){
      ++host[i];g_hurry=false;assert(!nanoRow(a,1)&&g_hurry);--host[i];
   }
   assert(nanoRow(a,1));
 }
 puts("4 squad metals: 1/2/3 templates OK, 0 rejected. Stale paired draws rejected for 7 changed fields.");

 checkBuffers();
 {std::vector<Row> sub(2);
  sub[0].pick=5;sub[0].material=14;sub[0].nano.helmet=true;
  assert(!renderable59(sub,0));sub[1].hide=true;assert(!renderable59(sub,1));
  sub[1].material=11;sub[1].pick=51;assert(renderable59(sub,1));assert(!renderable59(sub,2));
 }
 for(int k=0;k<3;k++)for(bool stable:{false,true})for(bool nearRig:{false,true})for(bool distant:{false,true}){
  assert(capeMotion66(true,false,true,stable,nearRig,distant,k));
  assert(capeMotion66(false,false,true,stable,nearRig,distant,k)==(stable && nearRig && !distant));
  assert(capeMotion66(false,true,false,stable,nearRig,distant,k)==stable);
 }
 assert(pass59(0,0x101,2)==0 && pass59(0x313,0x101,2)==0x313);
 assert(pass59(0x312,0x101)==0x312 && pass59(0,0x101)==0x101);
 for(std::string id:{"aegis","aegislite"}){
  std::ifstream file("native/plugins/companion-parts/characters/aegis/"+id+".costume",std::ios::binary);
  std::vector<u8> data((std::istreambuf_iterator<char>(file)),{});Costume c;c.look=id;
  assert(costumeFile(c,data));
  Costume variant;variant.look="aegisruby";assert(costumeFile(variant,data));
  unsigned shoulderCount=0,shoeCount=0;
  for(size_t i=0;i<c.v.size();++i){
    auto x=c.v[i],raw=variant.v[i];
    assert(!memcmp(&raw,data.data()+16+24*c.b.size()+80*i,80));
    if(x.sheet==1 && x.isl==7){
        assert(x.uv[0]>.45 && x.uv[0]<.55 && x.uv[1]>.68 && x.uv[1]<.72);++shoulderCount;
    }else if(x.sheet==1 && x.isl==5){
        assert(x.uv[0]>.17 && x.uv[0]<.43 && x.uv[1]>.05 && x.uv[1]<.13);++shoeCount;
    }else assert(!memcmp(&raw,&x,80));
    memcpy(x.uv,raw.uv,sizeof(x.uv));assert(!memcmp(&raw,&x,80));
  }
  assert(shoulderCount==10556 && shoeCount==552);
  printf("%s: %u shoulder and %u shoe vertices use crest gold and shin leather. Squad UVs and geometry unchanged.\n",id.c_str(),shoulderCount,shoeCount);
  for(int off:{0,208}){
   auto reduced=standIn(c,{off+141,off+119,off+134,off+118});
   assert(reduced.pick.at(off+135)==2 && reduced.pick.at(off+136)==2);
   assert(reduced.pick.at(off+128)==1 && reduced.pick.at(off+150)==1);
   assert(reduced.pick.at(off+119)==1);
   auto partial=standIn(c,{off+134,off+118,off+150});
   assert(partial.pick.at(off+119)==1 && partial.pick.at(off+126)==1);
  }
  auto common=compatible60(c,{119,126,127,128},{{119,126},{119}});
  assert(common.cost.at(128)>0 && common.cost.at(119)==0);
  std::vector<int> nearBones,farBones;
  for(int i=0;i<int(c.b.size());i++)if(c.b[i].anc==i){
   nearBones.push_back(i);
   if(!(i>=120 && i<=150) && !(i>=328 && i<=358))farBones.push_back(i);
  }
  auto a=standIn(c,nearBones),b=standIn(c,farBones),rank=compatible60(c,nearBones,{farBones});
  std::vector<std::array<CPiece,8>> nearFull,red;
  float hi,lo;
  cosShare(c,{a,b},{rank,b},{K_BODY,K_CAPE},nearFull,hi);
  cosShare(c,{b,b},{rank,b},{K_BODY,K_CAPE},red,lo);
  size_t actual=0,expected=0;
  for(size_t i=0;i<c.t.size();i+=3)if(c.v[c.t[i]].kind<=K_CAPE)expected+=3;
  for(int h=0;h<2;h++)for(int sheet=0;sheet<8;sheet++){
   auto& r=red[h][sheet];
   assert(r.from==nearFull[h][sheet].from && r.tri==nearFull[h][sheet].tri);
   for(auto& pal:r.pal)for(auto k:pal)assert(k<farBones.size());
   actual+=r.tri.size();
  }
  printf("%s reduced-palette test: %zu/%zu indices, fallback %.2f/%.2f\n",id.c_str(),actual,expected,hi,lo);
  assert(actual==expected && lo<60);
  if(id=="aegis")for(auto suit:{"aegisonyx","aegispolar","aegisruby","aegisclassic"}){
   c.look=suit;
   auto hand=standIn(c,{119,118,325,326,327});
   assert(hand.pick[128]==0 && hand.pick[336]==4);
   std::vector<std::array<CPiece,8>> test;
   auto trunk=standIn(c,{1,110,113,114,221});
   cosShare(c,{b,trunk},{b,trunk},{K_BODY,K_CAPE,K_MASK,K_NECK},test,lo);
   assert(anchorCape63(c,{farBones,{1,110,113,114,221}},test));
   size_t total=0,cap=0;
   for(int i=0;i<2;i++)for(auto& part:test[i]){
    total+=part.tri.size();
    for(auto ix:part.tri)assert(ix<part.from.size());
    for(size_t j=0;j<part.from.size();j++){
     bool cloak=c.v[part.from[j]].kind==K_CAPE;
     if(cloak)cap++;
     for(auto x:part.pal[j]){
      assert(x<(i?5:farBones.size()));
      if(cloak)assert(i?x==3:farBones[x]==114);
     }
    }
   }
   assert(total==c.t.size() && cap==2442);
   if(c.look=="aegisonyx")cloth66(c,test[0][3].from.empty()?test[1][3]:test[0][3]);
   printf("%s combined LOD, %zu triangles, rigid cape and both wrists OK\n",suit,total/3);
  }
  c.look=id;
  auto stand=standIn(c,{221,307,318,435});
  std::vector<std::array<CPiece,8>> ps;float worst=0;
  cosShare(c,{stand},{stand},{K_MASK,K_NECK},ps,worst);
  const auto& l=ps.at(0).at(4);
  assert(l.from.size()==322 && l.tri.size()==528*3);
  for(auto idx:l.from){const auto& vert=c.v.at(idx);assert(vert.b[0]==221 && vert.w[0]==255);}
  for(auto& bone:c.b)assert(c.of.count(bone.id));
  u32 h[32]={0x4042,38,33,40,40,0,38,38,37,37,0,0,38,38,40,40,0,0,39,0,0,0,0};float scale=2;memcpy(&h[31],&scale,4);
  CMesh full;assert(cosMesh(c,l,h,full));
  Bank53 bank;assert(bank.slice.init(c,full));recipe(bank,full,l,c);
  for(int i=0;i<=16;i++){
   AegisLens54(i*25);nanoFrame();assert(formation53::lensFrame.load()==i);
   CMesh m;assert(glassMesh(bank,h,i,m));assert(m.md==full.md && m.vb.size()==full.vb.size());
   assert(!memcmp(&m.vb[128],&full.vb[128],m.n*8));
   for(unsigned j=0;j<m.n;j++){
    auto& v=c.v[m.from[j]];assert(v.b[0]==221 && v.w[0]==255);
    u16 uv[2];memcpy(uv,&m.vb[m.off[3]+4*j],4);
    int x=int(uv[0]*scale*6/32767),y=int((uv[1]*scale/32767-.6f)*15);
    assert(x+y*6==i);
   }
  }
  puts("Skull 221: 528 lens triangles, 17 native brightness variants, identical geometry OK");
  fixedBuffers.clear();pool.clear();g_cosBytes=g_reuseBytes=g_newBuf=g_sharedBuf=savedEmpty=0;
  std::fill_n(counts,steps+1,0);pieces=0;cost=0;
  std::map<int,CPiece> piecesByRegion;
  std::map<int,std::map<int,int>> at;
  for(unsigned i=0;i<c.t.size();i+=3){
   const auto& v=c.v[c.t[i]];int key=v.z==54?999:v.isl*10+v.sheet;
   auto& p=piecesByRegion[key];auto& local=at[key];
   if(p.tri.size()>=8000*3){checkPiece(c,p);p={};local.clear();}
   for(int j=0;j<3;j++){
    int ix=c.t[i+j];auto r=local.emplace(ix,int(p.from.size()));
    if(r.second){p.from.push_back(ix);p.pal.push_back({});}
    p.tri.push_back(r.first->second);
   }
  }
  for(auto& kv:piecesByRegion)checkPiece(c,kv.second);
  assert(counts[0]==0 && counts[steps]==c.t.size()/3);
  assert(g_cosBytes<cost);printf("Payload %.3f -> %.3f MiB, %zu shared, %zu unique\n",cost/1048576.,g_cosBytes/1048576.,g_sharedBuf,g_newBuf);
  printf("%s stages: ",id.c_str());for(int i=1;i<=steps;i++){assert(counts[i]>=counts[i-1]);printf("%d ",counts[i]);}
  printf("\n%d groups, %.2f MiB unoptimized, complete mesh identical\n",pieces,cost/1048576.);
 }
 Frames f{};for(int i=1;i<steps;i++){f.solo[i]=200+i;f.pair[i]=100+i;}
 for(int i=0;i<=steps;i++){
  AegisFormation53(i*25);nanoFrame();assert(formation53::frame==i);
  Row row{};row.nano={&f,22};row.ours=row.pick=777;row.plain=true;
  assert(nanoRow(row,i)==(i!=0));
  if(i)assert(row.ours==(i==steps?777:(i<22?100:200)+i));
  Row hide{};hide.nano.cover=17;hide.hide=true;assert(nanoRow(hide,i)==(i>=17));
  Row other{};other.ours=1;assert(nanoRow(other,i)&&other.ours==1);
 }
 AegisFormation53(-3);nanoFrame();assert(formation53::frame==0);
 AegisFormation53(-1);nanoFrame();assert(formation53::frame==steps);
 puts("Fire / ember UV, coverage, bone weights, transition command, meshlet indices and original wardrobe gates OK");
}