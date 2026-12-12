#pragma once
#include "route.h"
namespace nav {
struct Options {
    int enabled=1,tint=0,size=100,opacity=92,offset=0,glow=65,hover=1,halo=1,look=100,smooth=12,missions=1;
};
inline C rgb(int r,int g,int b){return C(r)|(C(g)<<8)|(C(b)<<16);}
inline C blend(C a,C b,float t){
    auto ch=[&](int n){float v=float((a>>n)&255);return int(v+(float((b>>n)&255)-v)*unit(t)+.5f);};
    return rgb(ch(0),ch(8),ch(16));
}
inline C alpha(C c,float a){return (c&0xffffff)|(C(unit(a)*255+.5f)<<24);}
struct Palette{const char* name;C base,edge;};
inline const Palette looks[]={
    {"Lagoon",rgb(25,228,205),rgb(39,146,247)},
    {"Sunset",rgb(255,111,169),rgb(160,92,255)},
    {"Amber",rgb(255,195,74),rgb(255,84,58)},
    {"Ice",rgb(218,249,255),rgb(118,176,226)},
    {"Orchid",rgb(198,146,255),rgb(88,127,255)},
    {"Lime",rgb(194,252,94),rgb(26,203,151)}
};
struct Projected {P point;float depth;};
struct Face {int i,j,l;C a,b,c;float depth;};
inline void hologram(const Canvas& api,const Options& cfg,P center,float scale,float angle,float roll,float fade,float time){
    float k=scale*cfg.size*.01f;
    float intensity=fade*cfg.opacity*.01f,bloom=cfg.glow*.01f;
    float tick=cfg.hover?sinf(time*2.2f):0;
    C base=looks[cfg.tint].base,blue=looks[cfg.tint].edge;
    C frost=blend(base,0xffffff,.82f),dark=blend(blue,rgb(6,15,33),.71f);
    auto A=[&](C c,float a){return alpha(c,a*intensity);};
    auto line=[&](P a,P b,float width,C c,float t){
        api.line(a,b,std::max(.55f,k*width),A(c,t));
    };
    float cs=cosf(angle),sn=sinf(angle);
    // Local X points right, Y is forward, Z is height above the projection plane.
    auto project=[&](float x,float y,float z){
        float h=z+roll*x+2.1f*tick;
        float u=x*cs+y*sn,v=y*cs-x*sn;
        float depth=.775f*v-.632f*h;
        float f=340.f/(340.f+depth);
        return Projected{center+P{u,-.632f*v-.775f*h}*(k*f),depth};
    };
    if(cfg.halo){
        auto ellipse=[&](float t,float r){return center+P{cosf(t)*r,32+sinf(t)*r*.21f}*k;};
        for(int i=0;i<68;i++){
            float a=i*2*pi/68,b=(i+1)*2*pi/68;
            auto p=ellipse(a,29),q=ellipse(b,29);
            api.triangle(center+P{0,32}*k,p,q,A(base,.22f*bloom),A(base,0),A(base,0));
            float shine=powf(fabsf(cosf(a-.3f)),9);
            line(p,q,.95f,base,.12f+shine*.53f);
        }
    }
    // Bevelled, folded dart. The raised center ridge catches light as it turns.
    Projected v[]={project(0,57,4),project(36,-32,3),project(0,-13,5),project(-36,-32,3),
        project(0,57,-2),project(36,-32,-4),project(0,-13,-1),project(-36,-32,-4),project(0,3,15)};
    for(int i=0;i<4;i++){
        auto p=v[i].point,q=v[(i+1)%4].point;
        line(p,q,4.6f,rgb(4,10,24),.36f);
        for(int w:{15,10,6,3})line(p,q,float(w),base,(w>7?.045f:.105f)*bloom);
    }
    Face faces[12];int total=0;
    auto face=[&](int i,int j,int l,C a,C b,C c){
        faces[total++]={i,j,l,a,b,c,(v[i].depth+v[j].depth+v[l].depth)/3};
    };
    for(int i=0;i<4;i++){
        int j=(i+1)%4;
        auto p=v[i].point,q=v[j].point;
        auto d=v[i+4].point-p,edge=q-p;
        if(edge.x*d.y-edge.y*d.x>=0)continue;
        face(i,j,j+4,A(blue,.86f),A(base,.68f),A(dark,.91f));
        face(i,j+4,i+4,A(blue,.86f),A(dark,.91f),A(dark,.94f));
    }
    float light=.5f+.42f*cosf(angle+.58f);
    C bright=blend(base,0xffffff,.4f);
    face(0,1,8,A(frost,.98f),A(blue,.84f),A(blend(base,blue,light*.84f),.77f));
    face(0,8,3,A(frost,.98f),A(blend(base,bright,light),.92f),A(base,.74f));
    face(1,2,8,A(base,.77f),A(dark,.86f),A(blue,.85f));
    face(2,3,8,A(blue,.87f),A(base,.88f),A(blend(base,blue,.38f),.84f));
    std::sort(faces,faces+total,[](auto& a,auto& b){return a.depth>b.depth;});
    for(int j=0;j<total;j++){
        auto f=faces[j];
        P a=v[f.i].point,b=v[f.j].point,c=v[f.l].point;
        api.triangle(a,b,c,f.a,f.b,f.c);
        if(f.i>=4||f.j>=4&&f.j!=8||f.l>=4&&f.l!=8)continue;
        P tri[]={a,b,c,a};
        float gap=std::max(2.4f,3.25f*k);
        float lo=std::min({a.y,b.y,c.y}),hi=std::max({a.y,b.y,c.y});
        for(float y=ceilf(lo/gap)*gap;y<hi;y+=gap){
            float xs[3]{};int n=0;
            for(int u=0;u<3;u++){
                P p=tri[u],q=tri[u+1];
                if((p.y>y)!=(q.y>y))xs[n++]=p.x+(q.x-p.x)*(y-p.y)/(q.y-p.y);
            }
            if(n==2){
                float sweep=cfg.hover?unit(1-fabsf((y-center.y)/k+50-std::fmod(time*.34f,1.f)*100)/7.f):0;
                line({xs[0],y},{xs[1],y},.7f,frost,.115f+.33f*sweep*bloom);
            }
        }
    }
    for(int i=0;i<4;i++){
        int j=(i+1)%4;
        P edge=v[j].point-v[i].point,d=v[i+4].point-v[i].point;
        if(edge.x*d.y-edge.y*d.x<0)line(v[i+4].point,v[j+4].point,1.2f,blue,.95f);
        line(v[i].point,v[j].point,1.35f,i==1||i==2?base:frost,.97f);
    }
    line(v[0].point,v[8].point,1.55f,frost,.95f);
    line(v[8].point,v[2].point,.9f,base,.9f);
    line(v[3].point,v[8].point,.8f,frost,.43f);
    line(v[1].point,v[8].point,.8f,frost,.25f);
}
}
