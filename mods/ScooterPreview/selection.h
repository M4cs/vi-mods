#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <array>
#include <windows.h>

namespace scooter {
using Addr=uintptr_t;
using Word=uint32_t;
constexpr Word screen=0xb05c3242; // phone_app_vehicle_management_main
constexpr Word binding=0x824b06cf; // case-sensitive UiVehicleManagement
constexpr Addr heapSpan=0x1000000;
constexpr Word invalid=0xffffffff;

// The controller already exposes the first row during the phone's splash_delay.
struct SplashGate {
    uint64_t readyAt=0;
    bool ready(bool open,uint64_t now){
        if(!open){readyAt=0;return false;}
        if(!readyAt)readyAt=now+1000;
        return now>=readyAt;
    }
};

struct Selection {
    uint64_t model=0;
    Word vehicle=invalid,focus=invalid,section=invalid;
    bool operator==(const Selection&) const = default;
    explicit operator bool()const{return model && vehicle!=invalid;}
};

// Only the current process. Missing or changing data must clear the card.
template<class T> bool copyAt(Addr addr,T& out){
    return addr>=0x10000 && addr<=0x7fffffffffff-sizeof(T) &&
        ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(addr),&out,sizeof(T),nullptr)!=0;
}
template<class T> T at(Addr addr,T fallback={}){
    T value{};
    return copyAt(addr,value)?value:fallback;
}

// Match the UiVehicleManagement entry in the VISE phone binding table.
// Only use the registered type. The handle itself belongs to the game VM thread.
inline Word registeredType(Addr table){
    Word groups=at<Word>(table);
    Addr slots=at<Addr>(table+8);
    if(!groups||groups>4096||(groups&(groups-1))||!slots)return 0;
    Word h=binding;
    h=(h^(h>>16))*0x85ebca6bU;h=(h^(h>>13))*0xc2b2ae35U;h^=h>>16;
    for(Word i=0;i<groups;i++){
        Addr group=slots+Addr(((h>>7)+i)&(groups-1))*400;
        std::array<uint8_t,16> control{};
        if(!copyAt(group,control))return 0;
        bool empty=false;
        for(Word j=0;j<16;j++){
            empty|=control[j]==0x80;
            if(control[j]!=(h&127))continue;
            Addr entry=group+16+j*24;
            if(at<Word>(entry)!=binding)continue;
            Addr b=at<Addr>(entry+8);
            if(!b||(at<Word>(b+0x4c0)&0x8000000fU)!=0x80000002U)return 0;
            return at<Word>(b+0x4c8);
        }
        if(empty)break;
    }
    return 0;
}

