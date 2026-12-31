#pragma once
// World-anchored effect contours for frames without an upscaler output.
// Input is in world metres, output is a small set of translucent strip segments.
namespace suitfx {
using aegis::V;using aegis::dot;using aegis::cross;using aegis::length;using aegis::unit;
inline float sat(float t){return std::clamp(t,0.f,1.f);}
struct XY {float x=0,y=0;};
struct View {
 V eye,r,u,f;
 float th=0,aspect=0;
 bool project(V p,XY& q)const{
  auto a=p-eye;float z=dot(f,a);
  if(!(z>.105f && th>.008f && aspect>.1f))return false;
  q={.5f+.5f*dot(a,r)/(z*th*aspect),.5f-.5f*dot(a,u)/(z*th)};
  return std::isfinite(q.x+q.y)&&fabsf(q.x)<3 && fabsf(q.y)<3;
 }
};
inline uint32_t color(unsigned rgb,float a){return (rgb<<8)|unsigned(sat(a)*255.f+.5f);}
template<class Paint>
void ring(const View& view,V centre,V axis,float radius,float width,float alpha,float phase,bool fine,Paint& paint){
 if(!(radius>.018f && alpha>.008f))return;
 axis=unit(axis);
 V x=unit(cross(axis,fabsf(axis.z)<.86f?V{0,0,1}:V{0,1,0})),y=cross(axis,x);
 int n=fine?56:36;
 struct Rim{XY pt[6];bool ok=false;float grain=0;};
 Rim group[5];int filled=0;
 for(int i=0;i<=n;i++){
  float a=(i%n)*6.2831853f/n;
  float noise=.52f*sinf(7*a+phase)+.28f*sinf(13*a-1.3f*phase)+.20f*cosf(23*a+phase*.65f);
  V radial=x*cosf(a)+y*sinf(a);
  float w=std::min(.245f*radius,width*(1+.27f*noise));
  V p=centre+radial*(radius+.31f*w*noise)+axis*(w*.20f*sinf(11*a-phase));
  Rim here;here.ok=true;here.grain=.84f+.24f*noise;
  static constexpr float edge[]={-2.35f,-1.32f,-.55f,-.09f,.39f,1.17f};
  for(int j=0;j<6;j++)here.ok&=view.project(p+radial*(w*edge[j]),here.pt[j]);
  if(here.ok)group[filled++]=here;
  if(filled==5 || i==n || !here.ok){
   if(filled>=2){
    static constexpr float op[]={.086f,.23f,.48f,.65f,.17f};
    float grain=0;
    for(int k=0;k<filled;k++)grain+=group[k].grain/filled;
    for(int j=0;j<5;j++){
     float xy[20];int m=0,clip=15;
     for(int k=0;k<2*filled;k++){
      XY pt=k<filled?group[k].pt[j]:group[2*filled-1-k].pt[j+1];
      clip&=(pt.x<0?1:pt.x>1?2:0)|(pt.y<0?4:pt.y>1?8:0);
      xy[m++]=pt.x;xy[m++]=pt.y;
     }
     if(!clip)paint(xy,2*filled,color(j==3?0xf7fcff:0xd4e5f4,alpha*op[j]*grain));
    }
   }
   filled=0;if(here.ok)group[filled++]=here;
  }
 }
}
template<class Paint>
void impact(const View& v,V p,V dir,float radius,float t,bool fine,Paint& paint){
 if(!(t>=0 && t<1 && radius>0))return;
 float z=dot(p-v.eye,v.f);
 if(!(z>.18f && z<185))return;
 float open=.095f+.905f*(1-expf(-3.65f*t));
 float r=std::min(radius,z*v.th*1.12f)*open;
 float op=sat((1-t)*1.35f);
 V axis=unit(dir);
 ring(v,p+axis*(.14f*r),axis,r,r*(.089f+.043f*t),op,4.9f*t,fine,paint);
}
template<class Paint>
void barrier(const View& v,V p,V dir,float t,Paint& paint){
 if(!(t>=0 && t<1.9f))return;
 V n=unit(dir);
 float open=1-expf(-6.5f*t),late=std::max(0.f,t-.4f);
 float fade=sat((1.9f-t)/1.38f);fade=fade*fade*(3-2*fade);
 float z=dot(p-v.eye,v.f);
 if(!(z>.24f && z<210))return;
 float tail=std::min(z*.54f,1.25f+1.48f*open+late*late*4.5f);
 // Keep the trailing lip inside a chase camera even when it sits well behind the pilot.
 float rearDepth=z-tail*dot(n,v.f);
 float sweep=std::min((.26f+.61f*open)*std::min(z,rearDepth)*v.th,.43f+open*2.05f+late*2.2f);
 for(int j=0;j<4;j++){
  float k=j/3.f;
  V c=p+n*(.63f-(tail+.63f)*k);
  float r=sweep*(.34f+.66f*k);
  ring(v,c,n,r,r*(.10f+.048f*k),fade*(j==3?.89f:.26f+.10f*k),t*5.7f-k*2,true,paint);
 }
}
}
