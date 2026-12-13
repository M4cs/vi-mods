#include "dash.h"
#include "controller.h"
#include <windows.h>
#include <imgui.h>
#include <mutex>
#include <string>
#include <filesystem>
#include <cstdio>
namespace coast {
static std::wstring ini;
static Settings opt;
struct Option { const wchar_t* name; int Settings::*field; int lo, hi, step=1; };
static const Option options[]={
    {L"Enabled",&Settings::enabled,0,1},{L"Style",&Settings::style,0,6},
    {L"Metric",&Settings::km,0,1},{L"Corner",&Settings::corner,0,3},
    {L"OffsetX",&Settings::offsetX,-1600,1600,2},{L"OffsetY",&Settings::offsetY,-1000,1000,2},
    {L"Scale",&Settings::size,70,150,5},{L"Opacity",&Settings::opacity,40,100,5},
    {L"Backdrop",&Settings::backdrop,0,50,5},
    {L"AutoHide",&Settings::hide,0,1},{L"LowFuel",&Settings::reserve,5,25,5},
    {L"Large",&Settings::large,0,1},{L"BoostGauge",&Settings::boostGauge,0,1},
    {L"LargeStyle",&Settings::clusterStyle,0,11},{L"PaintAccent",&Settings::paintAccent,0,1},
    {L"Analog",&Settings::analog,0,2},{L"SpeedDial",&Settings::speedDial,0,1},
    {L"ReserveGauge",&Settings::reserveGauge,0,1},
    {L"FunctionKey",&Settings::key,1,12}
};
static void loadSettings(HMODULE module){
    wchar_t file[32768]{};
    GetModuleFileNameW(module,file,32768);
    ini=std::filesystem::path(file).replace_extension(L".ini").wstring();
    for(const auto& o:options)
        opt.*o.field=std::clamp(int(GetPrivateProfileIntW(L"Dashboard",o.name,opt.*o.field,ini.c_str())),o.lo,o.hi);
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
    unsigned pad=repeat.edges(readController(now),now);
    if(pad&Cancel){open=demo=false;repeat={};return;}
    row=(row+19+int(down||(pad&Down))-int(up||(pad&Up)))%19;
    int dir=(next||(pad&(Accept|Right)))?1:(prevKey||(pad&Left))?-1:0;
    if(!dir)return;
    if(row==18){demo=!demo;return;}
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
extern "C" __declspec(dllexport) bool CoastlineDrawV1(ImGuiContext* context,ImGuiMemAllocFunc alloc,
        ImGuiMemFreeFunc release,void* allocatorData,const Sample* sample,unsigned bytes,U bannerUntil,bool* watch){
    if(!sample||bytes!=sizeof(Sample)||!context||!watch)return false;
    ImGui::SetCurrentContext(context);
    ImGui::SetAllocatorFunctions(alloc,release,allocatorData);
    static bool configured=false;
    if(!configured){loadSettings(GetModuleHandleW(L"Coastline.dll"));configured=true;}
    bindFonts();
    keys();
    U now=GetTickCount64();
    auto& io=ImGui::GetIO();
    float w=io.DisplaySize.x,h=io.DisplaySize.y;
    if(w<160 || h<100)return false;
    float scale=std::min(w/1600.f,h/1000.f);
    Sample s=*sample;
    static Visibility visibility;
    *watch=opt.enabled&&opt.hide&&!s.cinema&&s.face!=Hidden&&now-s.time<450;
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
    bool positioning=open&&!live&&((row>=3&&row<=8)||(row>=11&&row<=17));
    if(demo||positioning){
        if(s.face==Hidden)s.face=Modern;
        s.speed=30.8f;s.rpm=4620;s.limit=7500;s.gear=4;
        s.nos=.73f;s.boost=13.2f;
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
    return open;
}
}
