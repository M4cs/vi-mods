#include "dash.h"
#include "controller.h"
#include <windows.h>
#include <vise_game.hpp>
#include <imgui.h>
#include <mutex>
#include <string>
#include <filesystem>
#include <cstdio>
#include "navigation_host.h"
#include "banner.h"
namespace director_host {bool exclusive=false;}
extern "C" __declspec(dllexport) unsigned ViFrameHostV1(){return 1;}
namespace coast {
using namespace vise::natives;
using Handle=vise::NativeHandle;
static vise::game::NativeInvoker game;
static U image;
static bool transmission,powertrain,customization;
static std::mutex guard;
static Sample latest;
// Optional snapshot for ScooterPreview. The caller never invokes game natives.
extern "C" __declspec(dllexport) bool ViDriveV1(U* model,U* ride,bool* parked){
    std::lock_guard lock(guard);
    if(!model||!ride||!parked||!latest.time||GetTickCount64()-latest.time>350)return false;
    *model=latest.model;
    *ride=latest.ride;
    *parked=latest.face!=Hidden && !latest.firstPerson && !latest.cinema && !latest.phone && !latest.queue &&
        latest.speed>=0 && latest.speed<0.25f;
    return true;
}
static Grip grip;
static Alerts alerts;
static Handle current;
static U serial;
template <size_t N> bool matches(U rva,const unsigned char (&signature)[N]){
    unsigned char tmp[N]{};
    return ReadProcessMemory(GetCurrentProcess(),(void*)(image+rva),tmp,N,nullptr) &&
            !memcmp(tmp,signature,N);
}
void configure(HMODULE module,U base){
    image=base;
    // The handles, powertrain and transmission lookups below are specific to Scarlett 1.0.2.1.
    transmission=matches(0xd35050,{0x56,0x48,0x83,0xec,0x20,0xe8,0x76,0x22,0x70,0xff}) &&
              matches(0x5056860,{0x89,0xc8,0x25,0x00,0x00,0x3e,0x00,0x3d,0x00,0x00,0x04,0x00}) &&
              matches(0x24e58a0,{0x8b,0x81,0xd4,0x00,0x00,0x00});
    customization=matches(0x4e68150,{0x89,0xc8,0x25,0x00,0x00,0x3e,0x00,0x3d,0x00,0x00,0x04,0x00});
    powertrain=matches(0x50572a0,{0x89,0xc8,0x25,0x00,0x00,0x3e,0x00});
}
// Same game-thread getters used by the vehicle natives. No object pointers are
// retained between ticks. Cross-check gear count with the public native.
template<class T> T field(U address,size_t pos){
    return *reinterpret_cast<const T*>(address+pos);
}
static void readBox(Handle v,int count,Sample* s){
    if(!transmission||count<1||count>18)return;
    __try {
        using Resolve=U(*)(Handle*);
        using Component=U(*)(uint32_t);
        const U car=Resolve(image+0xd35050)(&v);
        if(!car)return;
        auto id=field<uint32_t>(car,0x9c);
        const U trans=Component(image+0x5056860)(id);
        if(!trans || field<int>(trans,0xe4)!=count)return;
        const U box=trans+0x10;
        s->gear=selectedGear(field<int>(box,0xc4),field<int>(box,0xe8),field<int>(box,0xe4),count);
        if(powertrain){
            const U drive=Component(image+0x50572a0)(id);
            if(drive){
                s->nos=nitrous(field<float>(drive,0xa4),field<float>(drive,0xa8));
                s->spraying=s->nos>=0 && field<uint8_t>(drive,0xac)==1;
            }
            if(drive && field<int>(drive,0xec)>0 && field<int>(drive,0xec)<=8){
                const U engine=field<U>(drive,0xf0);
                if(engine){
                    float top=field<float>(engine,0x70)*9.5492966f;
                    if(top>2200 && top<23000)s->limit=top;
                }
            }
        }
    } __except(EXCEPTION_EXECUTE_HANDLER){transmission=false;}
}
struct Fitted {
    U ride=0,time=0;
    uint32_t kit=0,count=0;
    uint32_t parts[1024]{};
};
static Fitted installed;
// The DLL boundary only exposes copied numbers, never game pointers.
extern "C" __declspec(dllexport) uint32_t ViPartsV1(U ride,uint32_t* kit,uint32_t* parts,uint32_t capacity){
    std::lock_guard lock(guard);
    if(!ride||!parts||!kit||installed.ride!=ride||latest.ride!=ride||GetTickCount64()-installed.time>1600||
       !installed.count||installed.count>capacity)return 0;
    *kit=installed.kit;
    std::copy_n(installed.parts,installed.count,parts);
    return installed.count;
}
static bool fitted(Handle v,Fitted* out){
    if(!transmission||!customization)return false;
    __try{
        using Resolve=U(*)(Handle*);
        using Component=U(*)(uint32_t);
        auto car=Resolve(image+0xd35050)(&v);
        if(!car)return false;
        auto component=Component(image+0x4e68150)(field<uint32_t>(car,0x9c));
        if(!component)return false;
        out->kit=field<uint32_t>(component,0x2e0);
        auto size=field<uint32_t>(component,0x304);
        auto array=field<U>(component,0x308);
        if(!out->kit||!array||!size||size>1024)return false;
        for(uint32_t i=0;i<size;i++){
            auto item=field<U>(array,i*8);
            if(!item)return false;
            out->parts[i]=field<uint32_t>(item,0x20);
        }
        out->count=size;
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){customization=false;return false;}
}
static uint32_t swatch(Handle v,uint32_t slot){
    auto item=game.try_call<uint32_t>(VEHICLE::_GET_CURRENT_MOD_ITEM_IN_SLOT_ON_VEHICLE,v,slot).value_or(0);
    int r=-1,g=-1,b=-1;
    if(item&&item!=0xffffffff&&game.try_call<bool>(VEHICLE::_GET_PURCHASABLE_PAINT_RGB,item,&r,&g,&b).value_or(false)
        &&unsigned(r)<256&&unsigned(g)<256&&unsigned(b)<256)return (r<<16)|(g<<8)|b;
    return 0xffffffff;
}
static void appearance(Handle v,Sample& s){
    static uint32_t primary,secondary;
    static U last,ride;
    if(ride!=s.ride||s.time-last>=1000){
        ride=s.ride;last=s.time;
        primary=swatch(v,0xfdb508cb);
        secondary=swatch(v,0x96853611);
        Fitted data{};
        if(fitted(v,&data)){data.time=s.time;data.ride=s.ride;}
        std::lock_guard lock(guard);
        installed=data;
    }
    s.primary=primary;s.secondary=secondary;
}
static Sample sample(){
    Sample s{};
    s.time=GetTickCount64();
    auto ped=game.call<Handle>(PLAYER::PLAYER_PED_ID);
    if(!ped.valid() || !game.call<bool>(PED::IS_PED_SITTING_IN_ANY_VEHICLE,ped) ||
         game.call<bool>(PED::IS_PED_ON_FOOT,ped))return s;
    auto v=game.call<Handle>(PED::GET_VEHICLE_PED_IS_USING,ped,false);
    if(!v.valid() || game.call<Handle>(VEHICLE::GET_PED_IN_VEHICLE_SEAT,v,-1)!=ped)return s;
    s.model=game.call<U>(ENTITY::GET_ENTITY_MODEL,v);
    if(!s.model)return s;
    static U lastModel;
    static Face face;
    if(current!=v || lastModel!=s.model){
        current=v; lastModel=s.model; grip={}; ++serial;
        face=identify(s.model,game.call<bool>(VEHICLE::IS_THIS_MODEL_A_BIKE,s.model),
             game.call<bool>(VEHICLE::IS_THIS_MODEL_A_CAR,s.model)||
             game.call<bool>(VEHICLE::IS_THIS_MODEL_A_QUADBIKE,s.model));
        char line[144]; std::snprintf(line,sizeof line,"ViCore vehicle %016llX / %s",s.model,face==Hidden?"excluded":names[face]);
        game.host().log(VISE_LOG_INFO,line);
    }
    if(face==Hidden)return s;
    s.ride=serial;
    appearance(v,s);
    static PauseClock clock;
    auto timer=game.try_call<int>(MISC::GET_GAME_TIMER);
    s.cinema=game.call<bool>(ANIMSCENE::_IS_CUTSCENE_PLAYING)||(timer&&clock.paused(*timer,s.time));
    // Include phone interactions in the additional task category on Scarlett.
    s.phone=game.call<bool>(PED::IS_PED_RUNNING_MOBILE_PHONE_TASK,ped,true)||
            game.call<bool>(MOBILE::_IS_PED_MOBILE_PHONE_ACTIVE,ped);
    s.queue=!game.try_call<bool>(HUD::_IS_UI_MESSAGE_QUEUE_EMPTY).value_or(true);
    auto mode=game.try_call<int>(MOBILE::_GET_PLAYER_MOBILE_PHONE_MODE,ped);
    alerts.observe(s,mode?&*mode:nullptr);
    s.speed=game.try_call<float>(ENTITY::GET_ENTITY_SPEED,v).value_or(-1);
    if(!(s.speed>=0 && s.speed<300))return s;
    s.face=face;
    if(s.speed<0.25f)s.firstPerson=game.try_call<bool>(CAMERA::_IS_IN_FULL_FIRST_PERSON_MODE).value_or(true);
#ifndef VI_TEST
    if(!GetModuleHandleW(L"Coastline.dll"))return s;
#endif
    s.forward=game.call<vise::Vec3>(ENTITY::GET_ENTITY_SPEED_VECTOR,v,true).y;
    s.rpm=game.try_call<float>(VEHICLE::GET_VEHICLE_ENVEFF_SCALE,v).value_or(-1);
    if(!(s.rpm>=0 && s.rpm<30000))s.rpm=-1;
    readBox(v,game.call<int>(VEHICLE::_GET_NUM_AVAILABLE_VEHICLE_GEARS,v),&s);
    s.health=game.try_call<float>(VEHICLE::GET_VEHICLE_ENGINE_HEALTH,v).value_or(-1);
    float cap=-1,level=-1;
    if(game.invoke_void(VEHICLE::_GET_VEHICLE_PETROL_CAPACITY_AND_LEVEL,v,&cap,&level))s.fuel=tank(level,cap);
    auto burst=game.try_call<bool>(VEHICLE::_IS_VEHICLE_ANY_TYRE_BURST,v);
    s.popped=burst.value_or(false);
    if(!burst)for(int wheel=0;wheel<8 && !s.popped;++wheel)
        s.popped=game.call<bool>(VEHICLE::IS_VEHICLE_TYRE_BURST,v,wheel,false);
    s.slip=grip.update(s,game.call<bool>(VEHICLE::IS_VEHICLE_IN_BURNOUT,v),
                       game.call<bool>(VEHICLE::IS_VEHICLE_ON_ALL_WHEELS,v));
    return s;
}
using FitTick=bool(*)(U,U,U,U,float,bool);
static std::atomic<nav::Frame> fitFrame{},directorFrame{};
static std::atomic<bool> otherMenu{};
static void VISE_CALL tick(void*,double){
    using Director=void(*)(const vise_host_api_v1*,bool);
    static Director director=nullptr;
    static U nextDirector=0;
    if(!director&&GetTickCount64()>=nextDirector){
        nextDirector=GetTickCount64()+1200;
        if(auto mod=GetModuleHandleW(L"Director.dll")){
            auto screen=reinterpret_cast<nav::Frame>(GetProcAddress(mod,"DirectorFrameV1"));
            auto run=reinterpret_cast<Director>(GetProcAddress(mod,"DirectorTickV1"));
            if(screen&&run){
                director=run;directorFrame.store(screen);
                game.host().log(VISE_LOG_INFO,"Director camera and recorder connected");
            }
        }
    }
    if(director&&navApi)director(navApi,otherMenu.load());
    static FitTick fitTick=nullptr;
    static U nextFit=0;
    if(!fitTick&&GetTickCount64()>=nextFit){
        nextFit=GetTickCount64()+1500;
        if(auto mod=GetModuleHandleW(L"Fitment.dll")){
            auto frame=reinterpret_cast<nav::Frame>(GetProcAddress(mod,"FitmentFrameV1"));
            auto callback=reinterpret_cast<FitTick>(GetProcAddress(mod,"FitmentTickV1"));
            if(frame&&callback){fitTick=callback;fitFrame.store(frame);}
        }
    }
    static U retry=0;
    if(!navigationTick&&GetTickCount64()>=retry&&navApi){
        retry=GetTickCount64()+3000;
        connectNavigation(navApi);
    }
    if(navigationTick)navigationTick(navApi);
    if(padUntil.load()>GetTickCount64()){
        static constexpr uint32_t actions[]={
            action("INPUT_PHONE"),action("INPUT_CELLPHONE_UP"),action("INPUT_CELLPHONE_DOWN"),
            action("INPUT_CELLPHONE_LEFT"),action("INPUT_CELLPHONE_RIGHT"),action("INPUT_CELLPHONE_CANCEL"),
            action("INPUT_CELLPHONE_SELECT"),action("INPUT_FRONTEND_UP"),action("INPUT_FRONTEND_DOWN"),
            action("INPUT_FRONTEND_LEFT"),action("INPUT_FRONTEND_RIGHT"),action("INPUT_FRONTEND_ACCEPT"),
            action("INPUT_FRONTEND_CANCEL"),action("INPUT_GAME_MENU_LEFT"),action("INPUT_GAME_MENU_RIGHT"),
            action("INPUT_GAME_MENU_UP"),action("INPUT_GAME_MENU_DOWN"),action("INPUT_GAME_MENU_ACCEPT"),
            action("INPUT_GAME_MENU_CANCEL"),action("INPUT_SPRINT"),action("INPUT_JUMP"),
            action("INPUT_VEH_HANDBRAKE"),action("INPUT_VEH_HEADLIGHT"),action("INPUT_VEH_RADIO_WHEEL"),
            action("INPUT_VEH_CIN_CAM"),action("INPUT_MELEE_ATTACK_LIGHT"),action("INPUT_MELEE_ATTACK_HEAVY")
        };
        for(int group:{0,2})for(auto hash:actions)
            game.invoke_void(PAD::DISABLE_CONTROL_ACTION,group,hash,true);
    }
#ifndef VI_TEST
    if(!GetModuleHandleW(L"Coastline.dll")&&!GetModuleHandleW(L"ScooterPreview.dll")&&!fitTick)return;
#endif
    auto s=sample();
    if(fitTick){
        bool car=s.ride && s.face!=Hidden && s.face!=Moto;
        auto h=car?current:Handle{};
        if(fitTick(h.lo,h.hi,s.model,car?s.ride:0,s.speed,s.cinema||s.phone)&&car)
            game.invoke_void(PHYSICS::ACTIVATE_PHYSICS,h);
    }
    static Spool spool;
    s.boost=spool.update(s);
    if(!s.ride){current={};alerts={};}
    std::lock_guard lock(guard);
    latest=s;
}
vise_status_t VISE_CALL start(const vise_host_api_v1* host,vise_plugin_info_v1* info){
    vise::Host api(host);
    if(auto r=vise::fill_info(info,"ViCore","1.2.0","ViCore");r!=VISE_OK)return r;
    navApi=host;
    game.bind(api);
    api.log(VISE_LOG_INFO,transmission?"ViCore gearbox profile ready":"ViCore direction fallback");
    vise_handle_t h{};
    return api.register_tick(tick,nullptr,&h);
}
using Dashboard=bool(*)(ImGuiContext*,ImGuiMemAllocFunc,ImGuiMemFreeFunc,void*,const Sample*,unsigned,U,bool*);
void draw(){
    static Dashboard dash=nullptr;
    static U retry=0;
    U now=GetTickCount64();
    if(!dash&&now>=retry){
        retry=now+1000;
        if(auto mod=GetModuleHandleW(L"Coastline.dll"))
            dash=reinterpret_cast<Dashboard>(GetProcAddress(mod,"CoastlineDrawV1"));
    }
    director_host::exclusive=false;
    if(auto frame=directorFrame.load()){
        auto canvas=navCanvas(otherMenu.load(),0);
        if(frame(&canvas)){director_host::exclusive=true;return;}
    }
    bool busy=false,watch=false;
    if(dash){
        Sample snapshot;
        {std::lock_guard lock(guard);snapshot=latest;}
        ImGuiMemAllocFunc alloc;ImGuiMemFreeFunc release;void* context;
        ImGui::GetAllocatorFunctions(&alloc,&release,&context);
        busy=dash(ImGui::GetCurrentContext(),alloc,release,context,&snapshot,sizeof(snapshot),banner::watch.until,&watch);
        if(busy)padUntil.store(now+145);
    }
    banner::watch.requested=watch;
    bool route=renderNavigation(busy);
    if(auto frame=fitFrame.load()){
        static bool menu=false;
        auto c=navCanvas(busy||route,menu&&!busy&&!route?readController(now):0);
        menu=frame(&c);
        if(menu)padUntil.store(now+145);
        busy|=menu;
    }
    otherMenu.store(busy||route);
}
}
