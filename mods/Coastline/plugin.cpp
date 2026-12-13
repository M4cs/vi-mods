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
extern "C" __declspec(dllexport) unsigned CoastlineFrameHostV1(){return 1;}
namespace coast {
using namespace vise::natives;
using Handle=vise::NativeHandle;
static vise::game::NativeInvoker game;
static U image;
static bool transmission,powertrain;
static std::wstring ini;
static Settings opt;
static std::mutex guard;
static Sample latest;
// Optional snapshot for ScooterPreview. The caller never invokes game natives.
extern "C" __declspec(dllexport) bool CoastlineDriveV1(U* model,U* ride,bool* parked){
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
struct Option { const wchar_t* name; int Settings::*field; int lo, hi, step=1; };
static const Option options[]={
    {L"Enabled",&Settings::enabled,0,1},{L"Style",&Settings::style,0,6},
    {L"Metric",&Settings::km,0,1},{L"Corner",&Settings::corner,0,3},
    {L"OffsetX",&Settings::offsetX,-1600,1600,2},{L"OffsetY",&Settings::offsetY,-1000,1000,2},
    {L"Scale",&Settings::size,70,150,5},{L"Opacity",&Settings::opacity,40,100,5},
    {L"Backdrop",&Settings::backdrop,0,50,5},
    {L"AutoHide",&Settings::hide,0,1},{L"LowFuel",&Settings::reserve,5,25,5},
    {L"FunctionKey",&Settings::key,1,12}
};
template <size_t N> bool matches(U rva,const unsigned char (&signature)[N]){
    unsigned char tmp[N]{};
    return ReadProcessMemory(GetCurrentProcess(),(void*)(image+rva),tmp,N,nullptr) &&
            !memcmp(tmp,signature,N);
}
void configure(HMODULE module,U base){
    image=base;
    wchar_t file[32768]{};
    GetModuleFileNameW(module,file,32768);
    ini=std::filesystem::path(file).replace_extension(L".ini").wstring();
    for(const auto& o:options)
        opt.*o.field=std::clamp(int(GetPrivateProfileIntW(L"Dashboard",o.name,opt.*o.field,ini.c_str())),o.lo,o.hi);
    // The handles, powertrain and transmission lookups below are specific to Scarlett 1.0.2.1.
    transmission=matches(0xd35050,{0x56,0x48,0x83,0xec,0x20,0xe8,0x76,0x22,0x70,0xff}) &&
              matches(0x5056860,{0x89,0xc8,0x25,0x00,0x00,0x3e,0x00,0x3d,0x00,0x00,0x04,0x00}) &&
              matches(0x24e58a0,{0x8b,0x81,0xd4,0x00,0x00,0x00});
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
        char line[144]; std::snprintf(line,sizeof line,"Coastline vehicle %016llX / %s",s.model,face==Hidden?"excluded":names[face]);
        game.host().log(VISE_LOG_INFO,line);
    }
    if(face==Hidden)return s;
    s.ride=serial;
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
static void VISE_CALL tick(void*,double){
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
    auto s=sample();
    if(!s.ride){current={};alerts={};}
    std::lock_guard lock(guard);
    latest=s;
}
vise_status_t VISE_CALL start(const vise_host_api_v1* host,vise_plugin_info_v1* info){
    vise::Host api(host);
    if(auto r=vise::fill_info(info,"Coastline","1.3.2","Coastline");r!=VISE_OK)return r;
    navApi=host;
    game.bind(api);
    api.log(VISE_LOG_INFO,transmission?"Coastline gearbox profile ready":"Coastline direction fallback");
    vise_handle_t h{};
    return api.register_tick(tick,nullptr,&h);
}
static bool open=false,demo=false,saved=true;
static int row=0;
static void keys(){
    static bool prev[256]{};
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    const bool focus=pid==GetCurrentProcessId();
    auto hit=[&](int key){
        bool down=(GetAsyncKeyState(key)&0x8000)!=0;
        bool edge=down&&!prev[key]&&focus;
        prev[key]=down; return edge;
    };
    const bool toggle=hit(VK_F1+opt.key-1), up=hit(VK_PRIOR)||hit(VK_NUMPAD8),
        down=hit(VK_NEXT)||hit(VK_NUMPAD2),prevKey=hit(VK_HOME)||hit(VK_NUMPAD4),
        next=hit(VK_END)||hit(VK_NUMPAD6);
    if(toggle)open=!open;
    if(!focus)open=false;
    static Repeat repeat;
    if(!open){demo=false;repeat={};return;}
    auto now=GetTickCount64();
    padUntil.store(now+140);
    unsigned pad=repeat.edges(readController(now),now);
    if(pad&Cancel){open=demo=false;repeat={};return;}
    row=(row+12+int(down||(pad&Down))-int(up||(pad&Up)))%12;
    int dir=(next||(pad&(Accept|Right)))?1:(prevKey||(pad&Left))?-1:0;
    if(!dir)return;
    if(row==11){demo=!demo;return;}
    const auto& o=options[row];
    auto& value=opt.*o.field;
    if(row==4||row==5){
        auto& io=ImGui::GetIO();
        float w=io.DisplaySize.x,h=io.DisplaySize.y,scale=std::min(w/1600.f,h/1000.f);
        if(scale<=0)return;
        Settings orig=opt;
        orig.offsetX=orig.offsetY=0;
        auto anchor=placement(orig,w,h,scale);
        auto here=placement(opt,w,h,scale);
        float offset=row==4?here.x-anchor.x:here.y-anchor.y;
        static U lastMove=0,beginMove=0;
        static int lastAxis=-1,lastDir=0;
        if(now-lastMove>500||lastAxis!=row||lastDir!=dir)beginMove=now;
        lastAxis=row;lastMove=now;lastDir=dir;
        int step=now-beginMove>1600?12:now-beginMove>750?6:o.step;
        value=(pad&Accept)?0:int(std::round(offset/scale))+dir*step;
        auto there=placement(opt,w,h,scale);
        value=int(std::round((row==4?there.x-anchor.x:there.y-anchor.y)/scale));
        value=std::clamp(value,o.lo,o.hi);
    }else value+=dir*o.step;
    if(row==3){
        opt.offsetX=opt.offsetY=0;
        for(int i:{4,5})WritePrivateProfileStringW(L"Dashboard",options[i].name,L"0",ini.c_str());
    }
    if(value>o.hi)value=o.lo;
    if(value<o.lo)value=o.hi;
    saved=WritePrivateProfileStringW(L"Dashboard",o.name,std::to_wstring(value).c_str(),ini.c_str())!=0;
}
void draw(){
    keys();
    U now=GetTickCount64();
    auto& io=ImGui::GetIO();
    float w=io.DisplaySize.x,h=io.DisplaySize.y;
    if(w<160 || h<100)return;
    renderNavigation(open);
    float scale=std::min(w/1600.f,h/1000.f);
    Sample s;
    {std::lock_guard lock(guard);s=latest;}
    static Visibility visibility;
    banner::watch.requested=opt.enabled&&opt.hide&&!s.cinema&&s.face!=Hidden&&now-s.time<450;
    U bannerUntil=banner::watch.until;
    bool live=visibility.visible(s,opt,now,bannerUntil);
    static float alpha=0,rpm=-1;
    static U ride=0;
    if(ride!=s.ride || !live){alpha=0;rpm=s.rpm;ride=s.ride;}
    if(live){
        alpha=std::min(1.f,alpha+io.DeltaTime*6);
        if(s.rpm<0 || rpm<0)rpm=s.rpm;
        else rpm+=(s.rpm-rpm)*(1-std::exp(-io.DeltaTime*18));
        s.rpm=rpm;
    }
    const char* status=demo?"Lamp test":!opt.enabled?"Disabled":!s.time||now-s.time>450?"Waiting for game":
        s.face==Hidden?"Waiting for driver":s.cinema?"Paused / scene":live?names[s.face]:
        s.phone?"Phone active":s.queue||now<bannerUntil?"Notification":"Resuming";
    bool positioning=open&&!live&&row>=3&&row<=8;
    if(demo||positioning){
        if(s.face==Hidden)s.face=Modern;
        s.speed=30.8f;s.rpm=4620;s.limit=7500;s.gear=4;
        s.health=.45f;s.fuel=.03f;s.slip=true;s.popped=true;
    }
    if(live||((demo||positioning)&&!visibility.blocked(s,opt,now,bannerUntil))){
        if(opt.style)s.face=Face(opt.style);
        float k=scale*opt.size*.01f;
        const auto [x,y]=placement(opt,w,h,scale);
        paint(s,opt,x,y,k,(demo||positioning?1.f:alpha)*opt.opacity*.01f,positioning&&!demo?0:lamps(s,opt.reserve),now*.001);
    }
    if(open){
        auto pos=placement(opt,w,h,scale);
        float mx=pos.x<445*scale?w-432*scale:32*scale;
        menu(opt,row,mx,.05f*h,scale,demo,saved,status);
    }
}
}
