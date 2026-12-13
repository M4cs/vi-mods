#pragma once
#include <vise/process_scanner.hpp>
#include "selection.h"
#include "shutter.h"
#include "delivery.h"
#include "controller.h"

namespace scooter {
inline bool profileMatches(Addr base){
    // VISE's phone table lookup and VM heap reference barrier, Scarlett 1.0.2.1.
    constexpr std::array<uint8_t,13> table={0x8b,5,0x6a,0x97,0x40,8,0x4c,0x8b,0x35,0x6b,0x97,0x40,8};
    constexpr std::array<uint8_t,7> young={0x48,0x8b,0x15,0x59,5,0xdd,6};
    return at<std::array<uint8_t,13>>(base+0x1a1b1d8)==table &&
           at<std::array<uint8_t,7>>(base+0x3dfdc18)==young;
}
}

inline void runSelection(preview_gpu::Stream& stream,const Catalog& cars,const fs::path& dir,
                         void (*log)(const fs::path&,const char*)){
    using namespace scooter;
    vise::core::Profile profile{};
    profile.pe_image_size=184995840;
    profile.coff_timestamp=0x6af783d4;
    Addr base=0;
    for(int i=0;i<180&&!base;i++){
        if(auto pe=vise::core::find_mapped_pe_for_profile(profile);pe&&profileMatches(pe->base_address))
            base=pe->base_address;
        if(!base)Sleep(1000);
    }
    if(!base){log(dir,"No supported Scarlett 1.0.2.1 phone profile. Preview disabled.");return;}
    log(dir,"Native profile verified. Waiting for UiVehicleManagement.");
    Reader reader;
    Studio studio(dir,log);
    SplashGate splash;
    preview_gpu::Shutter shutter;
    Delivery delivery;
    const auto ini=dir/L"Studio.ini";
    bool autoLearn=GetPrivateProfileIntW(L"Studio",L"AutoLearn",1,ini.c_str())!=0;
    Selection previous{};
    shared_ptr<preview_gpu::Card> card;
    bool bound=false,screenSeen=false,ownerSeen=false;
    for(;;){
        Word type=registeredType(base+0x9e24948);
        if(type&&!bound){log(dir,"Vehicle-management binding registered.");bound=true;}
        Heap heap{type?at<Addr>(base+0xabce1e8):0};
        auto selected=reader.poll(heap,type,GetTickCount64());
        auto now=GetTickCount64();
        bool ready=splash.ready(reader.hasScreen,now);
        auto visible=ready&&card&&selected==previous?card->model:nullptr;
        bool refresh=false;
        try{refresh=studio.update(base,selected,visible,now);}
        catch(...){log(dir,"Local studio unavailable. Keeping existing preview.");}
        if(shutter.update(stream.source,dir,visible,selected.vehicle,reader.hasScreen,now,log,studio,base)||refresh){
            previous={};card.reset();
        }
        if(reader.hasScreen&&!screenSeen){log(dir,"Main vehicle list detected.");screenSeen=true;}
        if(reader.hasController&&!ownerSeen){log(dir,"Vehicle controller located.");ownerSeen=true;}
        if(selected!=previous){
            stream.publish(nullptr);
            card.reset();
            previous=selected;
            if(selected){
                auto model=modelByHash(cars,selected.model);
                char detail[192]{};
                if(model){
                    auto key=storedName(*model,selected.vehicle);
                    try{card=preview_gpu::makeCard(dir,*model,selected.vehicle);}catch(...){card.reset();}
                    snprintf(detail,sizeof detail,"Section %u, focus %u, %ls, %s.",selected.section,
                             selected.focus,key.c_str(),card?"card ready":"image unavailable");
                }else snprintf(detail,sizeof detail,"No catalog entry for model %016llX.",selected.model);
                log(dir,detail);
                // Loading a PNG may outlive the focused row. Recheck before display.
                if(reader.poll(heap,type,GetTickCount64())!=selected){previous={};card.reset();continue;}
            }
        }
        if(autoLearn && (reader.hasScreen||delivery.order||now-delivery.lastFocus<250)){
            auto down=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
            bool focused=preview_gpu::foreground();
            unsigned buttons=focused&&(reader.hasScreen||now-delivery.lastFocus<250)?coast::readController(now):0;
            bool accept=focused&&((buttons&coast::Accept)||down(VK_RETURN)||down(VK_LBUTTON));
            bool back=shutter.target || (focused&&((buttons&coast::Cancel)||down(VK_BACK)||down(VK_ESCAPE)||
                      (down(VK_CONTROL)&&down(VK_F2))));
            preview_gpu::Drive drive{};
            if(preview_gpu::sampleDrive(drive) &&
               delivery.poll(selected,reader.hasScreen,accept,back,drive,now)){
                try{
                    auto m=modelByHash(cars,delivery.order.model);
                    if(m&&studio.learn(base,*m,delivery.order.vehicle,drive.ride)){
                        log(dir,"Automatic delivery matched. Equipment cached.");
                        delivery.clear();
                    }
                }catch(...){log(dir,"Automatic delivery preview unavailable.");delivery.clear();}
            }
        }
        bool hint=shutter.notice && now<shutter.noticeUntil;
        if(reader.hasScreen){
            // Do not let a confirmation obscure a newly focused row or bypass the splash.
            if(!ready||!selected||selected.vehicle!=shutter.vehicle)hint=false;
            stream.publish(ready?(hint?shutter.notice:card):nullptr);
        }else stream.publish(hint?shutter.notice:nullptr);
        Sleep(reader.hasScreen||shutter.target?16:100);
    }
}
