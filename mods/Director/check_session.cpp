#include "capture.h"
#include "controller.h"
#include <vise_game.hpp>
#include <bit>
#include <iostream>
static SHORT keys[256]{};
static bool foreground=true;
static DWORD fakePid(HWND,DWORD* pid){return *pid=foreground?GetCurrentProcessId():0;}
static SHORT fakeKey(int vk){return keys[vk];}
static DWORD fakeController(DWORD,XINPUT_STATE*){return ERROR_DEVICE_NOT_CONNECTED;}
#define GetAsyncKeyState fakeKey
#define GetWindowThreadProcessId fakePid
#define XInputGetState fakeController
#include "director.cpp"
using namespace director;
#define REQUIRE(x) do{if(!(x)){std::cerr<<"Director session failure at "<<__LINE__<<"\n";return 1;}}while(0)
static int created=0,deleted=0,changes=0;
static bool rendering=false,cinema=false;
static vise_status_t VISE_CALL invoke(void*,uint64_t hash,vise_native_ctx_v1* ctx){
    auto f=[](float v){return uint64_t(std::bit_cast<uint32_t>(v));};
    ctx->return_count=4;
    switch(hash){
        case PLAYER::PLAYER_PED_ID:ctx->returns[0]=7;break;
        case ENTITY::GET_ENTITY_COORDS:ctx->returns[0]=f(5)|f(10)<<32;break;
        case CAMERA::GET_GAMEPLAY_CAM_COORD:ctx->returns[0]=f(5)|f(6)<<32;ctx->returns[1]=f(2);break;
        case CAMERA::GET_GAMEPLAY_CAM_FOV:ctx->returns[0]=f(51);break;
        case CAMERA::IS_GAMEPLAY_CAM_RENDERING:ctx->returns[0]=!rendering;break;
        case ANIMSCENE::_IS_CUTSCENE_PLAYING:ctx->returns[0]=cinema;break;
        case CAMERA::CREATE_CAMERA:ctx->returns[0]=12;++created;break;
        case CAMERA::DOES_CAM_EXIST:ctx->returns[0]=created>deleted;break;
        case CAMERA::SET_CAM_COORD:if(ctx->arg_count==4&&ctx->args[0]==12)++changes;break;
        case CAMERA::RENDER_SCRIPT_CAMS:rendering=ctx->args[0]!=0;break;
        case CAMERA::DESTROY_CAM:++deleted;break;
        case MISC::GET_GAME_TIMER:ctx->returns[0]=GetTickCount64();break;
        default:break;
    }
    return VISE_OK;
}
int main(){
    vise_host_api_v1 host{};
    host.size=sizeof host;host.invoke_native=invoke;
    host.query_capability=[](void*,vise_str_view_t,int32_t* ready)->vise_status_t{*ready=1;return VISE_OK;};
    Capture c;Editor ed;ed.pathRead=true;
    U now=1000;
    auto tick=[&](int vk=0){
        keys[vk]=SHORT(0x8000);now+=16;
        auto s=ed.tick(&host,false,c,now);keys[vk]=0;return s;
    };
    REQUIRE(!tick().live);
    REQUIRE(tick(VK_F11).live&&created==1&&rendering&&changes>=2);
    REQUIRE(tick(VK_TAB).mode==Chase);
    REQUIRE(tick('K').marks.size()==1);
    REQUIRE(tick(VK_OEM_6).time==1);
    REQUIRE(tick('K').marks.size()==2);
    REQUIRE(tick(VK_SPACE).running);
    foreground=false;REQUIRE(!tick().live&&!rendering&&deleted==1);
    foreground=true;REQUIRE(tick(VK_F11).live);
    cinema=true;REQUIRE(!tick().live&&!rendering&&deleted==2);
    cinema=false;
    for(U i=0;i<60;++i)c.buffer.push(std::make_shared<Frame>(Frame{i*33,640,360}));
    keys[VK_SHIFT]=SHORT(0x8000);
    REQUIRE(tick(VK_F12).review);keys[VK_SHIFT]=0;
    REQUIRE(tick(VK_RIGHT).time>0);
    REQUIRE(tick('I').in>0);
    REQUIRE(tick(VK_SPACE).running);
    REQUIRE(!tick(VK_BACK).review&&!c.review);
    return 0;
}
