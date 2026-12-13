#pragma once
#include <algorithm>
#include <cstdint>
#include <vi_stance/profile.hpp>

namespace fit {
using vi_stance::Profile;
using U=uint64_t;
enum Row { Axle, Height, Camber, Offset, Width, Diameter, Air, Save, Undo, Stock, Count };
enum Pair { Both, Front, Rear };
struct Control {
    const char* name;
    int Profile::*front;
    int Profile::*rear;
    int step,lo,hi;
};
inline constexpr Control settings[]={
    {"Ride height",&Profile::front_height_mm,&Profile::rear_height_mm,2,-200,200},
    {"Camber",&Profile::front_camber_tenths,&Profile::rear_camber_tenths,1,-150,150},
    {"Wheel offset",&Profile::front_track_width_mm,&Profile::rear_track_width_mm,2,-200,200},
    {"Wheel width",&Profile::front_wheel_width_percent,&Profile::rear_wheel_width_percent,1,75,150},
    {"Diameter",&Profile::front_wheel_diameter_percent,&Profile::rear_wheel_diameter_percent,1,75,120},
};
struct Command {
    U token=0;
    int row=0,axle=0,dir=0;
};
inline Profile edit(Profile p,Profile saved,Command c){
    if(c.row==Undo)return saved;
    if(c.row==Stock)return {};
    if(c.row==Air)p.park_drop_mm=c.dir?std::clamp(p.park_drop_mm+5*c.dir,0,80):0;
    if(c.row>=Height && c.row<=Diameter){
        auto& s=settings[c.row-Height];
        auto adjust=[&](int Profile::*f){
            p.*f=c.dir?std::clamp(p.*f+c.dir*s.step,s.lo,s.hi):Profile{}.*f;
        };
        if(c.axle!=Rear)adjust(s.front);
        if(c.axle!=Front)adjust(s.rear);
    }
    return p;
}
struct Suspension {
    U stopped=0,last=0;
    int drop=0;
    Profile target(Profile p,float speed,U now){
        if(speed>=.55f)stopped=0;
        else if(speed<.2f && !stopped)stopped=now;
        int goal=stopped&&now-stopped>=1800?p.park_drop_mm:0;
        if(!p.park_drop_mm)drop=0;
        if(now-last>=40){
            last=now;
            drop+=std::clamp(goal-drop,-8,4);
        }
        p.front_height_mm=std::max(-200,p.front_height_mm-drop);
        p.rear_height_mm=std::max(-200,p.rear_height_mm-drop);
        p.park_drop_mm=0;
        return p;
    }
};
struct View {
    U token{};
    Profile profile{};
    std::string plate;
    const char* note="Take the driver's seat in a four-wheel car.";
    bool ready{},dirty{};
    int drop{};
};
}
