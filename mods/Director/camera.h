#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <cstdint>

namespace director {
struct Point {
    float x=0,y=0,z=0;
    Point operator+(Point b)const{return {x+b.x,y+b.y,z+b.z};}
    Point operator-(Point b)const{return {x-b.x,y-b.y,z-b.z};}
    Point operator*(float k)const{return {x*k,y*k,z*k};}
    float norm()const{return std::sqrt(x*x+y*y+z*z);}
};
constexpr float pi=3.14159265f;
inline float wrap(float a){return std::remainder(a,2*pi);}
inline Point spin(Point p,float angle){
    float c=std::cos(angle),s=std::sin(angle);
    return {p.x*c-p.y*s,p.y*c+p.x*s,p.z};
}
inline Point direction(Point r){
    return spin({0,std::cos(r.x),std::sin(r.x)},r.z);
}
inline Point aim(Point d,float roll=0){
    return {std::atan2(d.z,std::hypot(d.x,d.y)),roll,std::atan2(-d.x,d.y)};
}
struct Pose {
    Point p{},r{};
    float fov=52;
    bool valid()const{
        return std::isfinite(p.norm())&&p.norm()<100000&&std::isfinite(r.norm())&&r.norm()<100&&fov>=1&&fov<=130;
    }
};
struct Target {
    Point p{};
    float yaw=0;
    Pose local(Pose s)const{
        s.p=spin(s.p-p,-yaw);s.r.z=wrap(s.r.z-yaw);return s;
    }
    Pose world(Pose s)const{
        s.p=p+spin(s.p,yaw);s.r.z=wrap(s.r.z+yaw);return s;
    }
};
enum Mode {Free,Chase,Roller,Orbit,Drone,Tripod,Modes};
constexpr const char* modes[]={"Free camera","Chase","Roller","Orbit","Drone","Track subject"};
inline Pose preset(int m,float angle=0){
    Point offset;
    float lens=48;
    switch(m){
        case Roller:offset={-4.8f,3.5f,-.12f};lens=43;break;
        case Orbit:offset=spin({0,-6.3f,1.2f},angle);break;
        case Drone:offset={8,-10,15};lens=53;break;
        default:offset={0,-7.4f,1.7f};lens=52;
    }
    return {offset,aim(offset*-1),lens};
}
inline Pose mix(Pose a,Pose b,float f){
    return {a.p+(b.p-a.p)*f,
        {std::lerp(a.r.x,b.r.x,f),std::lerp(a.r.y,b.r.y,f),wrap(a.r.z+wrap(b.r.z-a.r.z)*f)},
        std::lerp(a.fov,b.fov,f)};
}
struct Key {float time; Pose shot;};
struct Sequence {
    std::vector<Key> keys;
    float cursor=0;
    bool playing=false;
    void go(float t){playing=false;cursor=std::clamp(t,0.f,30.f);}
    void erase(){
        std::erase_if(keys,[&](const Key& k){return std::abs(k.time-cursor)<.05f;});
    }
    bool add(Pose shot){
        if(!shot.valid()||shot.p.norm()>90)return false;
        erase();
        if(keys.size()>=64)return false;
        auto it=std::lower_bound(keys.begin(),keys.end(),cursor,[](const Key& k,float t){return k.time<t;});
        keys.insert(it,{cursor,shot});playing=false;return true;
    }
    Pose sample()const{
        if(keys.empty())return {};
        auto next=std::upper_bound(keys.begin(),keys.end(),cursor,[](float t,const Key& k){return t<k.time;});
        if(next==keys.begin())return next->shot;
        auto prev=next-1;
        if(next==keys.end())return prev->shot;
        float t=(cursor-prev->time)/(next->time-prev->time);
        // Preserve the timing between keys, including through the yaw seam.
        auto pose=mix(prev->shot,next->shot,t);
        // For two inward-facing exterior shots, follow the arc around the
        // subject. A straight chord can cut directly through the cabin.
        auto& a=prev->shot;auto& b=next->shot;
        float ra=std::hypot(a.p.x,a.p.y),rb=std::hypot(b.p.x,b.p.y);
        float ya=std::atan2(a.p.x,-a.p.y),yb=std::atan2(b.p.x,-b.p.y);
        if(ra>2.4f&&rb>2.4f&&std::abs(wrap(a.r.z-ya))<.45f&&std::abs(wrap(b.r.z-yb))<.45f){
            float yaw=ya+wrap(yb-ya)*t;
            pose.p=spin({0,-std::lerp(ra,rb,t),pose.p.z},yaw);
            pose.r.z=wrap(yaw+std::lerp(wrap(a.r.z-ya),wrap(b.r.z-yb),t));
        }
        return pose;
    }
    bool toggle(){
        if(keys.size()<2)return false;
        if(cursor>=keys.back().time||cursor<keys.front().time)cursor=keys.front().time;
        playing=!playing;return true;
    }
    void advance(float dt){
        if(playing){
            cursor=std::min(keys.back().time,cursor+dt);
            if(cursor>=keys.back().time)playing=false;
        }
    }
};
struct Move {
    float side=0,forward=0,rise=0,pan=0,tilt=0,roll=0,zoom=0;
    bool any()const{return side||forward||rise||pan||tilt||roll||zoom;}
};
struct Rig {
    Pose pose{},desired{};
    Target previous{};
    bool tracking=false;
    int mode=Free;
    bool path=false;
    Sequence seq;
    void begin(Pose view){
        pose=desired=view;mode=Free;path=false;tracking=false;seq.go(0);
    }
    void select(int m,Target t){
        mode=m;path=false;seq.playing=false;previous=t;tracking=true;
        desired=m==Free||m==Tripod?pose:preset(m);
        if(m==Orbit){
            Point offset=t.local(pose).p;
            desired=preset(Orbit,std::atan2(offset.x,-offset.y));
        }
    }
    void update(Target t,Move d,float dt,float pace){
        // Smooth the dolly in the moving subject frame so it does not trail
        // farther behind the car as its speed increases.
        if(tracking&&!path&&mode!=Free&&mode!=Tripod)pose=t.world(previous.local(pose));
        previous=t;tracking=true;
        if(d.any()&&path){
            path=false;seq.playing=false;mode=Chase;desired=t.local(pose);
        }
        if(path&&!seq.keys.empty()){
            seq.advance(dt);pose=t.world(seq.sample());return;
        }
        if(mode==Orbit)desired.p=spin(desired.p,dt*.36f);
        float speed=dt*pace;
        if((mode==Orbit||mode==Tripod)&&(d.pan||d.tilt)){
            if(mode==Orbit){desired=t.world(desired);}
            mode=Free;
        }
        auto& a=desired.r;
        a.z=wrap(a.z-d.pan*dt*1.35f);
        a.x=std::clamp(a.x+d.tilt*dt*1.05f,-1.545f,1.545f);
        a.y=std::clamp(a.y+d.roll*dt*.62f,-.8f,.8f);
        desired.fov=std::clamp(desired.fov+d.zoom*dt*32,14.f,105.f);
        desired.p=desired.p+(spin({1,0,0},a.z)*d.side+direction(a)*d.forward+Point{0,0,d.rise})*speed;
        if(mode==Orbit||mode==Tripod)a=aim((mode==Orbit?Point{}:t.p)-desired.p,a.y);
        Pose to=mode==Free||mode==Tripod?desired:t.world(desired);
        pose=mix(pose,to,1-std::exp(-dt*(mode==Free?14.f:10.f)));
    }
};
}
