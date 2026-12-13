#pragma once
#include "photo.h"
namespace scooter {
// Only bind on a confirmation edge in the vehicle list. Discard a request
// when focus changes, the player backs out, or enters another model.
struct Delivery {
    Selection focus{}, order{};
    uint64_t lastFocus{}, pressed{}, initial{}, ride{}, since{}, retry{};
    bool held{}, departed{};
    void clear(){order={};ride=since=retry=0;departed=false;}
    bool poll(Selection selected,bool list,bool accept,bool cancel,preview_gpu::Drive d,uint64_t now){
        bool press=accept&&!held;
        held=accept;
        if(selected){focus=selected;lastFocus=now;}
        if(cancel || (order && (now-pressed>180000 || (selected&&selected!=order))))clear();
        if(cancel){focus={};return false;}
        if(press && focus && (selected || now-lastFocus<180)){
            clear();order=focus;pressed=now;initial=d.ride;
        }
        if(!order)return false;
        if(list){
            if(!departed && now-pressed>12000)clear();
            return false;
        }
        if(now-lastFocus<300)return false;
        departed=true;
        if(!d.ride||d.ride==initial){ride=0;return false;}
        if(d.model!=order.model){clear();return false;}
        if(ride!=d.ride){ride=d.ride;since=now;}
        if(now-since<1150 || now<retry)return false;
        retry=now+1000;
        return true;
    }
};
}
