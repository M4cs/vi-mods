#pragma once
#include <d3d12.h>
#include <wrl/client.h>
#include <atomic>
#include <mutex>
#include <memory>
#include <utility>
#include "photo.h"
namespace preview_gpu {
using Microsoft::WRL::ComPtr;
using Canvas=bool (*)(void*,const unsigned char*,unsigned);
struct Card {
    vector<uint8_t> rgba;
    const Model* model=nullptr;
};
shared_ptr<Card> makeCard(fs::path dir,const Model& m,uint32_t vehicle,const wstring& caption={}){
    Surface s(504,327);
    if(!drawCard(s,dir,m,vehicle,caption))return {};
    auto c=make_shared<Card>();c->model=&m;
    c->rgba.resize(504*327*4);
    // GDI+ outputs premultiplied BGRA. ImGui's shader expects straight RGBA.
    for(size_t i=0;i<c->rgba.size();i+=4){
        unsigned a=s.data[i+3];
        if(!a)continue;
        for(int k=0;k<3;k++)c->rgba[i+k]=uint8_t(min(255u,(255*s.data[i+2-k]+a/2)/a));
        c->rgba[i+3]=uint8_t(a);
    }
    return c;
}
struct Stream {
    PhotoSource source;
    mutex guard;
    shared_ptr<Card> active,uploaded;
    ULONGLONG stamp=0;
    void publish(shared_ptr<Card> c){
        lock_guard lock(guard);
        active=std::move(c);stamp=GetTickCount64();
    }
    void show(void* ctx,Canvas out){
        shared_ptr<Card> card;
        {unique_lock lock(guard,std::try_to_lock);
         if(!lock||GetTickCount64()-stamp>155)return;
         card=active;}
        if(!card)return;
        auto p=uploaded==card?nullptr:card->rgba.data();
        if(out(ctx,p,unsigned(card->rgba.size()))){
            uploaded=card;
        }
    }
};
}
