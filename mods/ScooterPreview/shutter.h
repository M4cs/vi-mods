#pragma once
#include "gpu.h"

namespace preview_gpu {
// The selected record is pinned at arming time. Scrolling or closing the
// phone must never retarget a pending shot to another vehicle.
struct Shutter {
    const Model* target=nullptr;
    uint32_t vehicle=scooter::invalid;
    bool automatic=false,held=false,learn=false;
    AutoShutter timer;
    uint64_t expires=0,closedAt=0,noticeUntil=0;
    shared_ptr<Card> notice;
    using Log=void(*)(const fs::path&,const char*);

    void message(const fs::path& dir,const wstring& text,uint64_t now){
        noticeUntil=now+4000;
        try{notice=makeCard(dir,*target,vehicle,text);}catch(...){notice.reset();}
    }
    void stop(){
        target=nullptr;automatic=learn=false;closedAt=expires=0;timer={};
    }
    // Returns true when the focused card needs to reload a newly saved photo.
    bool update(PhotoSource& source,const fs::path& dir,const Model* visible,uint32_t id,
                bool screen,uint64_t now,Log log,scooter::Studio& studio,scooter::Addr base){
        const bool down=(GetAsyncKeyState(VK_F2)&0x8000)!=0;
        const bool pressed=down&&!held&&foreground();
        held=down;
        if(source.state!=PhotoSource::Idle){
            if(!source.ready(now))return false;
            auto key=storedName(*target,vehicle);
            bool saved=source.finish(dir,key);
            char line[192]{};
            snprintf(line,sizeof line,"%s photo %s for %ls.",automatic?"Automatic":"Manual",saved?"saved":"failed",key.c_str());
            log(dir,line);
            message(dir,saved?L"Photo saved":L"Photo failed  /  Check game view",now);
            stop();
            return saved;
        }
        if(target && now>=expires){
            message(dir,L"Photo timed out",now);stop();return false;
        }
        const bool control=(GetAsyncKeyState(VK_CONTROL)&0x8000)!=0;
        const bool shift=(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0;
        if(pressed && control && !(screen&&visible&&shift)){
            if(target){message(dir,L"Photo cancelled",now);stop();}
            return false;
        }
        if(screen){
            closedAt=0;timer.tracking=0;
            if(!pressed||!visible)return false;
            target=visible;vehicle=id;expires=now+180000;
            learn=control&&shift;automatic=shift;
            Drive d;
            if(automatic&&!sampleDrive(d)){
                message(dir,L"Waiting for ViCore",now);stop();return false;
            }
            timer={d.ride};
            message(dir,learn?L"Park to read fitted parts":automatic?L"Drive & park  /  Ctrl+F2 cancel":L"F2 take photo  /  Ctrl+F2 cancel",now);
            log(dir,learn?"Learn fitted parts armed.":automatic?"One automatic photo armed.":"Manual photo armed.");
            return false;
        }
        if(!target)return false;
        if(!closedAt)closedAt=now;
        if(now-closedAt<1000)return false;
        if(automatic){
            Drive d;
            if(!foreground()||!sampleDrive(d))d={};
            auto previous=timer.tracking;
            bool snap=timer.settled(now,target->hash,d);
            if(timer.tracking && timer.tracking!=previous)
                message(dir,L"Hold still 3 s  /  Ctrl+F2 cancel",now);
            if(previous&&!timer.tracking)notice.reset();
            if(!snap)return false;
            if(learn){
                bool ok=false;
                try{ok=studio.learn(base,*target,vehicle,d.ride);}catch(...){}
                message(dir,ok?L"Fitted parts saved":L"Parts unavailable",now);
                log(dir,ok?"Matched model and read fitted items.":"No reliable live setup.");
                stop();
                return ok;
            }
        }else if(!pressed || (GetAsyncKeyState(VK_SHIFT)&0x8000))return false;
        notice.reset();
        source.request(automatic,now);
        return false;
    }
};
}
