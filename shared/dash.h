#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
namespace coast {
using U=uint64_t;
enum Face { Hidden=-1, Auto, Modern, Sport, Classic, Retro, Utility, Moto };
inline const char* names[]={"Automatic","Modern","Sport","Classic","Retro","Utility","Motorcycle"};
struct Car { U id; std::string_view model,group; };
inline constexpr Car cars[]={
#include "models.inc"
};
inline bool in(std::string_view s,std::string_view items) {
    while (!items.empty()) {
        auto stop=items.find(' ');
        if(items.substr(0,stop)==s)return true;
        if(stop==items.npos)break;
        items.remove_prefix(stop+1);
    }
    return false;
}
inline Face identify(U id,bool bike,bool road) {
    for(auto car:cars) if(car.id==id){
        const auto m=car.model,g=car.group;
        if(in(g,"boats helicopters planes bicycles trailers trains")||in(m,"polmav coastguard lazer valkyrie"))return Hidden;
        if(g=="motorcycles")return Moto;
        // Era is attached to model variants, not the calendar date in a save.
        if(in(m,"buccaneer chino deviant dominator7 dominatorclassic gauntlet5 hermes hustler impaler5 manana phoenix picador slamvan stallion stanier55 tulip vamos emperor yosemite walton reclaimerclassic riataclassic coquette2 mambagt bfinjection4 youga2 journey"))return Classic;
        if(in(m,"blista2 cheetah2 cometretro infernus2 sentinelclassic2 transgressor ruiner tulip2 impaler6 futo penumbraff primo willard stanier rancher rebel hellion meritlx"))return Retro;
        if(in(g,"super sports muscle sports_classics")||in(m,"toros reblagts"))return Sport;
        if(in(g,"pickups offroad emergency commercial industrial service utility vans military variants")||in(m,"mesa granger patriot3"))return Utility;
        return Modern;
    }
    return bike?Moto:road?Modern:Hidden;
}
enum Cluster { Adapt,City,Tuner,Track,GT,Heritage,Digital,Work,Bike,Muscle,Trail,Electric };
inline constexpr const char* clusterNames[]={"Automatic","City","Tuner","Track","Grand touring",
    "Heritage","Digital","Heavy duty","Superbike","Muscle","Off-road","Electric"};
inline Cluster cluster(U id,Face face,bool forced=false){
    if(!forced && id)for(auto car:cars)if(car.id==id){
        auto m=car.model;
        if(car.group=="super")return Track;
        if(in(m,"neon raiden pulsebike"))return Electric;
        if(in(m,"akane chavosxs cypher elegy fr36 futo penumbra penumbraff sentinelclassic2 sugoi sultan vectre blista2"))return Tuner;
        if(car.group=="offroad"||in(m,"caracara4x4 sandkingxt sandking_4dr patriot3 mesa"))return Trail;
        if(car.group=="muscle"&&face!=Classic&&face!=Retro)return Muscle;
        if(in(m,"astron toros reblagts windsor2 paragon growler comet7"))return GT;
        break;
    }
    switch(face){
        case Sport:return GT;
        case Retro:return Digital;
        case Utility:return Work;
        case Classic:return Heritage;
        case Moto:return Bike;
        default:return City;
    }
}
constexpr int unknown=-2;
inline int selectedGear(int engaged,int first,int reverse,int count){
    if(count<1||count>18||first<0||first>=count||engaged<0||engaged>=count)return unknown;
    if(engaged==reverse && reverse<first)return -1;
    return engaged<first ? 0 : engaged-first+1;
}
struct Sample {
    U time=0,model=0,ride=0,quietUntil=0;
    Face face=Hidden;
    float speed=0,forward=0,rpm=-1,limit=0,health=-1,fuel=-1;
    int gear=unknown;
    float boost=0,nos=-1;
    uint32_t primary=0xffffffff,secondary=0xffffffff;
    bool spraying=false;
    bool popped=false,slip=false,phone=false,queue=false,cinema=false,firstPerson=false;
};
inline int velocity(float mps,bool km){return int(std::lround(mps*(km?3.6:2.236936292))); }
inline float tank(float available,float capacity){
    return capacity>0 && std::isfinite(capacity) && available>=0 && available<=capacity*1.02f ?
        std::min(1.f,available/capacity):-1;
}
enum Lamp { Engine=1, Gas=2, Pressure=4, Traction=8 };
inline int lamps(const Sample& s,int reserve){
    return ((s.health>=0 && s.health<=.5f)?Engine:0) |
           ((s.fuel>=0 && s.fuel<=reserve*.01f+1e-6f)?Gas:0) |
           (s.popped?Pressure:0)|(s.slip?Traction:0);
}
struct Grip {
    std::array<float,19> rolling{};
    int gear=unknown;
    U since=0, excess=0, flash=0;
    bool update(const Sample& s,bool burnout,bool grounded){
        if(gear!=s.gear){gear=s.gear;since=s.time;excess=0;}
        bool spinning=false;
        if(grounded && gear>0 && gear<int(rolling.size()) && s.time-since>=430 && s.rpm>1150){
            auto& normal=rolling[gear];
            float mps=s.speed;
            if(normal>0 && s.rpm>std::max(2400.f,normal*mps*1.28f+280.f))spinning=true;
            else if(mps>6 && s.rpm>1450 && std::abs(s.forward)>.9f*mps){
                float ratio=s.rpm/mps;
                if(normal==0 || (ratio>normal*.7f && ratio<normal*1.12f))
                    normal=normal==0?ratio:normal*.92f+.08f*ratio;
            }
        }
        if(!spinning)excess=0;
        else if(!excess)excess=s.time;
        if(burnout || (excess && s.time-excess>=115))flash=s.time+350;
        return s.time<flash;
    }
};
inline float nitrous(float level,float capacity){
    if(!std::isfinite(level)||!std::isfinite(capacity)||capacity<=0||level<0||level>capacity*1.02f)return -1;
    return std::clamp(level/capacity,0.f,1.f);
}
// An illustrative 0-20 psi gauge based on drivetrain load. No game writes.
struct Spool {
    U ride=0,last=0;
    float speed=0,pressure=0;
    int gear=unknown;
    float update(const Sample& s){
        if(!s.ride||ride!=s.ride||s.time-last>500||s.cinema||s.speed<0||s.rpm<0){
            ride=s.ride;last=s.time;gear=s.gear;speed=s.speed;return pressure=0;
        }
        if(s.time==last)return pressure;
        float dt=(s.time-last)*.001f;
        float accel=(s.speed-speed)/dt;
        float rpm=std::clamp(s.rpm/(s.limit>0?s.limit:7500.f),0.f,1.f);
        float load=std::clamp(.09f+accel*.16f+(s.slip?.32f:0)+(s.spraying?.28f:0),0.f,1.f);
        float target=20*load*std::clamp((rpm-.18f)*1.8f,0.f,1.f);
        if(s.gear!=gear)pressure*=.52f;
        if(s.gear==0||s.gear==-1||s.speed<.4f)target=0;
        pressure+=(target-pressure)*(1-std::exp(-dt*(target>pressure?5.f:9.f)));
        last=s.time;speed=s.speed;gear=s.gear;
        return pressure;
    }
};
struct Settings {
    int large=0,boostGauge=1,clusterStyle=0,paintAccent=1,analog=2,speedDial=1,reserveGauge=1;
    int enabled=1,style=Auto,km=0,corner=0,size=100,opacity=100,hide=1,reserve=10,key=3,offsetX=0,offsetY=0,backdrop=30;
};
struct Placement {float x,y;};
inline Placement placement(const Settings& opt,float w,float h,float scale){
    float k=scale*opt.size*.01f;
    float width=opt.large?382.f:216.f,height=opt.large?240.f:118.f;
    float x=opt.corner>=2?30*scale:w-30*scale-width*k;
    float y=opt.corner&1?24*scale:h-24*scale-height*k;
    return {std::clamp(x+opt.offsetX*scale,0.f,std::max(0.f,w-width*k)),
            std::clamp(y+opt.offsetY*scale,0.f,std::max(0.f,h-height*k))};
}
struct PauseClock {
    int stamp=0;
    U changed=0;
    bool paused(int value,U now){
        if(!changed||stamp!=value){changed=now;stamp=value;}
        return now-changed>165;
    }
};
// Remember short events on the script thread, even between two render frames.
struct Alerts {
    U until=0;
    int previous=0;
    bool haveMode=false;
    void observe(Sample& s,const int* mode){
        // A mode may remain selected while the phone is stowed. Only a change
        // buys time for the UI to open or finish its closing animation.
        bool transition=mode&&haveMode&&*mode!=previous;
        if(mode){previous=*mode;haveMode=true;}
        if(s.phone||transition)until=std::max(until,s.time+3000);
        if(s.queue)until=std::max(until,s.time+2000);
        s.quietUntil=until;
    }
};
struct Visibility {
    static bool blocked(const Sample& s,const Settings& opt,U now,U bannerUntil){
        return opt.hide && (s.phone||s.queue||now<s.quietUntil||now<bannerUntil);
    }
    bool visible(const Sample& s,const Settings& opt,U now,U bannerUntil=0)const{
        return opt.enabled && s.face!=Hidden && !s.cinema && now>=s.time && now-s.time<450 &&
            !blocked(s,opt,now,bannerUntil);
    }
};
void fonts();
void bindFonts();
void paint(const Sample&,const Settings&,float x,float y,float scale,float alpha,int lights,double seconds);
void menu(const Settings&,int row,float x,float y,float scale,bool demo,bool saved,const char* status);
}
