#include "pick.h"
#include <windows.h>
#include <intrin.h>
#include <vise/near_hook.hpp>
#include <vise/inline_hook.hpp>
#include <vise/process_scanner.hpp>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <limits>
#include <utility>

namespace pinpoint {
namespace {
using namespace vise::core;
constexpr Address request = 0x2324150, confirm = 0x2325400, camera = 0x2324020, project = 0x2324f00;
constexpr Address requestReturn = 0x23239c9, confirmReturn = 0x23251ca;
constexpr uint8_t requestCode[]{0x56,0x57,0x53,0x48,0x83,0xec,0x50,0xc5,0xf8,0x29,0x74,0x24,0x40};
constexpr uint8_t confirmCode[]{0x41,0x56,0x56,0x57,0x53,0x48,0x81,0xec,0xb8,0,0,0,0x48,0x89,0xd3};
using Request = uint8_t(*)(Address);
using Confirm = void(*)(Address, Point*);
using Camera = Address(*)(Address);
using Project = void(*)(Address, Point*);
std::atomic<void*> originalRequest{}, originalConfirm{};
Address base{};
HMODULE module{};
wchar_t logPath[32768]{};
bool observe{};
SRWLOCK gate = SRWLOCK_INIT;
Pending pending{};

void log(const char* msg) {
    if (auto file = _wfopen(logPath,L"ab")) {
        fprintf(file,"[%llu] %s\n",GetTickCount64(),msg);
        fclose(file);
    }
}
template<typename T> T field(Address a, size_t offset) {
    T value;
    memcpy(&value,reinterpret_cast<const void*>(a+offset),sizeof(value));
    return value;
}

// Use the game's own map-plane projection with the primary request's exact
// cursor and zoom. The primary and secondary map actions share the request
// function. Only the primary caller is eligible.
Pending sample(Address handler, bool capture) {
    Pending p{};
    __try {
        if (!handler || field<Address>(handler,0)!=base+0x61bae50 ||
            !field<uint8_t>(handler,0x3c) || !field<Address>(handler,0x48) ||
            field<uint32_t>(handler,0x7c) || !field<uint8_t>(handler,0xb0) ||
            field<uint8_t>(handler,0xb2)) return {};
        auto holder=field<Address>(handler,0x30);
        if (!holder) return {};
        auto cam=reinterpret_cast<Camera>(base+camera)(holder);
        if (!cam || field<uint8_t>(cam,0x3cc) || field<uint32_t>(cam,0x450)) return {};
        auto vp=field<Address>(cam,0x1c0);
        if (!vp) return {};
        // Request generation set by the map on every position request.
        p.key={handler,vp,field<uint32_t>(vp,0x19a04),true};
        p.time=GetTickCount64();
        if (capture) {
            constexpr float nan=std::numeric_limits<float>::quiet_NaN();
            p.projected={nan,nan,nan,0};
            reinterpret_cast<Project>(base+project)(handler,&p.projected);
            p.projected.w=0;
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) { return {}; }
    return p;
}

void store(Pending p) {
    AcquireSRWLockExclusive(&gate);
    pending=p;
    ReleaseSRWLockExclusive(&gate);
}
Pending take() {
    AcquireSRWLockExclusive(&gate);
    Pending p=std::exchange(pending,Pending{});
    ReleaseSRWLockExclusive(&gate);
    return p;
}
uint8_t onRequest(Address handler, void*) {
    auto caller=reinterpret_cast<Address>(_ReturnAddress());
    auto next=reinterpret_cast<Request>(originalRequest.load());
    store({});
    auto accepted=next(handler);
    if (caller!=base+requestReturn) return accepted;
    if (!accepted) { log("Position request declined by game."); return accepted; }
    auto p=sample(handler,true);
    store(p);
    log(!p.key.road ? "Marker or excluded map state." :
        usable(p.projected) ? "Free cursor request." : "Projection unavailable.");
    return accepted;
}
void onConfirm(Address handler, Point* pos) {
    auto caller=reinterpret_cast<Address>(_ReturnAddress());
    auto next=reinterpret_cast<Confirm>(originalConfirm.load());
    if (caller!=base+confirmReturn || !pos) { next(handler,pos); return; }
    auto p=take();
    auto current=sample(handler,false);
    Result result=choose(p,current.key,*pos,GetTickCount64());
    bool replace=result==Result::stale || result==Result::missing;
    // The original function handles all game restrictions, sounds, blips and
    // navigation. Pass a temporary vector just as the native caller does.
    next(handler,replace && !observe ? &p.projected : pos);
    switch(result) {
        case Result::pass: log("Native confirmation (excluded or unmatched)."); break;
        case Result::native: log("Native confirmation (position matched)."); break;
        case Result::stale: log(observe ? "Observed position mismatch." : "Corrected position mismatch."); break;
        case Result::missing: log(observe ? "Observed missing position." : "Corrected missing position."); break;
    }
}

template<size_t N> bool match(Address at,const uint8_t(&bytes)[N]) {
    return memcmp(reinterpret_cast<const void*>(at),bytes,N)==0;
}
bool profileOK(Address b) {
    __try {
        return match(b+request,requestCode) && match(b+confirm,confirmCode) &&
            match(b+requestReturn-5,{0xe8,0x87,7,0,0,0x88,0x86,0xb1,0,0,0}) &&
            match(b+confirmReturn-5,{0xe8,0x36,2,0,0,0x48,0x89,0xf0}) &&
            match(b+camera,{0x56,0x57,0x48,0x83,0xec,0x28,0xe8,0x45,0x9c,0xfe,2}) &&
            match(b+project,{0x56,0x57,0x48,0x83,0xec,0x38,0x48,0x89,0xcf,0x48,0x8b,0x49,0x30,0x48,0x89,0xd6}) &&
            match(b+project+0x38,{0xe8,0x23,0x9c,0x75,0}) &&
            match(b+0x2a7dbfd,{0x89,0x81,0xf4,0x99,1,0});
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
#ifndef PINPOINT_TEST
DWORD WINAPI start(void*) {
    try {
        wchar_t path[32768]{};
        auto size=GetModuleFileNameW(nullptr,path,_countof(path));
        if (!size || size>=_countof(path) || !wcsrchr(path,L'\\') ||
            _wcsicmp(wcsrchr(path,L'\\')+1,L"vodka.exe")) return 0;
        size=GetModuleFileNameW(module,path,_countof(path));
        if (!size || size>=_countof(path) || !wcsrchr(path,L'\\')) return 0;
        wcsrchr(path,L'\\')[1]=0;
        if (wcslen(path)+32>=_countof(path)) return 0;
        swprintf_s(logPath,L"%lsPinpoint.log",path);
        wcscat_s(path,L"Pinpoint.ini");
        observe=GetPrivateProfileIntW(L"Pinpoint",L"ObserveOnly",0,path)!=0;
        log("Pinpoint 0.1 - checking map profile.");
        Profile profile{};
        profile.pe_image_size=184995840;
        profile.coff_timestamp=0x6af783d4;
        for(int i=0; i<120; ++i) {
            if(auto pe=find_mapped_pe_for_profile(profile);pe && profileOK(pe->base_address)) {
                base=pe->base_address;
                break;
            }
            Sleep(500);
        }
        if(!base) { log("Unsupported map profile or another map patch. Inactive."); return 0; }
        // Installed once at loader startup. Keep both hook owners alive until
        // process exit, including when the second install is refused.
        HMODULE pin{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                                reinterpret_cast<LPCWSTR>(module),&pin)) { log("Unable to pin DLL."); return 0; }
        auto first=new NearHook;
        auto second=new InlineHook;
        std::string err;
        if(!first->install(reinterpret_cast<void*>(base+request),reinterpret_cast<void*>(&onRequest),
                           first,requestCode,7,&err,&originalRequest)) { log(err.c_str()); return 0; }
        if(!second->install(reinterpret_cast<void*>(base+confirm),reinterpret_cast<void*>(&onConfirm),
                            confirmCode,sizeof(confirmCode),&err,&originalConfirm)) {
            if(!first->uninstall()) log("Request observer left active. Native confirmation unchanged.");
            log(err.c_str());
            return 0;
        }
        log(observe ? "Ready (observe only)." : "Ready (free cursor correction).");
    } catch (...) { log("Initialization failed."); }
    return 0;
}
#endif
}
}
#ifndef PINPOINT_TEST
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        pinpoint::module=h;
        if(auto thread=CreateThread(nullptr,0,pinpoint::start,nullptr,0,nullptr)) CloseHandle(thread);
    }
    return TRUE;
}
#endif
