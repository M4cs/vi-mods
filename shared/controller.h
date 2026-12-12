#pragma once
#include <windows.h>
#include <Xinput.h>
#include <atomic>
#include <cstdint>
#include <string_view>
namespace coast {
enum Button:unsigned {Up=1,Down=2,Left=4,Right=8,Accept=16,Cancel=32};
struct Repeat {
    bool initialized=false;
    unsigned held=0;
    uint64_t next=0;
    unsigned edges(unsigned v,uint64_t ms) {
        if(!initialized) {held=v; initialized=true;return 0;}
        unsigned edge=v&~held;
        if(held!=v)next=ms+390;
        else if(next && ms>=next){edge|=v&15;next=ms+118;}
        held=v;
        return edge;
    }
};
inline unsigned decode(const XINPUT_GAMEPAD& p){
    auto b=p.wButtons;
    return unsigned(b&15) | ((b&XINPUT_GAMEPAD_A)?Accept:0) | ((b&XINPUT_GAMEPAD_B)?Cancel:0)
        |(p.sThumbLY>19500?Up:p.sThumbLY<-19500?Down:0)
        |(p.sThumbLX>19500?Right:p.sThumbLX<-19500?Left:0);
}
// Borrow only devices the runner has already opened. Never change focus,
// device mappings, SDL events or rumble. Rescan disconnected slots slowly.
inline unsigned readController(uint64_t now){
    using Poll=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
    static Poll poll=[](){
        HMODULE api=GetModuleHandleW(L"xinput1_4.dll");
        if(!api)api=LoadLibraryExW(L"xinput1_4.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        return api?reinterpret_cast<Poll>(GetProcAddress(api,"XInputGetState")):nullptr;
    }();
    static uint64_t retry[4]={};
    unsigned mask=0;
    if(poll)for(unsigned i=0;i<4;++i)if(now>=retry[i]){
        XINPUT_STATE state{};
        if(poll(i,&state)==ERROR_SUCCESS)mask|=decode(state.Gamepad);
        else retry[i]=now+2000;
    }
    if(mask)return mask;
    static HMODULE sdl=GetModuleHandleW(L"SDL3.dll");
    if(!sdl)return 0;
    static auto list=(uint32_t*(*)(int*))GetProcAddress(sdl,"SDL_GetGamepads");
    static auto freeList=(void(*)(void*))GetProcAddress(sdl,"SDL_free");
    static auto find=(void*(*)(uint32_t))GetProcAddress(sdl,"SDL_GetGamepadFromID");
    static auto button=(bool(*)(void*,int))GetProcAddress(sdl,"SDL_GetGamepadButton");
    static auto axis=(short(*)(void*,int))GetProcAddress(sdl,"SDL_GetGamepadAxis");
    static auto lock=(void(*)())GetProcAddress(sdl,"SDL_LockJoysticks");
    static auto unlock=(void(*)())GetProcAddress(sdl,"SDL_UnlockJoysticks");
    if(!list||!freeList||!find||!button||!axis||!lock||!unlock)return 0;
    static uint32_t ids[8]{};
    static int count=0;
    static uint64_t scan=0;
    lock();
    if(now>=scan){
        scan=now+1500;
        int n=0;auto a=list(&n);
        count=a?std::min(n,8):0;
        for(int i=0;i<count;i++)ids[i]=a[i];
        if(a)freeList(a);
    }
    for(int i=0;i<count;i++)if(auto pad=find(ids[i])){
        int x=axis(pad,0),y=axis(pad,1);
        mask|=(button(pad,11)||y<-19500?Up:0)|(button(pad,12)||y>19500?Down:0)|
            (button(pad,13)||x<-19500?Left:0)|(button(pad,14)||x>19500?Right:0)|
            (button(pad,0)?Accept:0)|(button(pad,1)?Cancel:0);
    }
    unlock();
    return mask;
}
constexpr uint32_t action(std::string_view s){
    uint32_t h=0;
    for(unsigned char c:s){
        h+=(c>='A'&&c<='Z')?c+32:c;
        h+=h<<10;h^=h>>6;
    }
    h+=h<<3;h^=h>>11;h+=h<<15;
    return h;
}
inline std::atomic<uint64_t> padUntil{};
}
