#pragma once
static constexpr char kAegisShader[]=R"HLSL(
cbuffer Camera:register(b0){
    float4 right,up,fwd,size,grid;
    float4 region; // origin and tile dimensions
    float4 state; // progress, glow, min depth, seconds
    float4 sun,centre,weather,body[40];
};
struct Vertex{float4 p;float4 n;float4 uv;};
StructuredBuffer<Vertex> points:register(t1);
StructuredBuffer<uint4> faces:register(t2);
Texture2D<float> depthImage:register(t0);
RWTexture2D<float4> image:register(u0);
RWStructuredBuffer<float> light:register(u1);
RWStructuredBuffer<uint> pixels:register(u2);
float wedge(float2 a,float2 b){return a.x*b.y-a.y*b.x;}
float3 weights(float2 p,float2 a,float2 e,float2 f,float inv){
    float v=wedge(p-a,f)*inv,w=wedge(e,p-a)*inv;
    return float3(1-v-w,v,w);
}
float noise(float2 p){float3 h=frac(p.xyx*.1031);h+=dot(h,h.yzx+33.33);return frac((h.x+h.y)*h.z);}
float depthAt(float2 px){
    float d=depthImage.Load(int3(clamp(int2(px*grid.xy/size.xy),0,int2(grid.xy)-1),0));
    return size.w<.5?(d>0?d:1e6):fwd.w*size.z/max(d*(size.z-fwd.w)+fwd.w,1e-9);
}
float3 atDepth(float2 xy,float z){
    float2 ndc=xy/size.xy*2-1;
    return (fwd.xyz+right.xyz*(ndc.x*right.w)-up.xyz*(ndc.y*up.w))*z;
}
// Analytic intersections of a world-space light ray with a posed capsule rig.
float castBody(float3 pos){
    float3 d=sun.xyz,offset=centre.xyz-pos;
    float range=dot(offset,d);
    if(range< -1.4 || range>6 || length(offset-d*range)>1.52)return 0;
    float occ=0;
    [loop]for(int i=0;i<(int)weather.z;i+=2){
        float3 p=body[i].xyz-pos,v=body[i+1].xyz-body[i].xyz;
        float vd=dot(v,d),pd=dot(p,d),vv=dot(v,v);
        float u=saturate((vd*pd-dot(p,v))/max(.000001,vv-vd*vd));
        float s=clamp(pd+vd*u,.006,6);
        float dist=length(p+v*u-d*s);
        float feather=.008+.016*s;
        occ=max(occ,(1-smoothstep(body[i].w-feather,body[i].w+feather,dist))*saturate((pd+vd*u+.09)*11));
        if(occ>.998)break;
    }
    return occ;
}
float sunVisibility(float3 origin){
    if(sun.w<.01)return 0;
    float visibility=1;
    [unroll]for(int i=0;i<7;i++){
        float stepDist=.14+.067*i*i;
        float3 p=origin+sun.xyz*stepDist;
        float z=dot(p,fwd.xyz);
        float2 screen=.5+.5*float2(dot(p,right.xyz)/right.w,-dot(p,up.xyz)/up.w)/max(z,.001);
        if(z>.1 && all(screen>0) && all(screen<1)){
            float dz=z-depthAt(screen*size.xy);
            visibility=min(visibility,1-.81*smoothstep(.04,.14,dz)*(1-smoothstep(.27,1.6,dz)));
        }
    }
    return visibility;
}
uint probe(){return 2048*2048;}
void measureSuit(){
    float3 sum=0;
    float avg=clamp(light[0],.00001,30000);
    [loop]for(int i=0;i<48;i++){
        float a=i*2.399963;
        float2 px=body[39].xy+weather.w*float2(cos(a)*.31,.21+.32*sin(a))*(.71+.094*(i%5));
        float3 c=image[uint2(clamp(px,0,size.xy-1))].rgb;
        sum+=clamp(c/avg,0,5);
    }
    sum/=48;
    if(dot(sum,sum)<.0001)sum=1;
    float stamp=asfloat(pixels[probe()+3]);
    if(state.w>stamp && state.w-stamp<.2 && stamp>0){
        float3 old=asfloat(uint3(pixels[probe()],pixels[probe()+1],pixels[probe()+2]));
        sum=lerp(old,sum,1-exp(-14*(state.w-stamp)));
    }
    pixels[probe()+3]=asuint(state.w);
    pixels[probe()]=asuint(sum.r);
    pixels[probe()+1]=asuint(sum.g);
    pixels[probe()+2]=asuint(sum.b);
}
[numthreads(8,8,1)]
void ClearSuit(uint3 id:SV_DispatchThreadID){
    if(all(id.xy==0))measureSuit();
    if(all(id.xy<uint2(region.zw)))pixels[id.y*(uint)region.z+id.x]=0xffffffff;
}
// Each group scans a projected triangle. Pack depth and face in one atomic write.
[numthreads(32,1,1)]
void Raster(uint3 group:SV_GroupID,uint lane:SV_GroupIndex){
    uint i=group.x;
    uint3 ids=faces[i].xyz;
    float4 a=points[ids.x].p,b=points[ids.y].p,c=points[ids.z].p;
    if(min(a.z,min(b.z,c.z))<=max(.08,fwd.w) || min(a.w,min(b.w,c.w))>state.x+.018)return;
    float2 e=b.xy-a.xy,f=c.xy-a.xy;
    float det=wedge(e,f);
    if(abs(det)<.002)return;
    int2 lo=max(int2(region.xy),int2(floor(min(a.xy,min(b.xy,c.xy)))));
    int2 hi=min(int2(region.xy+region.zw),int2(ceil(max(a.xy,max(b.xy,c.xy)))));
    if(any(hi<=lo))return;
    uint2 span=uint2(hi-lo);
    if(span.x*span.y>524288)return;
    float3 iz=1/float3(a.z,b.z,c.z);
    [loop]for(uint t=lane;t<span.x*span.y;t+=32){
        int2 p=lo+int2(t%span.x,t/span.x);
        float3 w=weights(float2(p)+.5,a.xy,e,f,1/det);
        if(min(w.x,min(w.y,w.z))<-.00001)continue;
        float z=1/dot(w,iz);
        if(state.x<1 && dot(w*iz,float3(a.w,b.w,c.w))*z>state.x+.013*(noise(floor(p*.45))-.5))continue;
        uint2 local=uint2(p-region.xy);
        uint key=((uint)clamp((z-state.z)*6400,0,65534)<<16)|i;
        InterlockedMin(pixels[local.y*(uint)region.z+local.x],key);
    }
}
float3 cloth(float2 uv){
    float u=uv.x,v=uv.y,h=.11+.14*(1-abs(u*2-1));
    if(v<h){
        float2 t=uv*float2(7,18);
        t.x+=.5*fmod(floor(t.y),2);
        float2 a=frac(t)-.5;
        float angle=atan2(a.x,-a.y);
        float star=step(length(a),.19+.068*cos(5*angle));
        return lerp(float3(.028,.06,.133),float3(.88,.78,.57),star);
    }
    return lerp(float3(.235,.011,.017),float3(.65,.55,.43),fmod(floor(min(u,.9999)*11),2));
}
[numthreads(8,8,1)]
void Shade(uint3 id:SV_DispatchThreadID){
    if(any(id.xy>=uint2(region.zw)))return;
    uint key=pixels[id.y*(uint)region.z+id.x];
    if(key==0xffffffff && centre.w<.001)return;
    uint2 p=id.xy+uint2(region.xy);
    float2 samplePos=float2(p)+.5;
    float sceneZ=depthAt(samplePos);
    if(key==0xffffffff){
        if(sceneZ>80 || sceneZ<.1)return;
        float3 pos=atDepth(samplePos,sceneZ);
        float occ=castBody(pos);
        if(occ>.001){
            float4 src=image[p];
            float intensity=saturate(dot(src.rgb,float3(.213,.715,.072))/max(.00001,light[0]));
            float amount=centre.w*occ*(.14+.62*sun.w*(1-.71*weather.x))*(.56+.44*intensity);
            image[p]=float4(src.rgb*(1-amount*float3(1,.974,.91)),src.a);
        }
        return;
    }
    float z=state.z+float(key>>16)/6400;
    if(sceneZ+(state.x<.98?.135:.025)<z)return;
    uint3 ids=faces[key&65535].xyz;
    Vertex a=points[ids.x],b=points[ids.y],c=points[ids.z];
    float2 e=b.p.xy-a.p.xy,f=c.p.xy-a.p.xy;
    float3 w=weights(samplePos,a.p.xy,e,f,1/wedge(e,f))/float3(a.p.z,b.p.z,c.p.z);
    w/=max(dot(w,float3(1,1,1)),1e-6);
    float gate=dot(w,float3(a.p.w,b.p.w,c.p.w));
    float4 st=a.uv*w.x+b.uv*w.y+c.uv*w.z;
    float2 uv=st.xy;
    if(a.uv.z>.7)st.z=a.uv.z;
    float3 N=a.n.xyz*w.x+b.n.xyz*w.y+c.n.xyz*w.z;
    N*=rsqrt(max(.00001,dot(N,N)));
    float2 xy=samplePos/size.xy*2-1;
    float3 V=normalize(-fwd.xyz-right.xyz*xy.x*right.w+up.xyz*xy.y*up.w);
    if(dot(N,V)<0)N=-N;
    uint m=(uint)(a.n.w+.5);
    float u=uv.x,v=uv.y,edge=min(u,1-u),shine=0,ao=1;
    float grain=noise(floor(uv*float2(453,316)));
    float cell=noise(floor(uv*float2(85,74)));
    gate=clamp(gate+(.019*(cell-.5)+.006*(grain-.5))*saturate(30*(1-state.x)),.001,.976);
    float3 dye=float3(.019,.035,.087);
    float3 gold=float3(.57,.313,.103);
    if(m==1)dye=float3(.158,.009,.016);
    if(m==2||m==8)dye=gold;
    if(m==3)dye=float3(.067,.072,.087);
    if(m==4)dye=float3(.036,.064,.151);
    if(m==6)dye=cloth(uv);
    if(m==7)dye=float3(.004,.005,.009);
    if(m==0 && (a.uv.z==1 || a.uv.z==5) && abs(a.uv.z-c.uv.z)<.1 && abs(a.uv.z-b.uv.z)<.1 && abs(a.uv.x-c.uv.x)<.6 && abs(a.uv.x-b.uv.x)<.6){
        float seam=0;
        if(st.z>4){
            float a=abs(u-.5);
            float side=.105+.026*smoothstep(.48,.85,v)-.036*smoothstep(.8,1,v);
            seam=a<side?min(abs(a-side),abs(v-.878+.57*a)*.34):abs(a-side);
            if(v<.3 || a>.257 || v>.878-.57*side && a>side)seam=1;
            dye*=1-.28*smoothstep(side,side+.019,a)*(1-smoothstep(side+.032,side+.051,a));
            ao*=1-.28*exp(-abs(v-.306)*98);
        }else{
            seam=abs(u-.688-.019*sin(5*v));
            dye*=1-.26*smoothstep(.69,.706,u)*(1-smoothstep(.718,.739,u));
            ao*=1-.25*exp(-abs(v-.5)*47);
        }
        float width=st.z>4?.0017:.004;
        float trim=1-smoothstep(.58,1.3,seam/width);
        ao*=.6+.4*smoothstep(.9,2.7,seam/width);
        dye=lerp(dye,gold,trim);shine=trim;
    }
    if(m==1 && (st.z==2 || st.z==3 || st.z==7)){
        float arch=abs(u-.5);
        float cuff=st.z==7?.2:v;
        float hem=1-smoothstep(.009,.017,abs(cuff-.972));
        float edgeLine=min(abs(cuff-.915),abs(cuff-.595-.52*arch));
        float flap=smoothstep(.59,.62,cuff-.52*arch);
        dye*=1-.29*flap;
        dye=lerp(dye,gold,hem);shine=hem;
        ao*=.53+.47*smoothstep(.003,.013,edgeLine);
        ao*=1-.35*exp(-abs(arch-.232)*167);
        ao*=.95+.05*cos(146*v+sin(u*30)*1.91)*(1-smoothstep(.17,.59,cuff));
    }
    if(m==1 && st.z==10){
        float trim=1-smoothstep(.025,.051,abs(v-.957));
        float mid=abs(u-.5);
        float slit=.006+.023*v;
        dye=lerp(dye,float3(.004,.009,.018),1-smoothstep(slit-.002,slit,mid));
        trim=max(trim,1-smoothstep(.001,.005,abs(mid-slit)));
        dye=lerp(dye,gold,trim);shine=trim;
    }
    if(m==2 && st.z>3.8 && st.z<4.2){
        float ridge=abs(u-.5)*2,shaft=1-smoothstep(.012,.066,ridge);
        float veins=pow(.5+.5*cos(89*v-27*ridge),4);
        ao=(.57+.43*smoothstep(0,.43,v))*(.25+.75*smoothstep(.0,.096,edge));
        ao*=.16+.84*smoothstep(.0,.135,1-v);
        dye*=.80+.62*shaft-.33*veins+.18*ridge;
        shine=.6+.4*shaft;
    }
    if(m==2 && st.z>7.8)ao*=.47;
    if(m==2 && st.z>5.8 && st.z<6.2){
        float t=abs(frac(u*30)-.5)*2;
        float groove=abs(t-2*abs(v-.5));
        ao*=.55+.45*smoothstep(0,.126,groove);
        ao*=.4+.6*smoothstep(.0,.048,abs(abs(v-.5)-.345));
        dye*=.68+.29*t;
    }
    if(m==6){
        float border=min(edge,min(v,1-v));
        ao*=.57+.43*smoothstep(0,.027,border);
        if(abs(border-.008)<.0014)dye=gold*.64;
        ao*=.87+.13*cos(38*u+2*v);
    }
    if(m==3||m==4){
        if(st.w<.4){
            float x=abs(st.z),y=st.w;
            float joint=abs(x-(.038+.6*(y+.11)));
            if(y<-.038 && y>-.122){
                ao*=.26+.74*smoothstep(0,.0025,joint);
                if(x>.039+.6*(y+.11))dye*=1.1;
            }
            if(m==3)ao*=.75+.25*smoothstep(0,.005,x);
        }
        if(m==4 && st.w>.4 && v>.27){
            float lines=abs(frac(u*9)-.5);
            ao*=.51+.49*smoothstep(.003,.028,lines);
        }
    }
    if(m==8)dye*=.63+.48*smoothstep(.02,.39,edge);
    float metal=(m==2 || m==8)?1:(m==3?.85:(m==4?.57:shine));
    float3 localLight=asfloat(uint3(pixels[probe()],pixels[probe()+1],pixels[probe()+2]));
    float lum=max(.01,dot(localLight,float3(.213,.715,.072)));
    float3 tint=lerp(float3(1,1,1),clamp(localLight/lum,.51,1.62),.41);
    float3 pos=atDepth(samplePos,z);
    float direct=sun.w*(1-.78*weather.x)*sunVisibility(pos+N*.03)*smoothstep(.08,1.47,lum);
    float3 L=sun.xyz;
    float3 K=normalize(float3(.23,-.19,.78)+V*.65);
    float lambert=saturate(dot(L,N));
    float sky=.52+.36*N.z;
    float diffuse=.38+.34*sky+.16*saturate(dot(K,N))+1.05*direct*lambert;
    float rim=pow(1-saturate(dot(N,V)),3);
    float gloss=pow(saturate(dot(normalize(V+L),N)),lerp(31,72,metal))*direct;
    float strip=pow(saturate(dot(normalize(V+K),N)),46);
    float3 col=dye*diffuse*(.925+.15*grain);
    col+=float3(.38,.51,.78)*rim*(.08+.24*metal);
    col+=lerp(float3(.052,.059,.083),.28+dye,metal)*(gloss+.34*strip)*(1+.53*weather.x);
    float3 bounce=lerp(float3(.86,.87,1.08),float3(1.06,1.015,.93),sun.w);
    float exposure=clamp(light[0],.00001,30000);
    float intensity=clamp(pow(lum,.43),.65,1.85)*weather.y;
    col*=tint*bounce*intensity;
    if(m==0 || m==1 || m==6){
        float weave=sin((uv.x+uv.y)*780)*cos((uv.x-uv.y)*706);
        col*=.91+.11*weave+.075*grain;
        if(m==1)col*=.92+.092*grain;
    }
    if(m==2)col*=.82+.27*grain;
    col*=exposure*lerp(3.21,1.71,metal)*ao;
    float energy=state.y*lerp(1.9,1.,sun.w);
    if(m==5){
        float core=smoothstep(.05,.42,min(v,1-v))*smoothstep(.01,.28,edge);
        col=exposure*(float3(.11,.0002,.0002)+energy*float3(20,2.9*core,2.2*core));
    }
    if(m==8)col+=float3(1,.15,.02)*exposure*(1-smoothstep(.02,.25,state.x))*9;
    if(state.x<.999){
        float front=1-smoothstep(.001,.038,abs(gate-state.x));
        float spark=pow(saturate(cell),9)*exp(-abs(gate-state.x)*28);
        col+=exposure*(float3(6.4,1.32,.19)*front*(.48+grain)+float3(13,6,2)*spark);
    }
    if(state.x<.998){
        float mask=smoothstep(-.005,.029,state.x-gate);
        col=lerp(image[p].rgb,col,mask);
    }
    image[p]=float4(col,1);
}
)HLSL";