struct Heap {
    Addr base=0,size=heapSpan;
    bool holds(Addr p,Addr n)const{
        return base>=0x10000&&p>=base&&!(p&7)&&n<=size&&p-base<=size-n;
    }
    bool mainScreen(Addr ui,Word type)const{
        if(!type||!holds(ui,0x70)||at<Word>(ui+0x10)!=screen)return false;
        Addr cls=at<Addr>(ui);
        return cls&&at<Word>(cls+0x18)==type;
    }
    // gamemodes 0x271056 takes the focus event's hash, then 0x270d06
    // materializes the selected 0x40-byte vehicle record. All offsets here
    // include the VM object's eight-byte class pointer.
    bool controller(Addr c,Addr ui)const{
        return holds(c,0x190)&&at<Addr>(c+0x188)==ui&&at<uint8_t>(c+8)==1;
    }
    Selection read(Addr c,Addr ui,Word type)const{
        if(!mainScreen(ui,type)||!controller(c,ui))return {};
        Word index=at<Word>(c+0x118,invalid),group=at<Word>(c+0x114,invalid);
        if(index>=512||group>2)return {};
        Word id=at<Word>(c+0xd0,invalid);
        uint64_t model=at<uint64_t>(c+0xe8);
        if(id==invalid||!model)return {};

        // Confirm the flat index against the very same row the game bound.
        // Section headers have no ID. Empty placeholders do have one.
        Addr list=at<Addr>(c+0xc0);
        if(!holds(list,24))return {};
        Word count=at<Word>(list+16);
        Addr items=at<Addr>(list+8);
        if(index>=count||count>512||!holds(items,40+8*count)||
           at<Word>(items+8)<count||at<Word>(items+12)>4096)return {};
        Addr row=at<Addr>(items+40+8*index);
        if(!holds(row,0x38)||at<Word>(row+8,invalid)!=index||at<uint8_t>(row+0x30,1))return {};

        // UI lists contain wrappers. Confirm the focused card is actually
        // displayed in the indicated personal, impound or garage section.
        Addr section=at<Addr>(ui+0x50+8*group);
        if(!holds(section,24))return {};
        Word n=at<Word>(section+16);
        Addr wrappers=at<Addr>(section+8);
        if(!n||n>count||!holds(wrappers,40+8*n)||at<Word>(wrappers+8)<n)return {};
        Word local=index;
        for(Word k=0;k<group;k++){
            Addr before=at<Addr>(ui+0x50+8*k);
            if(!holds(before,24))return {};
            Word skip=at<Word>(before+16,invalid);
            if(skip>local)return {};
            local-=skip;
        }
        if(local>=n)return {};
        Addr wrapper=at<Addr>(wrappers+40+8*local);
        if(!holds(wrapper,16)||at<Addr>(wrapper+8)!=row)return {};

        // A refresh or GC relocation in the middle of sampling invalidates it.
        if(at<Word>(c+0x118,invalid)!=index||at<Word>(c+0x114,invalid)!=group||
           at<Word>(c+0xd0,invalid)!=id||at<uint64_t>(c+0xe8)!=model||
           !controller(c,ui)||!mainScreen(ui,type))return {};
        return {model,id,index,group};
    }
};

// Search only readable blocks of the script heap for a registered screen
// and its vehicle controller. Cache offsets as hints and revalidate on use.
struct Reader {
    Addr uiOffset=0,ownerOffset=0;
    uint64_t retry=0;
    bool hasScreen=false,hasController=false;
    template<class T,class F> static void matching(const Heap& heap,T value,F visit){
        std::array<Addr,8192> buf;
        Addr end=heap.base+heap.size;
        for(Addr pos=heap.base;pos<end;){
            MEMORY_BASIC_INFORMATION info{};
            if(!VirtualQuery((void*)pos,&info,sizeof info))break;
            Addr limit=std::min(end,Addr(info.BaseAddress)+info.RegionSize);
            if(limit<=pos)break;
            if(info.State==MEM_COMMIT&&!(info.Protect&(PAGE_GUARD|PAGE_NOACCESS))){
                while(pos<limit){
                    size_t bytes=std::min(size_t(limit-pos),sizeof buf);
                    if(ReadProcessMemory(GetCurrentProcess(),(void*)pos,buf.data(),bytes,nullptr)){
                        for(size_t j=0;j<bytes/8;j++)
                            if(T(buf[j])==value&&visit(pos+j*8))return;
                    }
                    pos+=bytes;
                }
            }
            pos=limit;
        }
    }
    Selection poll(Heap h,Word type,uint64_t now){
        hasScreen=hasController=false;
        if(!type||h.base<0x10000||h.base>0x7fffffffffff-heapSpan||h.size>heapSpan||h.base%8){
            uiOffset=ownerOffset=retry=0;return {};
        }
        Addr ui=h.base+uiOffset,c=h.base+ownerOffset;
        if(h.mainScreen(ui,type)&&h.controller(c,ui)){
            hasScreen=hasController=true;return h.read(c,ui,type);
        }
        if(now<retry)return {};
        retry=now+250;
        Selection result{};
        matching(h,screen,[&](Addr field){
            Addr candidate=field-0x10;
            if(!h.mainScreen(candidate,type))return false;
            hasScreen=true;
            matching(h,candidate,[&](Addr ref){
                Addr owner=ref-0x188;
                if(!h.controller(owner,candidate))return false;
                hasController=true;
                auto found=h.read(owner,candidate,type);
                if(!found)return false;
                result=found;uiOffset=candidate-h.base;ownerOffset=owner-h.base;
                return true;
            });
            return bool(result);
        });
        return result;
    }
};
}
