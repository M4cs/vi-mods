#pragma once
#include "navigation.h"
#include <algorithm>
#include <cmath>
#include <array>
namespace nav {
constexpr float pi=3.1415926536f;
inline P operator+(P a,P b){return {a.x+b.x,a.y+b.y};}
inline P operator-(P a,P b){return {a.x-b.x,a.y-b.y};}
inline P operator*(P a,float b){return {a.x*b,a.y*b};}
inline float dot(P a,P b){return a.x*b.x+a.y*b.y;}
inline float mag(P a){return sqrtf(dot(a,a));}
inline float unit(float x){return std::clamp(x,0.f,1.f);}
inline float wrap(float x){return std::remainder(x,2*pi);}
inline bool valid(P x){return std::isfinite(x.x)&&std::isfinite(x.y)&&fabsf(x.x)<100000&&fabsf(x.y)<100000;}
struct Fix {uint64_t ms=0;float turn=0;bool valid=false;int slot=-1;};
struct Path {
    std::array<P,96> p{};
    int count=0;
    void add(P v){
        if(count<int(p.size())&&valid(v)&&(!count||mag(v-p[count-1])>.12f))p[count++]=v;
    }
    // Project onto the nearest early segment and trace forward along the road.
    // Camera yaw increases counterclockwise from world +Y, in radians.
    Fix aim(P player,float yaw,float speed,float horizon,bool complete)const{
        if(count<2||!valid(player)||!std::isfinite(yaw)||fabsf(yaw)>32||!std::isfinite(speed))return {};
        float best=1.e10f,travel=0;
        int index=-1;P here{};
        for(int i=0;i<count-1&&travel<175;i++){
            P edge=p[i+1]-p[i];
            float d=mag(edge);
            if(d<.1f)continue;
            P proj=p[i]+edge*unit(dot(player-p[i],edge)/(d*d));
            float score=mag(player-proj)+travel*.024f;
            if(score<best){best=score;here=proj;index=i+1;}
            travel+=d;
        }
        if(index<0||best>85)return {};
        float look=std::clamp((10.f+std::clamp(speed,0.f,75.f)*1.04f)*horizon,6.f,80.f);
        float left=look;
        P target=here;
        for(int i=index;i<count&&left>0;i++){
            P step=p[i]-target;float d=mag(step);
            if(d<.02f)continue;
            target=target+step*std::min(1.f,left/d);
            left-=d;
        }
        if(complete&&left>0&&look-left<4&&mag(player-p[count-1])<7)return {};
        P dir=target-player;
        if(mag(dir)<.65f)return {};
        return {0,wrap(atan2f(dir.x,dir.y)+yaw),true};
    }
};
struct Motion {
    bool locked=false;
    float az=0,opacity=0,bank=0;
    void advance(Fix f,float dt,float duration){
        dt=std::clamp(dt,.0001f,.067f);
        if(f.valid){
            if(!locked){az=f.turn;locked=true;}
            float angle=wrap(f.turn-az);
            // Stay on one side of the 180 degree seam during U-turns.
            if(fabsf(angle)>3.10f&&fabsf(bank)>.025f)angle=copysignf(fabsf(angle),bank);
            az=wrap(az+angle*(1.f-expf(-dt/duration)));
            bank+=(std::clamp(angle,-1.f,1.f)*.16f-bank)*(1-expf(-dt*11));
        }else bank*=expf(-dt*13);
        opacity+=((f.valid?1.f:0.f)-opacity)*(1-expf(-dt*(f.valid?12:17)));
        if(!f.valid&&opacity<.01f){opacity=0;locked=false;}
    }
};
}
