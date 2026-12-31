// SPDX-License-Identifier: GPL-3.0-or-later
// Time in the bind pose, shared by every LOD, both cape variants and both directions.
#pragma once
namespace formation53 {
constexpr int steps=40;
#ifdef AEGIS_COMPACT
constexpr int bandSteps=1;
#else
constexpr int bandSteps=2;
#endif
inline float timeAt(float x,float y,float z,unsigned island){
 x=fabsf(x);
 auto unit=[](float v){return std::clamp(v,0.f,1.f);};
 float t=0;
 switch(island){
 case 2:t=.73f+.20f*unit((z-.569f)/.255f)+.025f*unit((.04f-y)*5);break;
 case 10:t=.665f+.095f*unit((z-.462f)/.188f);break;
 case 9:t=.76f+.227f*unit((.53f-z)/1.45f)+.01f*x;break;
 case 3:case 43:case 5:t=.365f+.43f*unit(-z)+.022f*x+.007f*y;break;
 case 4:case 44:t=.212f+.36f*unit((x-.18f)*1.28f+(.455f-z)*1.18f);break;
 case 6:t=.554f+.06f*unit((.14f-z)*8);break;
 case 7:t=.19f+.136f*unit((x-.139f)*3.44f+(.535f-z)*3.74f);break;
 default:
  if(island>=11 && island<=15)t=.588f+.081f*unit((.097f-z)*7.6f+(-y-.165f)*3.8f);
  else if(z>.471f&&x<.108f)t=.255f+.41f*unit((z-.471f)/.11f);
  else t=.89f*sqrtf(x*x+(y+.148f)*(y+.148f)*.68f+(z-.381f)*(z-.381f)*.647f);
 }
 float grain=.006f*sinf(93*x+151*z+57*y)+.004f*cosf(212*y-61*x+137*z);
 return t+grain;
}
inline int phase(float x,float y,float z,unsigned island){
 return std::clamp(int(timeAt(x,y,z,island)*steps+.5f),1,steps-1);
}
// Cross section of the two moving bands in the metal atlas. The U coordinate is a
// continuous rest-space field, so it cannot slide along the arm when the elbow bends.
inline void fireUV(const float* p,unsigned island,int q,float uv[2]){
 float x=p[0],y=p[1],z=p[2];
 float a=std::clamp(q+.5f-timeAt(x,y,z,island)*steps,0.f,2.f);
 float u=.50f+.475f*sinf(x*12.24f+y*15.37f+z*10.18f+.35f*cosf(y*29-z*13));
 uv[0]=.568f+.394f*u;
 uv[1]=.025f+.0735f*std::min(2.f,a*(2.f/bandSteps));
}
// Keep the framework's cluster bounds, palette, normal, UV and vertex buffers.
// Only the meshlet triangle list changes. No edits to submitted or original resources.
struct Slice {
 std::vector<u32> md;
 std::vector<u8> gate;
 int first=steps,last=0;
 template<class C,class M>bool init(const C& c,const M& m){
  if(m.md.size()<3)return false;
  int clusters=m.md[0]&65535;unsigned tris=m.md[1],refs=m.md[2],base=3+clusters*4;
  if(!clusters||!tris||base+tris+(refs+1)/2!=m.md.size())return false;
  auto ref=[&](unsigned i){return (m.md[base+tris+i/2]>>((i&1)*16))&65535;};
  gate.resize(tris);
  for(unsigned i=0;i<tris;i++){
   u32 t=m.md[base+i],j=t>>21;
   if(j>=unsigned(clusters))return false;
   u32 start=m.md[4+4*j]&65535,n=(m.md[3+4*j]&127)+1;
   float p[3]={};unsigned part=0;
   for(int k=0;k<3;k++){
    unsigned idx=(t>>(7*k))&127;
    if(idx>=n || start+idx>=refs)return false;
    auto a=ref(start+idx);
    if(a>=m.from.size() || m.from[a]>=c.v.size())return false;
    const auto& v=c.v[m.from[a]];part=v.isl;
    for(int r=0;r<3;r++)p[r]+=v.p[r]/3;
   }
   int g=phase(p[0],p[1],p[2],part);gate[i]=(u8)g;first=std::min(first,g);last=std::max(last,g);
  }
  md=m.md;return true;
 }
 template<class M>bool select(int phase,M& out,int after=0)const{
  unsigned nc=md[0]&65535,base=3+4*nc,refBase=base+md[1];
  std::vector<u32> tri;std::vector<u16> refs;
  auto& d=out.md;d.assign(3,0);
  for(unsigned i=0;i<nc;i++){
   const auto* h=md.data()+3+i*4;
   unsigned a=h[1]>>16,b=h[1]&65535,nv=(h[0]&127)+1,nt=((h[0]>>7)&127)+1;
   if(a+nt>gate.size()||b+nv>md[2])return false;
   unsigned start=(unsigned)tri.size(),k=(unsigned)(d.size()-3)/4;
   for(unsigned j=a;j<a+nt;j++)if(gate[j]>after && gate[j]<=phase)tri.push_back((md[base+j]&0x1fffffu)|(k<<21));
   if(tri.size()==start)continue;
   d.insert(d.end(),{(h[0]&~(127u<<7))|((u32(tri.size())-start-1)<<7),(start<<16)|u32(refs.size()),h[2],h[3]});
   for(unsigned j=b;j<b+nv;j++)refs.push_back(u16(md[refBase+j/2]>>((j&1)*16)));
  }
  if(!tri.size())return false;
  u32 count=u32(d.size()-3)/4;
  d[0]=0x80000000u|count;d[1]=u32(tri.size());d[2]=u32(refs.size());
  out.header=count|(u64(tri.size())<<16)|(u64(refs.size())<<40);
  d.insert(d.end(),tri.begin(),tri.end());
  if(refs.size()&1)refs.push_back(0);
  for(size_t j=0;j<refs.size();j+=2)d.push_back(refs[j]|(u32(refs[j+1])<<16));
  return true;
 }
};
}
