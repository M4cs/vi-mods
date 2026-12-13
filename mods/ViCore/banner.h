#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace coast::banner {
// Detect a line of bright glyphs against a darker panel. No OCR, storage or
// screen capture. Coordinates below are in roughly 1080p UI pixels.
struct Line {
    int x=0,y=0,score=0;
};
struct Watch {
    bool requested=false;
    Line last{};
    uint64_t seen=0,until=0;

    void observe(Line line,uint64_t now){
        if(!line.score)return;
        // Require two observations in the same place. Consecutive messages
        // can move the block while an earlier one is still on screen.
        if((last.score && now-seen<=240 && std::abs(last.y-line.y)<=6 && std::abs(last.x-line.x)<=48)
            ||now<until)
            until=now+1100;
        last=line;
        seen=now;
    }
};
// Owned exclusively by the overlay recording thread. Other DLLs using the
// shared renderer never request sampling.
inline Watch watch;

inline Line findLine(const uint8_t* data,int width,int height,int stride,bool tenBit){
    constexpr int W=448,H=272;
    if(!data||width<200||height<120||stride<width*4)return {};
    // Keep the same thresholds for 720p, 1080p and high-DPI render targets.
    std::array<int,W> columns{};
    for(int i=0;i<W;i++)columns[i]=i*width/W;
    std::array<int,H> first{},runs{};
    for(int j=0;j<H;j++){
        auto row=reinterpret_cast<const uint32_t*>(data+size_t(j*height/H)*stride);
        int start=-1,background=-99,group=-1,tail=-100,count=0;
        for(int i=0;i<W;i++){
            const uint32_t p=row[columns[i]];
            int a,b,c;
            if(tenBit){a=(p>>2)&255;b=(p>>12)&255;c=(p>>22)&255;}
            else {a=p&255;b=(p>>8)&255;c=(p>>16)&255;}
            // Red and blue are interchangeable for RGBA and BGRA surfaces.
            int lo=std::min({a,b,c}),hi=std::max({a,b,c});
            if(lo>=167&&hi-lo<65){
                if(start<0&&i-background<=3)start=i;
                continue;
            }
            if(hi>119)continue;
            if(start>=0&&i-start<=8&&i-start>=1){
                if(start-tail>23||start-group>195){group=start;count=0;}
                tail=i;
                ++count;
                if(count>runs[j] && i-group>=35){
                    runs[j]=count;
                    first[j]=group;
                }
            }
            background=i;
            start=-1;
        }
    }
    Line best{};
    for(int y=3;y<H-6;y++){
        if(runs[y]<7)continue;
        int matched=0,score=0;
        for(int j=y;j<std::min(H,y+14);j++){
            if(runs[j]<6 || std::abs(first[y]-first[j])>40)continue;
            ++matched;
            score+=std::min(18,runs[j]);
        }
        // Ignore isolated specular edges, lane markings and tall railings.
        if(matched<5||score<40||score<=best.score)continue;
        auto similar=[&](int j){
            return j>=0&&j<H&&runs[j]>=6&&std::abs(first[y]-first[j])<20;
        };
        int top=y,bottom=y;
        while(top>0&&similar(top-1))--top;
        while(bottom+1<H&&similar(bottom+1))++bottom;
        if(bottom-top>=22)continue;
        best={first[y],y,score};
    }
    return best;
}
}
