#pragma once
#include "aegis_model.h"
#include "aegis_shader.h"
#include <atomic>
#include <d3d12.h>
#include <d3dcommon.h>
namespace aegis {
struct Camera{ V r;float rx;V u;float ry;V f;float nearPlane;float width,height,farPlane,hardware,gw,gh,t0,t1; };
struct Packet{Pose pose{};V camera{};bool on=false;};
namespace gpuimpl {
constexpr UINT stride=1024+maxV*sizeof(Vertex)+maxT*sizeof(Tri),slots=12,side=2048;
struct Pipe{
    ID3D12RootSignature* root=nullptr;
    ID3D12PipelineState* pass[3]{};
    ID3D12Resource *upload=nullptr,*depth=nullptr;
    uint8_t* map=nullptr;
    UINT at=0;
} gpu;
std::atomic<int> status{0};
std::atomic<ULONGLONG> shown{0},complete{0};
ID3DBlob* compile(const char* entry) {
    using Fn = HRESULT(WINAPI*)(LPCVOID, SIZE_T, LPCSTR, const void*, void*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);
    static const HMODULE dll = LoadLibraryExW(L"d3dcompiler_47.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    const auto fn = dll ? reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(dll, "D3DCompile"))) : nullptr;
    if (!fn) return util::log("aegis: no d3dcompiler_47.dll"), nullptr;
    ID3DBlob *code = nullptr, *err = nullptr;
    const HRESULT hr = fn(kAegisShader, sizeof kAegisShader - 1, "aegis", nullptr, nullptr, entry, "cs_5_1", 1u << 15, 0, &code, &err);
    if (FAILED(hr)) util::log("aegis: shader %s: %08lX %s", entry, (unsigned long)hr, err ? static_cast<const char*>(err->GetBufferPointer()) : "");
    if (err) err->Release();
    return SUCCEEDED(hr) ? code : nullptr;
}
bool buffer(ID3D12Device* d, D3D12_HEAP_TYPE type, UINT64 size, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, ID3D12Resource** out) {
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = type;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, rd.Width = size, rd.Height = rd.DepthOrArraySize = rd.MipLevels = 1;
    rd.SampleDesc.Count = 1, rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR, rd.Flags = flags;
    return SUCCEEDED(d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, state, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(out)));
}
bool init(ID3D12Device* d){
    D3D12_DESCRIPTOR_RANGE range[2]{};
    range[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV, range[0].NumDescriptors = 1;
    range[1].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV, range[1].NumDescriptors = 1, range[1].OffsetInDescriptorsFromTableStart = 1;
    D3D12_ROOT_PARAMETER p[6]{};
    p[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    p[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, p[1].DescriptorTable.NumDescriptorRanges = 2, p[1].DescriptorTable.pDescriptorRanges = range;
    p[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV, p[2].Descriptor.ShaderRegister = 1;
    p[3].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;p[3].Descriptor.ShaderRegister=1;
    p[4].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;p[4].Descriptor.ShaderRegister=2;
    p[5].ParameterType=D3D12_ROOT_PARAMETER_TYPE_UAV;p[5].Descriptor.ShaderRegister=2;
    D3D12_ROOT_SIGNATURE_DESC rd{};
    rd.NumParameters = 6, rd.pParameters = p;
    const HMODULE dll = GetModuleHandleW(L"d3d12.dll");
    const auto serialize = dll ? reinterpret_cast<HRESULT(WINAPI*)(const D3D12_ROOT_SIGNATURE_DESC*, D3D_ROOT_SIGNATURE_VERSION, ID3DBlob**, ID3DBlob**)>(
                                     reinterpret_cast<void*>(GetProcAddress(dll, "D3D12SerializeRootSignature"))) : nullptr;
    ID3DBlob *sig = nullptr, *err = nullptr;
    if (!serialize || FAILED(serialize(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &err))) return false;
    if (FAILED(d->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&gpu.root)))) return false;
    sig->Release();
    const char* names[]={"ClearSuit","Raster","Shade"};
    for(int i=0;i<3;i++){
        ID3DBlob* code=compile(names[i]);
        if(!code)return false;
        D3D12_COMPUTE_PIPELINE_STATE_DESC cs{};
        cs.pRootSignature=gpu.root;cs.CS={code->GetBufferPointer(),code->GetBufferSize()};
        HRESULT hr=d->CreateComputePipelineState(&cs,__uuidof(ID3D12PipelineState),reinterpret_cast<void**>(&gpu.pass[i]));
        code->Release();
        if(FAILED(hr))return false;
    }
    if(!buffer(d,D3D12_HEAP_TYPE_UPLOAD,UINT64(stride)*slots,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_GENERIC_READ,&gpu.upload))return false;
    if(!buffer(d,D3D12_HEAP_TYPE_DEFAULT,side*side*4+64,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,&gpu.depth))return false;
    return SUCCEEDED(gpu.upload->Map(0,nullptr,reinterpret_cast<void**>(&gpu.map)));
}
DWORD WINAPI worker(void* arg){
    bool ok=init(static_cast<ID3D12Device*>(arg));
    status=ok?2:3;
    util::log("Aegis: suit shader %s",ok?"ready":"unavailable");
    return 0;
}
void prepare(ID3D12Device* d){
    int expected=0;
    if(!status.compare_exchange_strong(expected,1))return;
    HANDLE thread=CreateThread(nullptr,0,worker,d,0,nullptr);
    if(thread)CloseHandle(thread);else status=3;
}
struct F4{V v;float w;};
struct Params{
    Camera camera;
    float x,y,w,h,progress,glow,base,time;
    F4 sun,centre,weather,body[40];
};
static_assert(sizeof(Params)<=1024);
bool render(ID3D12GraphicsCommandList* list,D3D12_GPU_DESCRIPTOR_HANDLE table,
            D3D12_GPU_VIRTUAL_ADDRESS mean,const Camera& cam,const Packet& frame){
    if(!frame.on || status!=2 || !(cam.rx>.001f && cam.ry>.001f))return false;
    static Mesh mesh;
    const auto& p=frame.pose;
    const V centre=p.pelvis-frame.camera;
    const float dist=dot(centre,cam.f);
    if(!(dist>.18f && dist<110.f) || length(p.head-frame.camera)<.34f)return false;
    if(!mesh.build(p))return false;
    float l=cam.width,t=cam.height,r=0,b=0;
    for(auto& v:mesh.verts){
        const V a=v.p-frame.camera;
        float z=dot(a,cam.f);
        if(!std::isfinite(z+a.x+a.y+a.z))return false;
        if(z<=std::max(.08f,cam.nearPlane)){v.p={0,0,-1};continue;}
        const float x=cam.width*.5f*(1+dot(a,cam.r)/(cam.rx*z));
        const float y=cam.height*.5f*(1-dot(a,cam.u)/(cam.ry*z));
        if(!std::isfinite(x+y))return false;
        v.p={x,y,z};
        l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=std::max(b,y);
    }
    const float sx=(l+r)*.5f,sy=(t+b)*.5f,span=std::max(32.f,b-t);
    float caster=p.shadow*std::clamp((p.progress-.84f)*8.f,0.f,1.f);
    if(caster>.001f && r>l && b>t && dist<25.f){
        float l0=l,r0=r,t0=t,b0=b;
        for(float height:{.4f,1.1f,1.9f}){
            V q=centre+V{0,0,height-.94f}-p.sun*(height/std::max(.22f,p.sun.z));
            float z=dot(q,cam.f);
            if(z<=.18f)continue;
            float x=cam.width*.5f*(1+dot(q,cam.r)/(cam.rx*z)),y=cam.height*.5f*(1-dot(q,cam.u)/(cam.ry*z));
            float half=.21f*span;
            l=std::min(l,x-half);r=std::max(r,x+half);t=std::min(t,y-half);b=std::max(b,y+half);
        }
        l=std::max(l,l0-.95f*span);r=std::min(r,r0+.95f*span);
        t=std::max(t,t0-.85f*span);b=std::min(b,b0+.85f*span);
        if(r-l>side || b-t>side){l=l0;r=r0;t=t0;b=b0;caster=0;}
    }
    l=std::max(0.f,std::floor(l));t=std::max(0.f,std::floor(t));
    r=std::min(cam.width,std::ceil(r));b=std::min(cam.height,std::ceil(b));
    if(!(r>l && b>t))return false;
    if(r-l>side)l=std::floor(.5f*(l+r-side));
    if(b-t>side)t=std::floor(.5f*(t+b-side));
    const auto w=UINT(std::min(float(side),r-l)),h=UINT(std::min(float(side),b-t));
    Params k{cam,l,t,float(w),float(h),p.progress,p.glow,std::max(0.f,dist-4.f),p.clock};
    k.sun={unit(p.sun),p.day};k.centre={centre,caster};
    int n=0;
    auto add=[&](V a,V b,float radius){
        k.body[n++]={a-frame.camera,radius};k.body[n++]={b-frame.camera,0};
    };
    auto& A=p.side[0];auto& B=p.side[1];
    V mid=(A.shoulder+B.shoulder)*.5f;
    add(p.pelvis,mid,.166f);add(A.shoulder,B.shoulder,.115f);
    add(p.head,p.head+unit(p.head-mid)*.062f,.108f);
    for(auto& j:p.side){
        add(j.thigh,j.knee,.093f);add(j.knee,j.ankle,.069f);add(j.ankle,j.toe,.064f);
        add(j.shoulder,j.elbow,.073f);add(j.elbow,j.knuckle,.056f);
    }
    if(p.cape && p.sim)for(int i=1;i<=11;i+=2)
        add(p.pelvis+p.cloth[2][i],p.pelvis+p.cloth[16][i],.095f);
    k.weather={{p.rain,p.brightness,float(n)},span};
    k.body[39]={{sx,sy,0},0};
    UINT off=stride*(gpu.at++%slots);
    constexpr UINT vs=1024,fs=vs+maxV*sizeof(Vertex);
    std::memcpy(gpu.map+off,&k,sizeof k);
    std::memcpy(gpu.map+off+vs,mesh.verts.data(),mesh.verts.size()*sizeof(Vertex));
    std::memcpy(gpu.map+off+fs,mesh.tris.data(),mesh.tris.size()*sizeof(Tri));
    auto addr=gpu.upload->GetGPUVirtualAddress()+off;
    list->SetComputeRootSignature(gpu.root);
    list->SetComputeRootConstantBufferView(0,addr);
    list->SetComputeRootDescriptorTable(1,table);
    list->SetComputeRootUnorderedAccessView(2,mean);
    list->SetComputeRootShaderResourceView(3,addr+vs);
    list->SetComputeRootShaderResourceView(4,addr+fs);
    list->SetComputeRootUnorderedAccessView(5,gpu.depth->GetGPUVirtualAddress());
    D3D12_RESOURCE_BARRIER bar{};bar.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
    for(int i=0;i<3;++i){
        list->SetPipelineState(gpu.pass[i]);
        if(i==1)list->Dispatch(UINT(mesh.tris.size()),1,1);
        else list->Dispatch((w+7)/8,(h+7)/8,1);
        list->ResourceBarrier(1,&bar);
    }
    if(p.progress>=.85f && w>5 && h>8 && dist>.45f && dist<100.f)complete.store(p.ticket);
    else complete.store(0);
    shown=GetTickCount64();
    return true;
}
} // gpuimpl
} // aegis
