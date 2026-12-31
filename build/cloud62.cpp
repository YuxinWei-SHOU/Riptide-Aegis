#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cmath>
#include <cassert>
#include <vector>
#include <string>
#include "laser_hlsl.h"
#define OK(x) do{auto hr=(x);if(FAILED(hr)){printf("failure at %d %x\n",__LINE__,hr);return 1;}}while(0)
struct F{float x,y,z,w;};
int main(){
 ID3D11Device* d;ID3D11DeviceContext* c;
 OK(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&d,nullptr,&c));
 ID3DBlob *o=nullptr,*e=nullptr;
 for(const char* pass:{"Measure","Draw"}){
  ID3DBlob *shader=nullptr,*msg=nullptr;
  HRESULT compiled=D3DCompile(kLaserHlsl,sizeof(kLaserHlsl)-1,"laser",0,0,pass,"cs_5_1",1u<<15,0,&shader,&msg);
  if(msg){puts((char*)msg->GetBufferPointer());msg->Release();}
  OK(compiled);shader->Release();
 }
 puts("Native shader compilation passed: Measure + Draw cs_5_1");
 std::string src=kLaserHlsl;
 // D3D11 CS 5.0 has no multi-component typed UAV load. Use a read-only alias of the input.
 src.replace(src.find("float3 scene = Out["),19,"float3 scene = Src[");
 src="Texture2D<float4> Src:register(t1);\n"+src;
 HRESULT result=D3DCompile(src.data(),src.size(),"FX",0,0,"Draw","cs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&o,&e);
 if(e)puts((char*)e->GetBufferPointer());OK(result);
 ID3D11ComputeShader* shader;OK(d->CreateComputeShader(o->GetBufferPointer(),o->GetBufferSize(),nullptr,&shader));
 c->CSSetShader(shader,nullptr,0);
 const unsigned w=640,h=360;
 std::vector<F> pixels(w*h,{.12,.22,.32,1});std::vector<float> z(w*h,100);
 D3D11_TEXTURE2D_DESC desc{w,h,1,1,DXGI_FORMAT_R32_FLOAT,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};
 ID3D11Texture2D *depth,*in,*out,*read;
 OK(d->CreateTexture2D(&desc,nullptr,&depth));desc.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
 OK(d->CreateTexture2D(&desc,nullptr,&in));desc.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
 OK(d->CreateTexture2D(&desc,nullptr,&out));desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 OK(d->CreateTexture2D(&desc,nullptr,&read));
 ID3D11ShaderResourceView* sr[2];OK(d->CreateShaderResourceView(depth,nullptr,&sr[0]));OK(d->CreateShaderResourceView(in,nullptr,&sr[1]));
 c->CSSetShaderResources(0,2,sr);
 ID3D11UnorderedAccessView* u[2];OK(d->CreateUnorderedAccessView(out,nullptr,&u[0]));
 D3D11_BUFFER_DESC bd{4,D3D11_USAGE_DEFAULT,D3D11_BIND_UNORDERED_ACCESS,0,D3D11_RESOURCE_MISC_BUFFER_STRUCTURED,4};
 ID3D11Buffer *mean,*b;float mid=.22;D3D11_SUBRESOURCE_DATA initial{&mid};
 OK(d->CreateBuffer(&bd,&initial,&mean));OK(d->CreateUnorderedAccessView(mean,nullptr,&u[1]));
 c->CSSetUnorderedAccessViews(0,2,u,nullptr);
 F a[144]{};bd={sizeof a,D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER};
 OK(d->CreateBuffer(&bd,nullptr,&b));c->CSSetConstantBuffers(0,1,&b);
 a[0]={1,0,0,.888889f};a[1]={0,0,1,.5};a[2]={0,1,0,.1};a[3]={w,h,150,0};a[4]={w,h};
 std::vector<F> player;
 for(int i=0;i<7;i++){
  if(i>=4){
   std::fill(a+5,a+144,F{});std::fill(z.begin(),z.end(),100.f);
   a[17].z=1;a[9]={.0055,24,1,7};
   F l={-.035f,3,0,1},r={.035f,3,0,1},end={2,9,0,1};
   if(i==4){a[5]=l;a[6]=r;a[7]=end;a[8]={-.31622777f,-.9486833f,0,1};}
   else {a[82]=l;a[83]=r;a[84]=end;if(i==6)a[84].w=-1;}
  }
  a[15]=a[16]=a[115]=a[116]={};
  if(i==0){a[115]={0,6,0,2.75};a[116]={0,1,0,.31};}
  if(i==1){a[15]={0,9,0,1};a[16]={0,1,0,.32};}
  if(i==2 || i==3){
   std::fill(pixels.begin(),pixels.end(),i==2?F{.21,.09,.08,1}:F{.30,.18,.05,1});
   std::fill(z.begin(),z.end(),1.f);a[132]={0,1,0,1.55};
  }
  c->UpdateSubresource(b,0,nullptr,a,0,0);c->UpdateSubresource(depth,0,nullptr,z.data(),4*w,0);
  c->UpdateSubresource(in,0,nullptr,pixels.data(),16*w,0);c->UpdateSubresource(out,0,nullptr,pixels.data(),16*w,0);
  c->Dispatch(w/8,h/8,1);c->CopyResource(read,out);
  D3D11_MAPPED_SUBRESOURCE m;OK(c->Map(read,0,D3D11_MAP_READ,0,&m));
  int n=0;float core=0;
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){
   auto f=((F*)((char*)m.pData+y*m.RowPitch))[x];assert(std::isfinite(f.x+f.y+f.z));
   if(i==4)player.push_back(f);
   if(i==5){auto ref=player[y*w+x];assert(std::abs(ref.x-f.x)+std::abs(ref.y-f.y)+std::abs(ref.z-f.z)<.0001f);}
   if(f.x>pixels[0].x+.002)n++;
   if(y==h/2&&x==w/2)core=f.x-pixels[0].x;
  }
  c->Unmap(read,0);printf("%d changed pixels %d center red delta %.4f\n",i,n,core);
  if(i<2 && (n<500 || fabsf(core)>.002))return 2;
  if(i==2 && (core!=0 || n))return 3;
  if(i==3 && n)return 4;
  if(i>=4 && n<40)return 5;
 }
 puts("Software rasterizer: punch, supersonic shock, red/gold surfaces, hero and guard pixel match, rival beam passed");
}