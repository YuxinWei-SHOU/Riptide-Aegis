#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include <initializer_list>
namespace aegis {
struct V{
    float x=0,y=0,z=0;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(float k)const{return {x*k,y*k,z*k};}
};
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float length(V a){return std::sqrt(dot(a,a));}
inline V unit(V a,V fallback={0,0,1}){float l=length(a);return l>.0001f?a*(1/l):fallback;}
inline V mix(V a,V b,float t){return a+(b-a)*t;}
struct Basis{
    V o,x{1,0,0},y{0,1,0},z{0,0,1};
    V dir(V p)const{return x*p.x+y*p.y+z*p.z;}
    V at(V p)const{return o+dir(p);}
    Basis moved(V p)const{return {at(p),x,y,z};}
};
inline Basis axes(V o,V up,V right){
    V z=unit(up),y=unit(cross(z,right),unit(cross(z,{0,1,0}),{1,0,0}));
    return {o,unit(cross(y,z)),y,z};
}
struct Side { V thigh,knee,ankle,toe,shoulder,elbow,wrist,knuckle,eye; V finger[5][3]{};bool digits=false; };
struct Pose{
    V pelvis,head,forward{0,1,0},wind{},spine{};
    uint64_t ticket=0;
    bool curved=false;
    Side side[2];
    float clock=0,scale=1,progress=1,glow=1.65f;
    bool cape=true,sim=false;
    V cloth[17][13]{},sun{-.54f,.41f,.735f};
    float day=1,brightness=1,shadow=.84f,rain=0;
};
// Verlet integration in pelvis-relative space. The top edge is constrained to the collar.
struct Cloth {
    static constexpr int X=12,Y=16;
    V q[Y+1][X+1]{},prev[Y+1][X+1]{},oldRoot{},oldVel{};
    bool live=false;
    float residue=0;
    static float width(float t){return .217f+.27f*std::pow(t,.82f);}
    void advance(Pose& p,float dt,float breeze,float soft){
        if(!p.cape){live=false;return;}
        const auto& l=p.side[0];const auto& r=p.side[1];
        V shoulders=(l.shoulder+r.shoulder)*.5f-p.pelvis;
        Basis b=axes({},shoulders,r.shoulder-l.shoulder);
        V back=b.y*(-1);
        auto pin=[&](int i){float t=i*(2.f/X)-1;return shoulders+b.dir({t*.21f,-.086f-.011f*(1-t*t),.061f-.021f*t*t});};
        auto rest=[&](int i,int j){
            float t=i*(2.f/X)-1,v=j/float(Y);
            return pin(i)+b.x*(t*(width(v)-width(0)))-b.z*(1.333f*v)+back*(.13f*(1-std::exp(-9*v))+.094f*v+.026f*std::sin(t*16)*v);
        };
        V move=p.pelvis-oldRoot;oldRoot=p.pelvis;
        V vel=dt>.001f?move*(1/dt):oldVel;
        if(!live || dt>.0999f || length(move)>12){
            for(int j=0;j<=Y;j++)for(int i=0;i<=X;i++)q[j][i]=prev[j][i]=rest(i,j);
            residue=0;oldVel=vel={};live=true;
        }
        V accel=(vel-oldVel)*(1.f/std::max(.01f,dt));oldVel=mix(oldVel,vel,1-std::exp(-9*dt));
        accel=accel*std::min(1.f,32/std::max(length(accel),.001f));
        constexpr float h=1/90.f;
        residue=std::min(residue+dt,.069f);
        float speed=std::min(1.f,length(p.wind)/18);
        float angle=p.clock*.19f+.37f*std::sin(.51f*p.clock);
        V wind=V{std::cos(angle),std::sin(angle),.03f}*breeze;
        V flow=wind+p.wind*.87f;
        flow=flow*std::min(1.f,24.f/std::max(.01f,length(flow)));
        auto pair=[&](int i,int j,int a,int c,float len,float spring){
            V v=q[c][a]-q[j][i];float d=length(v);
            V solve=v*((d-len)*spring/std::max(.0001f,d));
            if(j>0)q[j][i]=q[j][i]+solve*.5f;
            if(c>0)q[c][a]=q[c][a]-solve*(j?.5f:1.f);
        };
        for(int i=0;i<=X;i++)q[0][i]=prev[0][i]=pin(i);
        while(residue>=h){
            residue-=h;
            for(int j=1;j<=Y;j++)for(int i=0;i<=X;i++){
                float v=j/float(Y),u=i/float(X);
                V pos=q[j][i],delta=pos-prev[j][i];
                float gust=std::sin(p.clock*4.7f-7*v+u*3)+.5f*std::sin(p.clock*8.3f-13*v+u*6);
                V air=flow*(1.78f+.52f*gust)+back*(1.3f+gust*(.65f+.43f*breeze+speed*5));
                V force=V{0,0,-9.81f}+air*(.42f+v)-accel*(.22f+.14f*v);
                prev[j][i]=pos;
                q[j][i]=pos+delta*(.954f+.016f*soft)+force*(h*h);
            }
            for(int iter=0;iter<5;iter++){
                for(int j=0;j<=Y;j++){
                    float w=2*width(j/float(Y))/X;
                    for(int i=0;i<=X;i++){
                        if(j<Y)pair(i,j,i,j+1,1.378f/Y,.98f);
                        if(i<X && j>0)pair(i,j,i+1,j,w,.76f);
                        if(i<X && j<Y){
                            float hyp=std::sqrt(w*w+1.90f/(Y*Y));
                            pair(i,j,i+1,j+1,hyp,.29f);
                            pair(i+1,j,i,j+1,hyp,.29f);
                        }
                        if(j<Y-1)pair(i,j,i,j+2,2.74f/Y,.26f-.145f*soft);
                    }
                }
                for(int j=1;j<=Y;j++)for(int i=0;i<=X;i++){
                    float f=j/float(Y);
                    V& a=q[j][i];
                    a=mix(a,rest(i,j),(.0012f+.0042f*(1-soft))*(1-.72f*speed));
                    a=a+back*std::max(0.f,std::min(.169f,.11f+.39f*f)-dot(a,back));
                    // One-sided swept contact. A fast heel must never settle on the wrong side of the fabric.
                    if(j>3){
                        float support=dot(a,back);
                        auto contact=[&](V start,V end,float radius){
                            V d=end-start,s=start-p.pelvis;
                            V lateral=d-back*dot(d,back),delta=a-s;
                            float k=std::clamp(dot(delta,lateral)/std::max(.0001f,dot(lateral,lateral)),0.f,1.f);
                            V foot=s+d*k;
                            V gap=a-foot;
                            float x=dot(gap,b.x),z=dot(gap,b.z);
                            float reach=dot(foot,back)+radius-.80f*std::sqrt(x*x+z*z*.71f);
                            support=std::max(support,reach);
                        };
                        for(auto& leg:p.side){
                            contact(leg.thigh,leg.knee,.197f);
                            contact(leg.knee,leg.ankle,.192f);
                            contact(leg.ankle,leg.toe,.186f);
                            contact(leg.ankle,leg.ankle,.192f);
                        }
                        float push=std::max(0.f,support-dot(a,back));
                        a=a+back*push;prev[j][i]=prev[j][i]+back*(push*.85f);
                    }
                }
            }
        }
        for(int j=0;j<=Y;j++)for(int i=0;i<=X;i++)p.cloth[j][i]=q[j][i];
        p.sim=true;
    }
};
struct Vertex{V p;float gate;V normal;float mat;float u,v,spare[2];};
struct Tri{uint32_t a,b,c,pad=0;};
static_assert(sizeof(Vertex)==48 && sizeof(Tri)==16);
enum Finish{Navy,Red,Gold,Mask,Shell,Eye,Cape,Black,Emblem};
constexpr int maxV=26000,maxT=46000;
struct Ring{float z,rx,ry,cy=0;};
struct Mesh{
    std::vector<Vertex> verts;
    std::vector<Tri> tris;
    float fit=1;
    int part=0; std::vector<unsigned char> region;
    uint32_t put(V p,V n,Finish m,float g,float u=0,float v=0){
        unsigned id=unsigned(verts.size());
#ifdef AEGIS_BIND
        region.push_back((unsigned char)part);
#endif
        verts.push_back({p,std::clamp(g,.005f,.982f),unit(n),float(m),u,v,{}});
        return id;
    }
    void quad(unsigned a,unsigned b,unsigned c,unsigned d){
        tris.push_back({a,b,c});tris.push_back({a,c,d});
    }
    // Smooth elliptical cross sections. Gates are interpolated on the surface.
    void loft(Basis b,Finish m,float from,float to,std::initializer_list<Ring> rings,int sides=14){
        unsigned start=unsigned(verts.size());
        auto r=rings.begin();
        int rows=int(rings.size());
        for(int j=0;j<rows;++j){
            auto lo=r[j?j-1:0],hi=r[j+1<rows?j+1:j],s=r[j];
            float t=(s.z-r[0].z)/std::max(.00001f,r[rows-1].z-r[0].z);
            for(int i=0;i<=sides;++i){
                float u=float(i)/sides,a=(u-.5f)*6.2831853f,x=std::sin(a),y=std::cos(a);
                V tangent{y*s.rx,-x*s.ry,0},rise{x*(hi.rx-lo.rx),y*(hi.ry-lo.ry)+hi.cy-lo.cy,hi.z-lo.z};
                V n=unit(cross(rise,tangent),{x,y,0});
                float g=from+(to-from)*t;

                unsigned k=put(b.at({fit*x*s.rx,fit*(s.cy+y*s.ry),s.z}),b.dir(n),m,g,u,t);
                if(i && j)quad(k-sides-2,k-1,k,k-sides-1);
            }
        }
        for(int end=0;end<2;++end){
            auto s=r[end?rows-1:0];unsigned k=start+(end?rows-1:0)*(sides+1);
            unsigned mid=put(b.at({0,s.cy*fit,s.z}),b.z*(end?1.f:-1.f),m,end?to:from,.5f,float(end));
            for(int i=0;i<sides;++i)tris.push_back({mid,k+i+unsigned(end),k+i+1-unsigned(end)});
        }
    }
    void oval(Basis b,V center,V size,Finish m,float gate,int sides=10){
        float z=size.z,x=size.x,y=size.y;
        loft(b.moved(center),m,gate+.02f,gate-.02f,{{-z,.001f,.001f},{-.68f*z,.73f*x,.73f*y},{0,x,y},{.68f*z,.73f*x,.73f*y},{z,.001f,.001f}},sides);
    }
    // Tapered strip lying on a surface, used for piping and the visor.
    void band(Basis b,V a,V e,float aw,float ew,Finish m,float gate,V face={0,1,0}){
        V w=unit(cross(face,e-a)),n=b.dir(face);
        unsigned k=put(b.at(a-w*aw),n,m,gate);
        put(b.at(a+w*aw),n,m,gate);
        put(b.at(e+w*ew),n,m,gate+.014f);
        put(b.at(e-w*ew),n,m,gate+.014f);
        quad(k,k+1,k+2,k+3);
    }
    void crest(Basis b,float k,float gate){
        for(float sign:{-1.f,1.f}){
            float s=k*sign;
            for(int row=0;row<5;row++){
                float a=float(row);
                for(int j=0;j<=7;j++)for(int i=0;i<3;i++){
                    float t=j/7.f,q=float(i-1);
                    float x=.006f+t*(.098f-.012f*a);
                    float y=.001f+.006f*std::sin(t*3.14159f)-.019f*t*t+.003f*(1-std::abs(q))-.0006f*a;
                    float z=-.006f*a+t*(.034f-.0065f*a)+.004f*std::sin(3.14159f*t)+q*(.004f+.003f*std::sin(t*3.14159f))*(1-.92f*t);
                    V n=unit({.22f*sign*t,1,.54f*q});
                    unsigned idx=put(b.at({x*s,y*k,z*k}),b.dir(n),Emblem,gate+.003f*a,i*.5f,t);
                    if(i && j)quad(idx-4,idx-1,idx,idx-3);
                }
            }
            band(b,{0,.004f,-.008f*k},{s*.015f,.004f,-.043f*k},.01f*k,0,Emblem,gate);
        }
        oval(b,{0,.003f,0},{.013f*k,.006f*k,.022f*k},Emblem,gate,8);
        band(b,{0,.008f,.015f*k},{.026f*k,.009f,.011f*k},.008f*k,0,Emblem,gate);
    }
    void helm(Basis b){
        float old=fit;fit=1;
        auto base=verts.size();
        // Closed crown and occipital shell. The faceplate follows the cheek and chin contours.
        loft(b,Shell,.792f,.947f,{{-.138f,.048f,.07f,-.049f},{-.12f,.078f,.089f,-.064f},
          {-.092f,.095f,.108f,-.078f},{-.054f,.109f,.121f,-.086f},{-.002f,.115f,.13f,-.084f},
          {.045f,.115f,.133f,-.085f},{.073f,.11f,.129f,-.087f},{.098f,.099f,.116f,-.087f},
          {.12f,.083f,.098f,-.085f},{.138f,.057f,.072f,-.085f},{.147f,.031f,.04f,-.085f},{.15f,.002f,.003f,-.085f}},56);
        auto plate=[](float x,float z,float lift){
            float a=std::abs(x),t=std::clamp((-z-.056f)*11.8f,0.f,1.f);
            float width=.114f-.056f*t*t;
            float f=std::min(a/width,1.f);
            float y=.066f-.014f*t-.012f*std::abs(z+.033f)*9-.116f*(.25f*f+.24f*f*f+.51f*f*f*f*f);
            return V{x,y+lift,z};
        };
        auto surface=[&](auto fn,int nx,int ny,Finish mat,float gate){
            for(int j=0;j<=ny;j++)for(int i=0;i<=nx;i++){
                float u=float(i)/nx,v=float(j)/ny;
                V cp=fn(u,v),du=fn(std::min(u+.004f,1.f),v)-fn(std::max(0.f,u-.004f),v);
                V dv=fn(u,std::min(v+.004f,1.f))-fn(u,std::max(0.f,v-.004f));
                V normal=unit(cross(dv,du)*100000.f,{0,1,0});
                if(normal.y<0)normal=normal*(-1);
                auto k=put(b.at(cp),b.dir(normal),mat,gate+.017f*v,u,v);
                if(i && j)quad(k-nx-2,k-1,k,k-nx-1);
            }
        };
        surface([&](float u,float v){
            float z=-.142f+.185f*v;
            float t=std::clamp((-z-.056f)*11.8f,0.f,1.f);
            return plate((2*u-1)*(.114f-.056f*t*t),z,0);
        },56,24,Mask,.914f);
        for(float s:{-1.f,1.f}){
            // Compound lenses, wedge-shaped eye sockets, milled brow bevel and fluted cheek plates.
            for(int layer=0;layer<2;layer++){
                surface([&](float u,float v){
                    float x=.011f+.072f*u;
                    float z=-.007f+.026f*std::pow(u,1.46f);
                    float h=.0102f*std::pow(std::max(0.f,4*u*(1-u)),.76f);
                    return plate(x*s,z+(v*2-1)*(h+(layer?.0007f:.0054f)),layer?.005f:.003f);
                },18,4,layer?Eye:Black,layer?.956f:.932f);
            }
            surface([&](float u,float v){
                float x=.113f*u;
                float z=.004f+.040f*u+.008f*std::sin(u*2.78f);
                return plate(x*s,z+v*(.016f+.005f*std::sin(u*3.14f)),.006f+.006f*std::sin(v*3.14159f)+.014f*u);
            },28,5,Gold,.91f);
            surface([&](float u,float v){
                float x=.105f-.017f*v+.009f*(1-.95f*v)*u;
                float z=.05f-.069f*v+.009f*u;
                return plate(s*x,z,.016f+.006f*(1-v));
            },5,12,Gold,.918f);
            surface([&](float u,float v){
                float x=.051f+.048f*v+.012f*u;
                float z=-.119f+.079f*v+.014f*u;
                return plate(s*x,z,.002f+.005f*std::sin(u*3.14159f));
            },4,12,Shell,.929f);
            for(int i=0;i<3;i++)surface([&](float u,float v){
                float x=.072f+.026f*u-.004f*i;
                float z=-.067f-.011f*i+.024f*u+.005f*v;
                return plate(s*x,z,.007f);
            },9,2,Black,.945f);
            surface([&](float u,float v){
                return plate(s*(.003f+.0016f*v+.047f*u),-.131f+.024f*u*u,.003f);
            },12,2,Shell,.94f);
            oval(b,{.107f*s,-.09f,-.024f},{.009f,.041f,.051f},Mask,.89f,16);
            for(int j=0;j<2;j++)band(b,{.115f*s,-.043f,.006f-.012f*j},{.107f*s,-.148f,.048f-.012f*j},.0015f,.001f,Black,.89f,{s,0,0});
        }
        for(size_t i=base;i<verts.size();++i){
            auto& v=verts[i];V q=v.p-b.o;
            v.spare[0]=dot(q,b.x);
            v.spare[1]=dot(q,b.y)>-.025f?dot(q,b.z):1.f;
        }
        fit=old;
    }
    // Interpolated rings span the whole bent limb. At a joint both segments share the same row.
    unsigned crotch[17]{}, sockets[2][24]{};
    void prepareOpenings(Basis pelvis){
        crotch[0]=0;crotch[16]=32;
        for(int j=1;j<16;j++){
            float t=j/16.f,a=t*3.14159265f;
            V p=pelvis.at({0,-.132f*fit*std::cos(a),-.147f*std::sin(a)});
            crotch[j]=put(p,pelvis.dir({0,-std::cos(a),-std::sin(a)}),Navy,.358f+.038f*std::sin(a),.5f,t*.2f);
        }
        for(int side=0;side<2;side++){
            int c=side?48:16,k=0;
            auto index=[](int i,int j){return unsigned(j*65+i);};
            for(int i=-3;i<3;i++)sockets[side][k++]=index(c+i,29);
            for(int j=29;j<35;j++)sockets[side][k++]=index(c+3,j);
            for(int i=3;i>-3;i--)sockets[side][k++]=index(c+i,35);
            for(int j=35;j>29;j--)sockets[side][k++]=index(c-3,j);
        }
    }
    void seam(unsigned start,int n,bool leg,float sign,V axis,float radius){
        unsigned rows[9][48]{};
        const int side=sign>0;
        for(int i=0;i<n;i++){
            rows[0][i]=start+i;
            if(leg){
                int k=side?(i+48-20)%48:(i+48-44)%48;
                rows[8][i]=k<=32?(side?(32+k)%64:k):crotch[side?k-32:48-k];
            }
        }
        if(!leg){
            // Fixed correspondence keeps the armpit from changing sides during a swing.
            int offset=side?9:21,dir=-1;
            for(int i=0;i<n;i++)rows[8][i]=sockets[side][(offset+i*dir+n)%n];
        }
        for(int j=1;j<8;j++)for(int i=0;i<n;i++){
            const auto &a=verts[rows[0][i]],&b=verts[rows[8][i]];
            float t=j*.125f,u=1-t;
            float d=length(b.p-a.p);
            V n0=unit(a.normal-axis*dot(a.normal,axis),a.normal);
            V c1=a.p+axis*(d*.35f)+n0*(leg?.012f:.011f);
            V c2=b.p+(leg?V{0,0,0}:b.normal*.023f);
            if(leg){
                V edge=unit(b.p-a.p,axis);
                c2=b.p-unit(axis+edge,edge)*(.31f*d)+b.normal*.013f;
            }
            V q=a.p*(u*u*u)+c1*(3*t*u*u)+c2*(3*t*t*u)+b.p*(t*t*t);
            if(!leg){
                float outer=.5f+.5f*sign*std::sin((i/float(n)-.5f)*6.2831853f);
                q=q+axis*(.094f*std::sin(t*3.14159265f)*outer*outer);
            }
            auto id=put(q,unit(mix(a.normal,b.normal,t),n0),Navy,a.gate*u+b.gate*t,a.u,a.v+.12f*t);
            verts[id].spare[0]=leg?1.f:9.f;
            rows[j][i]=id;
        }
        for(int j=0;j<8;j++)for(int i=0;i<n;i++){
            int k=(i+1)%n;
            quad(rows[j][i],rows[j+1][i],rows[j+1][k],rows[j][k]);
            if(j){
                auto& v=verts[rows[j][i]];
                V dx=verts[rows[j][k]].p-verts[rows[j][(i+n-1)%n]].p;
                V dy=verts[rows[j+1][i]].p-verts[rows[j-1][i]].p;
                V nn=unit(cross(dy,dx),v.normal);
                if(dot(nn,v.normal)<0)nn=nn*(-1);
                v.normal=unit(mix(v.normal,nn,.64f));
            }
        }
    }
    void sleeve(V a,V joint,V end,V right,float sign,bool leg){
        V upper=unit(a-joint),lower=unit(joint-end);
        float L=length(a-joint),D=length(joint-end);
        V common=unit(upper+lower,upper);
        auto along=[&](V axis){
            V lateral=right-axis*dot(axis,right);
            V fallback=unit(cross(axis,common),{0,1,0});
            if(dot(lateral,fallback)<0)fallback=fallback*(-1);
            return unit(lateral+fallback*std::max(0.f,.18f-length(lateral)),right);
        };
        V across=along(common);
        constexpr int ny=32;int nx=leg?48:24;
        V grid[ny+1][49];
        auto bell=[](float x){return std::exp(-x*x);};
        for(int j=0;j<=ny;j++){
            float t=(j-16)/16.f,u=std::abs(t),a1=std::min(1.f,u*3.4f);
            float w=a1*a1*(3-2*a1);
            V axis=t>=0?upper:lower;
            V direction=unit(mix(common,axis,w));
            V center=joint+axis*(t*(t>=0?L:D));
            Basis frame=axes(center,direction,across);
            float rx,ry;
            if(leg){
                rx=t<0?.048f+.027f*(1-u)+.019f*bell((u-.34f)/.29f):.073f+.032f*t+.018f*bell((t-.63f)/.35f);
                ry=rx*(1.13f+.068f*bell((u-.55f)/.4f));
            }else{
                rx=t<0?.039f+.025f*(1-u)+.014f*bell((u-.32f)/.25f):.061f+.027f*t+.012f*bell((u-.66f)/.27f);
                ry=rx*(1.08f+.1f*bell((t-.56f)/.26f));
            }
            rx*=leg?.912f:.9f;ry*=leg?.909f:.887f;
            for(int i=0;i<=nx;i++){
                float theta=6.2831853f*(i/float(nx)-.5f);
                float x=std::sin(theta),y=std::cos(theta);
                float bulge=leg?.013f*bell(t/.14f)-.009f*bell((t+.4f)/.25f):-.011f*bell(t/.18f)+.009f*bell((t-.54f)/.25f);
                float wrinkle=1+.029f*bell(t/.17f)*std::cos(87*t+2*y);
                if(j<=13){
                    float fold=(leg?.055f:.061f)*bell((u-.854f)/.16f)*std::sin(93*u+.7f*x);
                    float flare=.005f+.005f*bell((u-.2f)/.13f);
                    float top=(leg?.036f:.013f)*std::pow(j/13.f,5.f)*y;
                    grid[j][i]=frame.at({fit*(rx+flare)*x*(1+fold),fit*((ry+flare)*y*(1+fold)+bulge),top});
                }else grid[j][i]=frame.at({fit*rx*x*wrinkle,fit*(ry*y*wrinkle+bulge),0});
            }
        }
        unsigned lastRow=0;
        for(int part=0;part<2;part++){
            int start=part?13:0,stop=part?(leg?26:27):13;
            for(int j=start;j<=stop;j++)for(int i=0;i<=nx;i++){
                float t=j/16.f-1,u=i/float(nx);
                V dx=grid[j][i==nx?1:i+1]-grid[j][i?i-1:nx-1];
                V dy=grid[std::min(j+1,ny)][i]-grid[std::max(j-1,0)][i];
                float gate=leg?.562f-.205f*t:.388f-.206f*t;
                auto k=put(grid[j][i],cross(dy,dx),part?Navy:Red,gate,sign<0?1-u:u,part?j/float(ny):j/13.f);
                verts[k].spare[0]=part?1.f:(leg?2.f:3.f);
                if(i==0 && j==stop)lastRow=k;
                if(i && j>start){
                    unsigned q=i==nx?k-nx:k;
                    quad(k-nx-2,k-1,q,q-nx-1);
                }
            }
        }
        seam(lastRow,nx,leg,sign,upper,1);
    }
    unsigned wristRow=0;int wristOffset=0,wristDir=1;
    void glove(const Side& h,float s,Basis b){
        V palmDir=unit(h.knuckle-h.wrist,unit(h.wrist-h.elbow,b.z*(-1)));
        V span=h.digits?h.finger[1][0]-h.finger[4][0]:b.y;
        if(length(cross(palmDir,span))<.012f)span=b.z;
        Basis hand=axes(h.wrist,palmDir,span);
        float d=std::clamp(length(h.knuckle-h.wrist),.068f,.101f);
        float half=h.digits?std::clamp(length(span)*.59f,.035f,.048f):.043f;
        V inner=hand.y*(s<0?-1.f:1.f);
        if(h.digits && dot(inner,h.finger[0][1]-h.wrist)<0)inner=inner*(-1);
        float best=1e6f;
        for(int turn:{-1,1})for(int k=0;k<24;k++){
            float err=0;
            for(int i=0;i<24;i+=3){
                float a=(i/24.f-.5f)*6.2831853f;
                auto delta=hand.at({.04f*std::sin(a),.034f*std::cos(a),0})-verts[wristRow+((k+turn*i+24)%24)].p;
                err+=dot(delta,delta);
            }
            if(err<best){best=err;wristOffset=k;wristDir=turn;}
        }
        unsigned wrist=unsigned(verts.size());
        for(int j=0;j<=6;j++){
            float t=j/6.f;
            for(int i=0;i<24;i++){
                float a=(i/24.f-.5f)*6.2831853f;
                float x=std::sin(a),y=std::cos(a);
                V q=hand.at({x*(half*(.88f+.12f*t)+.004f*std::sin(t*3.14159f)),y*(.033f-.011f*t),d*t-.009f*x*x*t});
                if(j==0)q=verts[wristRow+((wristOffset+wristDir*i+24)%24)].p;
                unsigned id=put(q,hand.dir({x,y*1.6f,0}),Red,.574f+.054f*t,i/24.f,t);
                if(j){
                    unsigned k=i==23?id-23:id+1;
                    quad(id-24,id,k,k-24);
                }
            }
        }
        unsigned cap=put(hand.at({0,0,d+.006f}),hand.z,Red,.627f);
        for(int j=0;j<24;j++)tris.push_back({cap,wrist+144+j,wrist+144+(j+1)%24});
        for(int f=0;f<5;f++){
            part=10+f;float lengthScale=f==4?.78f:f==2?1.f:.92f;
            V seg[5];
            if(h.digits){
                auto& src=h.finger[f];
                seg[1]=src[0];seg[2]=src[1];seg[3]=src[2];
                seg[4]=seg[3]+unit(seg[3]-seg[2],palmDir)*((f?.018f:.021f)*lengthScale);
            }else if(f){
                seg[1]=hand.at({(2.5f-f)*.021f,0,d-(f==4?.009f:0)});
                seg[2]=seg[1]+(palmDir*.034f+inner*.011f)*lengthScale;
                seg[3]=seg[2]+(palmDir*.016f+inner*.02f)*lengthScale;
                seg[4]=seg[3]+(inner*.018f-palmDir*.003f)*lengthScale;
            }else{
                seg[1]=hand.at({.023f,0,.025f})+inner*.01f;
                seg[2]=seg[1]+hand.x*.023f+inner*.017f+hand.z*.022f;
                seg[3]=seg[2]+hand.z*.032f+inner*.014f;
                seg[4]=seg[3]+hand.z*.019f+inner*.008f-hand.x*.007f;
            }
            seg[0]=mix(seg[1],h.wrist,f?.26f:.58f);
            V transverse=hand.x;
            float r=(f==0?.015f:f==4?.0103f:.0119f);
            for(int j=0;j<=10;j++){
                float t=j==10?4.f:j*.4f;
                int k=std::min(3,int(t));float u=t-k;
                V q=mix(seg[k],seg[k+1],u);
                V dir=unit(mix(seg[k+1]-seg[std::max(k-1,0)],seg[std::min(4,k+2)]-seg[k],u),palmDir);
                Basis frame=axes(q,dir,transverse);transverse=frame.x;
                float w=r*(1.08f-.082f*t+.063f*std::cos(t*6.283f));
                if(j==9)w*=.82f;
                if(j==10)w=.00015f;
                for(int i=0;i<10;i++){
                    float a=i*.62831853f;
                    V n=frame.x*std::cos(a)+frame.y*std::sin(a);
                    auto id=put(q+n*w,n+dir*(j==10?4.f:j==9?.6f:0),Red,.601f+.016f*t,i*.1f,t*.25f);
                    if(j){unsigned e=i==9?id-9:id+1;quad(id-10,id,e,e-10);}
                }
            }
        }
    }
    void limb(const Side& h,float s,Basis b){
        V right=b.x;
        sleeve(h.thigh,h.knee,h.ankle,right,s,true);
        part=3;wristRow=unsigned(verts.size());sleeve(h.shoulder,h.elbow,h.wrist,right,s,false);
        part=4;V toe=h.toe-h.ankle;
        Basis calf=axes(h.ankle,h.knee-h.ankle,right);
        loft(calf,Red,.779f,.73f,{{-.045f,.055f,.064f},{.018f,.059f,.066f},{.032f,.057f,.067f}},20);
        V fy=unit(toe+calf.z*(.31f*length(toe)),b.y);
        Basis foot=axes(h.ankle,unit(cross(right,fy),calf.z),right);
        float ext=std::clamp(length(toe)*.512f,.08f,.118f);
        auto first=verts.size();
        loft(foot,Red,.81f,.741f,{{-.064f,.067f,ext+.072f,ext-.007f},{-.048f,.07f,ext+.073f,ext-.004f},
            {-.024f,.069f,ext+.068f,ext-.006f},{-.006f,.064f,ext+.042f,ext-.016f},{.025f,.062f,.097f,.023f},{.064f,.059f,.065f}},22);
        for(size_t i=first;i<verts.size();i++)verts[i].spare[0]=7;
        loft(foot,Black,.817f,.81f,{{-.084f,.062f,ext+.069f,ext-.006f},{-.076f,.069f,ext+.076f,ext-.006f},{-.062f,.068f,ext+.074f,ext-.006f}},22);
        part=5;glove(h,s,b);
        part=6;shoulder(h,b,s);
    }
    void shoulder(const Side& h,Basis b,float s){

        for(int j=0;j<=8;j++)for(int i=0;i<=26;i++){
            float a=(i-13)*.118f,q=.119f*j/8.f;
            V dir=b.x*(s*std::cos(a))+b.y*std::sin(a);
            float z=.093f-.157f*q-3.8f*q*q;
            auto idx=put(h.shoulder-b.x*(.027f*s)+dir*(q+.003f)+b.z*z+b.y*.023f,unit(b.z+dir*(q*8)),Gold,.159f+.72f*q,i/26.f,j/8.f);
            verts[idx].spare[0]=8;
            if(i && j)quad(idx-28,idx-1,idx,idx-27);
        }
        // Three staggered rows of individually curved chevrons around the deltoid.
        for(int row=0;row<3;row++)for(int j=-4;j<=4;j++){
            float a=.337f*(j+.44f*(row%2)),r=float(row);
            V side=b.x*(s*std::cos(a))+b.y*std::sin(a);
            V lateral=unit(cross(side,b.z));
            float span=1-.125f*std::abs(std::sin(a));
            auto leaf=[&](float u,float v){
                float t=2*u-1;
                float q=-.012f+.038f*r+.111f*v*span;
                float w=(.024f+.007f*r)*(.89f+.27f*std::sin(v*3.141592f))*std::min(1.f,(1.018f-v)*3.2f);
                float ridge=.006f*(1-std::abs(t))+.002f*(1-t*t)+.0013f*std::cos(t*9.42f);
                float height=.104f-.0052f*r-.105f*q-3.44f*q*q+ridge;
                return h.shoulder-b.x*(.028f*s)+side*(q+ridge)+b.z*height+lateral*(t*w)+b.y*(.024f+.013f*v);
            };
            constexpr int nx=6,ny=8;
            for(int y=0;y<=ny;++y)for(int x=0;x<=nx;++x){
                float u=x/float(nx),v=y/float(ny);
                V a1=leaf(u+.01f,v)-leaf(u-.01f,v),b1=leaf(u,v+.01f)-leaf(u,v-.01f);
                auto k=put(leaf(u,v),cross(a1,b1)*100000.f,Gold,.144f+r*.042f+.048f*v,u,v);
                verts[k].spare[0]=4;
                if(x && y)quad(k-nx-2,k-1,k,k-nx-1);
            }
        }
    }
    void mantle(Basis b,V flow,float time,float torso,const Pose& pose){
        constexpr int nx=36,ny=32;
        V grid[ny+1][nx+1];
        const float speed=std::min(1.f,length(flow)/28.f);
        V down=unit(b.z*(-1)-b.y*.15f+V{0,0,-.24f}+flow*(speed/std::max(length(flow),.01f)*.74f));
        V back=unit(b.y*(-1)-b.z*dot(b.y*(-1),b.z));
        for(int y=0;y<=ny;++y){
            float v=float(y)/ny,w=.222f+.185f*std::pow(v,.78f);
            for(int x=0;x<=nx;++x){
                float u=float(x)/nx,t=2*u-1;
                if(pose.sim){
                    float tx=u*12,ty=v*16;
                    int ix=std::min(11,int(tx)),iy=std::min(15,int(ty));
                    auto row=[&](int j){return mix(pose.cloth[j][ix],pose.cloth[j][ix+1],tx-ix);};
                    V cp=mix(row(iy),row(iy+1),ty-iy);
                    float edge=std::abs(t);
                    cp=cp+b.x*(.034f*t*v*v)+back*(.025f*v*edge);
                    float folds=std::sin(36*u+v*1.9f+v*.65f*std::sin(time*3-6*v))*(.009f+.024f*v);
                    grid[y][x]=pose.pelvis+cp+back*(folds*std::min(1.f,v*9));
                    continue;
                }
                float flute=std::sin(38*u+2*v+v*std::sin(5*time-8*v))*(.019f+.028f*v);
                float wave=std::sin(9*v-4*time+2*t)*v*v*(.044f+.122f*speed);
                V p=b.at({t*w,-.134f-.071f*(1-t*t),torso+.071f-.038f*t*t});
                V q=p+down*(v*(1.42f-.054f*t*t))+back*(flute+wave+.158f*v)+b.x*(v*v*.055f*std::sin(3*time-6*v));
                float clearance=.152f*fit+.066f*std::sin(v*3.14159f);
                if(v>.22f)for(const auto& leg:pose.side){
                    auto around=[&](V start,V end,float radius){
                        V dir=end-start;
                        float t=std::clamp(dot(q-start,dir)/std::max(dot(dir,dir),1e-5f),0.f,1.f);
                        V a=start+dir*t;
                        V delta=q-a;
                        float r2=radius*radius-dot(delta,b.x)*dot(delta,b.x)-dot(delta,b.z)*dot(delta,b.z);
                        if(r2>0)clearance=std::max(clearance,dot(a-b.o,back)+std::sqrt(r2));
                    };
                    around(leg.thigh,leg.knee,.158f*fit);
                    around(leg.knee,leg.ankle,.143f*fit);
                    around(leg.ankle,leg.toe,.145f*fit);
                }
                q=q+back*std::max(0.f,clearance-dot(q-b.o,back));
                float attach=std::max(0.f,1-v*7);
                V anchor=b.at({t*.221f,-.087f-.013f*(1-t*t),torso+.059f-.016f*t*t});
                grid[y][x]=mix(q,anchor,attach*attach);
            }
        }
        for(int y=0;y<=ny;++y)for(int x=0;x<=nx;++x){
            float u=float(x)/nx,v=float(y)/ny;
            V dx=grid[y][std::min(x+1,nx)]-grid[y][std::max(x-1,0)];
            V dy=grid[std::min(y+1,ny)][x]-grid[std::max(y-1,0)][x];
            unsigned k=put(grid[y][x],cross(dy,dx),Cape,.23f+.59f*v+.04f*std::abs(2*u-1),u,v);
            if(x && y)quad(k-nx-2,k-1,k,k-nx-1);
        }
    }
    bool build(const Pose& p){
        part=0;region.clear();verts.clear();tris.clear();verts.reserve(maxV);tris.reserve(maxT);fit=p.scale;
        const Side &l=p.side[0],&r=p.side[1];
        V shoulders=(l.shoulder+r.shoulder)*.5f;
        Basis b=axes(p.pelvis,shoulders-p.pelvis,r.shoulder-l.shoulder);
        float h=length(shoulders-p.pelvis);
        if(!(h>.28f && h<.81f))return false;
        // A single continuous torso with a central sternum, obliques and rib cage.
        constexpr int nx=64,ny=40;
        V skin[ny+1][nx+1];
        auto bell=[](float v){return std::exp(-v*v);};
        V flex{};
        if(p.curved){
            V d=p.spine-b.o;
            flex=(d-b.z*dot(d,b.z)+b.y*.034f)*.77f;
        }
        V hips=unit(r.thigh-l.thigh,b.x);
        if(dot(hips,b.x)<.45f)hips=b.x;
        auto frame=[&](float z){
            float t=std::clamp((z-.06f)*1.46f,0.f,1.f);
            float u=std::clamp(z,0.f,1.f);
            return axes(b.at({0,0,h*z})+flex*(4*u*(1-u)),b.z,mix(hips,b.x,t*t*(3-2*t)));
        };
        float width=std::clamp(length(r.shoulder-l.shoulder)/.416f,.935f,1.048f);
        auto torso=[&](float angle,float z){
            float x=std::sin(angle),y=std::cos(angle);
            float pec=bell((z-.807f)/.159f),hip=bell((z+.018f)/.197f);
            float rx=.147f+.082f*bell((z-.9f)/.337f)+.04f*hip;
            float ry=.1f+.046f*bell((z-.765f)/.32f)+.031f*hip;
            if(z>.97f){rx-=.135f*(z-.97f)/.19f;ry-=.042f*(z-.97f)/.19f;}
            if(z<-.094f){rx+=.59f*(z+.094f);ry+=.396f*(z+.094f);}
            float split=1-.37f*bell(x/.082f);
            float dy=.020f*pec*bell((std::abs(x)-.39f)/.48f)*split;
            dy-=.006f*bell((z-.632f+.065f*x*x)/.03f)*bell(x/.71f);
            dy+=.025f*bell((z-.4f)/.239f)*bell((std::abs(x)-.277f)/.291f)*(.81f+.19f*std::cos((z-.29f)*47))*split;
            dy+=.009f*bell((z-.48f-.19f*std::abs(x))/.052f)*bell((std::abs(x)-.69f)/.15f);
            return frame(z).at({rx*x*fit*width,(ry*y+dy*std::max(y,0.f))*fit,0});
        };
        for(int j=0;j<=ny;j++)for(int i=0;i<=nx;i++)
            skin[j][i]=torso((i/float(nx)-.5f)*6.2831853f,j/float(ny)*1.144f+.016f);
        for(int j=0;j<=ny;j++)for(int i=0;i<=nx;i++){
            V dx=skin[j][i==nx?1:i+1]-skin[j][i?i-1:nx-1];
            V dy=skin[std::min(j+1,ny)][i]-skin[std::max(j-1,0)][i];
            V cp=skin[j][i];
            float gate=.015f+.62f*length(cp-b.at({0,.19f,h*.815f}));
            unsigned k=put(cp,cross(dy,dx),Navy,gate,i/float(nx),.2f+.8f*j/float(ny));
            verts[k].spare[0]=5;
            bool socket=j>29 && j<=35 && ((i>13 && i<=19)||(i>45 && i<=51));
            if(i && j && !socket){
                unsigned q=i==nx?k-nx:k;
                quad(k-nx-2,k-1,q,q-nx-1);
            }
        }
        prepareOpenings(frame(.016f));
        unsigned neckCenter=put(frame(1.16f).o,b.z,Navy,.29f);
        for(int i=0;i<nx;i++)tris.push_back({neckCenter,unsigned(ny*(nx+1)+i),unsigned(ny*(nx+1)+(i+1)%nx)});
        Basis chest=frame(.823f);
        crest(chest.moved({0,.160f*fit,0}),1.00f,.009f);
        Basis waist=frame(.09f);
        auto first=verts.size();
        loft(waist,Gold,.352f,.32f,{{-.032f,.188f*width,.146f},{-.029f,.192f*width,.148f},
            {-.022f,.19f*width,.147f},{.023f,.184f*width,.142f},{.027f,.186f*width,.144f},{.032f,.18f*width,.139f}},40);
        for(size_t i=first;i<verts.size();++i)verts[i].spare[0]=6;
        oval(waist,{0,.149f*fit,0},{.068f,.012f,.032f},Mask,.32f,20);
        crest(waist.moved({0,.164f*fit,.002f}),.61f,.312f);
        V axis=unit(p.head-shoulders,b.z);
        Basis neck=axes(shoulders,axis,b.x);
        float nl=length(p.head-shoulders);
        float savedFit=fit;fit*=.86f;
        loft(neck,Black,.65f,.842f,{{0,.086f,.088f},{nl*.40f,.081f,.083f},{nl*.68f,.073f,.076f},{nl*.86f,.062f,.064f},{nl,.052f,.055f}},32);
        for(int y=0;y<=10;y++)for(int i=0;i<=44;i++){
            float u=i/44.f,t=y*.1f,a=(u-.5f)*6.2831853f;
            float x=std::sin(a),c=std::cos(a);
            float v=std::min(1.f,std::abs(x)*4);
            float h=.11f-.039f*(1-v)*(1-v)*std::max(c,0.f);
            float w=.103f+.043f*(1-t)*(1-t);
            auto k=put(neck.at({w*x*fit,(w+.004f)*c*fit,.019f+(h-.019f)*t}),
                neck.dir({x,c,.24f*(1-t)}),Red,.644f+.145f*t,u,t);
            verts[k].spare[0]=10;
            if(y && i)quad(k-46,k-1,k,k-45);
        }
        fit=savedFit;
        V eyes=(l.eye+r.eye)*.5f,er=unit(r.eye-l.eye,b.x);
        V face=unit(eyes-p.head,b.y),eu=unit(cross(er,face),b.z);
        if(dot(eu,b.z)<0)eu=eu*(-1);
        eu=unit(eu+face*.46f,b.z);
        Basis head=axes(eyes,eu,er);
        size_t helmetBase=verts.size();
        part=1;helm(head);
        for(size_t i=helmetBase;i<verts.size();i++){
            V q=verts[i].p-eyes;
            float z=dot(q,head.z);
            float taper=.825f-.095f*std::clamp(-z/.14f,0.f,1.f);
            verts[i].p=head.at({dot(q,head.x)*taper,dot(q,head.y)*.862f,z*.888f-.004f});
        }
        part=2;limb(l,-1,b);part=2;limb(r,1,b);part=8;
        if(p.cape)mantle(b,p.wind,p.clock,h,p);
        return !tris.empty() && tris.size()<=maxT && verts.size()<=maxV;
    }
};
} // namespace aegis
