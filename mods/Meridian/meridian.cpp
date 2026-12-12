#include "hologram.h"
#include "controller.h"
#include <vise_game.hpp>
#include <mutex>
#include <filesystem>
#include <cstdio>
#include <string>
namespace nav {
using namespace vise::natives;
using Inv=vise::game::NativeInvoker;
using U=uint64_t;
static std::mutex guard;
static Fix latest;
static Options settings;
static std::atomic<int> active{1},radius{100},useMissions{1};
static HMODULE module;
static std::wstring file;
static int functionKey=4;
static bool saved=true;
struct Item {const wchar_t* key;const char* label;int Options::*field;int low,high,step;};
constexpr Item items[]={
    {L"Enabled","Guidance",&Options::enabled,0,1,1},
    {L"Color","Color",&Options::tint,0,5,1},
    {L"Size","Size",&Options::size,55,180,5},
    {L"Opacity","Opacity",&Options::opacity,32,100,4},
    {L"Position","Vertical offset",&Options::offset,-60,350,5},
    {L"Glow","Glow",&Options::glow,0,100,5},
    {L"Hover","Hover motion",&Options::hover,0,1,1},
    {L"Ring","Projection ring",&Options::halo,0,1,1},
    {L"LookAhead","Look ahead",&Options::look,60,180,10},
    {L"Smoothing","Smoothing",&Options::smooth,4,32,2},
    {L"Missions","Mission routes",&Options::missions,0,1,1}
};
constexpr int rows=int(std::size(items));
static void publish(){
    active=settings.enabled;radius=settings.look;useMissions=settings.missions;
}
static void init(){
    wchar_t name[32768]{};
    if(!module||!GetModuleFileNameW(module,name,32768))return;
    file=std::filesystem::path(name).replace_extension(L".ini").wstring();
    auto read=[](const wchar_t* key,int v){return int(GetPrivateProfileIntW(L"Navigation",key,v,file.c_str()));};
    for(auto& i:items)settings.*i.field=std::clamp(read(i.key,settings.*i.field),i.low,i.high);
    functionKey=std::clamp(read(L"FunctionKey",4),1,12);
    publish();
}
struct Reader {
    int slot=-1,lastTimer=0;
    U nextSearch=0,changed=0;
    static bool shown(Inv& inv,int s){
        return inv.call<bool>(PATH::_HAS_ROUTE_IN_GPS_SLOT,s)&&inv.call<bool>(PATH::_GET_RENDER_ROUTE_IN_GPS_SLOT,s);
    }
    static bool point(Inv& inv,int slot,int number,P& out){
        // Scarlett's getter takes an index by reference and writes one aligned float4.
        alignas(16) int index[4]={number};
        alignas(16) float value[4]={NAN,NAN,NAN,NAN};
        if(!inv.call<bool>(PATH::_GET_POINT_OF_ROUTE_IN_GPS_SLOT,slot,&index[0],&value[0]))return false;
        out={value[0],value[1]};
        return valid(out);
    }
    Fix read(Inv& inv,U now){
        if(!active.load())return {};
        auto ped=inv.call<vise::NativeHandle>(PLAYER::PLAYER_PED_ID);
        if(!ped.valid())return {};
        bool waypoint=inv.call<bool>(MAP::IS_WAYPOINT_ACTIVE);
        if(waypoint)slot=0;
        else if(!useMissions.load())slot=-1;
        else if(slot<0||!shown(inv,slot)){
            slot=-1;
            if(now>=nextSearch){
                nextSearch=now+350;
                for(int i=0;i<=7;i++)if(shown(inv,i)){slot=i;break;}
            }
        }
        if(slot<0)return {};
        int count=inv.call<int>(PATH::_GET_POINTS_COUNT_OF_ROUTE_IN_GPS_SLOT,slot);
        if(count<2||count>65536)return {};
        auto timer=inv.try_call<int>(MISC::GET_GAME_TIMER);
        if(timer){
            if(!changed||lastTimer!=*timer){changed=now;lastTimer=*timer;}
            if(now-changed>165)return {};
        }
        if(inv.call<bool>(ANIMSCENE::_IS_CUTSCENE_PLAYING)||
           inv.call<bool>(MOBILE::_IS_PED_MOBILE_PHONE_ACTIVE,ped)||
           inv.call<bool>(PED::IS_PED_RUNNING_MOBILE_PHONE_TASK,ped,false))return {};
        auto loc=inv.try_call<vise::Vec3>(ENTITY::GET_ENTITY_COORDS,ped,true);
        auto rot=inv.try_call<vise::Vec3>(CAMERA::GET_GAMEPLAY_CAM_ROT,2);
        if(!loc||!rot)return {};
        P player{loc->x,loc->y},a,b;
        if(!valid(player)||!point(inv,slot,0,a)||!point(inv,slot,count-1,b))return {};
        bool reverse=mag(player-b)+4<mag(player-a);
        if(waypoint){
            auto dst=inv.try_call<vise::Vec3>(MAP::_GET_ACTIVE_WAYPOINT_COORDS);
            if(dst){
                P goal{dst->x,dst->y};
                if(valid(goal)&&mag(goal)>1&&std::min(mag(a-goal),mag(b-goal))<80){
                    if(mag(player-goal)<6)return {};
                    if(fabsf(mag(a-goal)-mag(b-goal))>10)reverse=mag(a-goal)<mag(b-goal);
                }
            }
        }
        Path road;
        road.add(reverse?b:a);
        float length=0;
        int n=1;
        for(;n<count&&n<96&&length<255;++n){
            P next=reverse?a:b;
            if(n!=count-1&&!point(inv,slot,reverse?count-1-n:n,next))break;
            float step=mag(next-road.p[road.count-1]);
            if(step>1500)break;
            length+=step;
            road.add(next);
        }
        float speed=inv.try_call<float>(ENTITY::GET_ENTITY_SPEED,ped).value_or(0);
        auto result=road.aim(player,rot->z,speed,radius.load()*.01f,n==count);
        result.slot=slot;return result;
    }
};
static Reader reader;
extern "C" __declspec(dllexport) void MeridianTickV1(const vise_host_api_v1* host) noexcept {
    try{
        Inv inv(host);
        U now=GetTickCount64();
        auto fix=reader.read(inv,now);fix.ms=now;
        static bool logged=false;
        if(!logged&&fix.valid){inv.host().log(VISE_LOG_INFO,"Meridian received a valid GPS path");logged=true;}
        std::lock_guard lock(guard);latest=fix;
    }catch(...){}
}
struct Menu {
    coast::Repeat repeat;
    bool open=false,prev[256]{};
    int row=0;
    void keys(const Canvas& api,U now){
        DWORD pid{};
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        auto key=[&](int k){
            bool down=(GetAsyncKeyState(k)&0x8000)!=0;
            bool pulse=down&&!prev[k];prev[k]=down;return pulse;
        };
        bool toggle=key(VK_F1+functionKey-1);
        bool up=key(VK_UP)|key(VK_PRIOR),down=key(VK_DOWN)|key(VK_NEXT);
        bool left=key(VK_LEFT)|key(VK_HOME),right=key(VK_RIGHT)|key(VK_END);
        if(toggle&&!(GetAsyncKeyState(VK_MENU)&0x8000))open=!open;
        if(api.busy||pid!=GetCurrentProcessId())open=false;
        if(!open){repeat={};return;}
        auto pad=repeat.edges(api.buttons,now);
        if(pad&coast::Cancel){repeat={};open=false;return;}
        row=(row+rows+int(down||pad&coast::Down)-int(up||pad&coast::Up))%rows;
        int dir=int(right||pad&(coast::Right|coast::Accept))-int(left||pad&coast::Left);
        if(!dir)return;
        auto& o=items[row];
        int& v=settings.*o.field;
        v+=o.step*dir;
        if(o.high==1||o.field==&Options::tint){
            if(v>o.high)v=o.low;if(v<o.low)v=o.high;
        }else v=std::clamp(v,o.low,o.high);
        publish();
        saved=WritePrivateProfileStringW(L"Navigation",o.key,std::to_wstring(v).c_str(),file.c_str())!=0;
    }
    void paint(const Canvas& api,float k,bool demo)const{
        auto base=P{32*k,48*k};
        auto xy=[&](float x,float y){return base+P{x,y}*k;};
        C white=0xfff9f9fc,ink=0xff271f20,tint=looks[settings.tint].base|0xff000000;
        auto text=[&](float x,float y,const std::string& val,float sz,C col,float align=0,bool heavy=false){
            api.label(xy(x,y),val.c_str(),sz*k,col,align,heavy);
        };
        api.box(xy(0,0),xy(392,548),0xe8231e20,12*k);
        text(18,33,"Meridian",34,white,0,true);
        text(373,36,demo?"Preview":"GPS active",17,tint,1);
        api.line(xy(17,64),xy(374,64),k,0x48ffffff);
        for(int i=0;i<rows;i++){
            float y=92+i*36.f;
            auto& item=items[i];
            int value=settings.*item.field;
            std::string v=std::to_string(value)+"%";
            if(item.high==1)v=value?"On":"Off";
            if(i==1)v=looks[value].name;
            if(i==4)v=value?std::to_string(std::abs(value))+(value>0?" down":" up"):"Default";
            if(i==9)v=std::to_string(value*10)+" ms";
            bool on=i==row;
            if(on)api.box(xy(6,y-16),xy(386,y+16),white,3*k);
            text(19,y,item.label,20,on?ink:white);
            text(373,y,on?"<  "+v+"  >":v,19,on?ink:tint,1);
        }
        api.line(xy(17,480),xy(374,480),k,0x48ffffff);
        text(18,503,"D-pad / stick",16,white);text(373,503,"A    Select       B    Back",16,white,1);
        text(18,527,saved?"Arrow keys    Adjust":"Settings not saved",15,0xffdddddf);
        text(373,527,"F"+std::to_string(functionKey)+"    Close",15,white,1);
    }
};
static Menu menu;
static Motion movement;
extern "C" __declspec(dllexport) bool MeridianFrameV1(const Canvas* api) noexcept{
    try{
        static const bool initialized=(init(),true);
        U now=GetTickCount64();
        menu.keys(*api,now);
        Fix f;{std::lock_guard lock(guard);f=latest;}
        if(!settings.enabled||now-f.ms>420)f.valid=false;
        static float phase=0;
        phase+=std::min(.06f,api->dt);
        bool preview=menu.open&&!f.valid;
        if(preview)f={now,sinf(phase*.78f)*1.35f,true};
        movement.advance(f,api->dt,settings.smooth*.01f);
        float scale=std::min(api->w/1600.f,api->h/1080.f);
        if(scale<=0)return false;
        if(movement.opacity>0){
            float margin=60*settings.size*.01f*scale;
            P pos{api->w*.5f,std::clamp((110+settings.offset)*scale,margin,api->h-margin)};
            hologram(*api,settings,pos,scale,movement.az,movement.bank,movement.opacity,phase);
        }
        if(menu.open)menu.paint(*api,scale,preview);
        return menu.open;
    }catch(...){return false;}
}
}
BOOL WINAPI DllMain(HINSTANCE handle,DWORD event,LPVOID){
    if(event==DLL_PROCESS_ATTACH)nav::module=handle;
    return TRUE;
}
