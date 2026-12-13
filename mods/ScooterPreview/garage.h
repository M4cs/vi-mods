#pragma once
#include "catalog.h"
#include <optional>
#include <iomanip>

namespace scooter {
struct Equipment {
    Word kit=0;
    vector<Word> parts;
    // Primary, secondary, third, accent. RGB zero is a valid black finish.
    array<Word,4> paint{invalid,invalid,invalid,invalid};
    bool operator==(const Equipment&)const=default;
    string recipe()const{
        ostringstream text;
        text<<"v1 "<<hex<<setfill('0')<<setw(8)<<kit;
        for(auto color:paint)text<<" "<<setw(8)<<color;
        for(auto item:parts)text<<" "<<setw(8)<<item;
        return text.str();
    }
    wstring fingerprint()const{
        uint64_t hash=14695981039346656037ULL;
        for(unsigned char c:recipe())hash=(hash^c)*1099511628211ULL;
        wchar_t buf[20]{};
        swprintf_s(buf,L"%016llX",hash);
        return buf;
    }
};

// Scarlett 1.0.2.1. Read the inputs to the game's stored-setup builder.
// No setup allocation, native calls, game writes or spawning on the UI worker.
struct Garage {
    Addr records=0,db=0,kits=0,items=0,colors=0;
    static Garage from(Addr base){
        constexpr array<uint8_t,9> setup={0x56,0x57,0x44,0x8b,0x15,0xd3,0xa5,0xfc,0x07};
        if(at<array<uint8_t,9>>(base+0x24ef650)!=setup)return {};
        return {base+0xa4b9c2c,at<Addr>(base+0xab83ec0),at<Addr>(base+0xa922f20),
                at<Addr>(base+0xab83eb8),at<Addr>(base+0xa922f70)};
    }
    // The sorted, clean catalogs contain 32-bit offsets relative to the item DB.
    Addr find(Addr catalog,Word id)const{
        if(!db||!catalog||!id||id==invalid||at<uint8_t>(catalog+32)!=1||at<uint8_t>(catalog+33,1))return 0;
        auto offsets=at<Addr>(catalog+24);
        Word lo=0,hi=at<Word>(catalog+20);
        if(!offsets||hi>1000000)return 0;
        while(lo<hi){
            Word i=lo+(hi-lo)/2;
            auto offset=at<Word>(offsets+4*i);
            if(!offset)return 0;
            auto obj=db+offset;
            Word hash=at<Word>(obj+32);
            if(hash==id)return at<uint8_t>(obj+25)==1?obj:0;
            if(hash<id)lo=i+1;else hi=i;
        }
        return 0;
    }
    // Same trait index and byte order as _GET_PURCHASABLE_PAINT_RGB.
    Word rgb(Addr item)const{
        if(!(at<Word>(item+0x58)&8))return invalid;
        auto count=at<Word>(item+0x2c);
        Word first=at<uint8_t>(item+0x70),skip=at<uint8_t>(item+0x71);
        auto kinds=at<Addr>(item+0x50),traits=at<Addr>(item+0x30);
        if(!kinds||!traits||count>256||first>=count)return invalid;
        for(Word i=0;i<count-first;i++){
            if(at<Word>(kinds+4*(skip+i))!=3)continue;
            auto trait=at<Addr>(traits+8*(first+i));
            auto meta=at<Addr>(trait+16);
            auto key=at<Word>(meta+20);
            if(!key)key=at<Word>(meta+24);
            auto paint=at<Addr>(find(colors,key)+16);
            Word packed=0;
            if(paint&&copyAt(paint+20,packed))
                return ((packed&255)<<16)|(packed&0xff00)|((packed>>16)&255);
        }
        return invalid;
    }
    bool resolve(Equipment& result,uint64_t model)const{
        auto kit=at<Addr>(find(kits,result.kit)+16);
        if(!model||!kit||at<uint64_t>(kit+24)!=model||result.parts.empty())return false;
        constexpr Word slots[]={0xfdb508cb,0x96853611,0x5a3d8325,0x32a87bf6};
        sort(result.parts.begin(),result.parts.end());
        result.parts.erase(unique(result.parts.begin(),result.parts.end()),result.parts.end());
        unsigned known=0;
        for(Word id:result.parts){
            auto item=find(items,id);
            if(!item)continue;
            ++known;
            auto slot=at<Word>(at<Addr>(item+16)+12);
            for(int k=0;k<4;k++)if(slot==slots[k])result.paint[k]=rgb(item);
        }
        return known>0;
    }
    optional<Equipment> read(const Selection& sel)const{
        if(!records||!sel)return {};
        auto count=at<Word>(records);
        auto list=at<Addr>(records+4);
        if(!count||count>1024||!list)return {};
        for(Word i=0;i<count;i++){
            auto row=at<Addr>(list+i*8);
            if(!row||at<Word>(row+16,invalid)!=sel.vehicle)continue;
            Equipment e;
            e.kit=at<Word>(row+24);
            Word size=at<Word>(row+36);
            auto data=at<Addr>(row+40);
            if(!size||size>1024||size>at<Word>(row+32)||!data)return {};
            e.parts.resize(size);
            auto copy=[&](vector<Word>& dst){
                return data>=0x10000&&data<=0x7fffffffffff-size*4 &&
                    ReadProcessMemory(GetCurrentProcess(),(void*)data,dst.data(),size*4,nullptr);
            };
            if(!copy(e.parts))return {};
            auto original=e.parts;
            if(!resolve(e,sel.model))return {};
            vector<Word> again(size);
            if(!copy(again)||original!=again||at<Word>(records)!=count||at<Addr>(records+4)!=list||
               at<Addr>(list+i*8)!=row||at<Word>(row+16,invalid)!=sel.vehicle||at<Word>(row+24)!=e.kit||
               at<Word>(row+36)!=size||at<Addr>(row+40)!=data)return {};
            return e;
        }
        return {};
    }
};
}
