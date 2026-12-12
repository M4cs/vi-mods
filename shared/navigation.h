#pragma once
#include <cstdint>
// Shared POD drawing ABI. ImGui lists and allocator state stay inside Coastline.
namespace nav {
struct P {float x=0,y=0;};
using C=uint32_t;
struct Canvas {
    float w,h,dt;
    bool busy;
    unsigned buttons;
    void (*triangle)(P,P,P,C,C,C);
    void (*line)(P,P,float,C);
    void (*box)(P,P,C,float);
    void (*label)(P,const char*,float,C,float,bool);
};
using Frame=bool (*)(const Canvas*);
}
