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
static bool rendering=false,cinema=false,overridden=false;
static int activations=0;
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
        case CAMERA::CREATE_CAMERA_WITH_PARAMS:
            if(ctx->arg_count==8&&ctx->args[0]==0x019286A9u){ctx->returns[0]=12;++created;}
            break;
        case CAMERA::IS_CAM_RENDERING:ctx->returns[0]=rendering&&!overridden;break;
        case CAMERA::DOES_CAM_EXIST:ctx->returns[0]=created>deleted;break;
        case CAMERA::SET_CAM_COORD:if(ctx->arg_count==4&&ctx->args[0]==12&&!ctx->args[3])++changes;break;
        case CAMERA::RENDER_SCRIPT_CAMS:rendering=ctx->args[0]!=0;if(rendering)++activations;break;
        case CAMERA::DESTROY_CAM:++deleted;break;
        case MISC::GET_GAME_TIMER:{static int time=0;ctx->returns[0]=time+=16;break;}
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
    REQUIRE(!tick().live&&c.widescreen);
    keys[VK_SHIFT]=SHORT(0x8000);
    tick('H');REQUIRE(!c.widescreen);
    tick();tick('H');REQUIRE(c.widescreen);
    keys[VK_SHIFT]=0;
    REQUIRE(tick(VK_F11).live&&created==1&&rendering&&changes>=1);
    REQUIRE(tick(VK_TAB).mode==Chase);
    REQUIRE(tick('K').marks.size()==1);
    REQUIRE(tick(VK_OEM_6).time==1);
    REQUIRE(tick('K').marks.size()==2);
    REQUIRE(tick(VK_SPACE).running);
    tick();
    keys[VK_SHIFT]=SHORT(0x8000);
    REQUIRE(tick(VK_SPACE).running&&ed.exportFrom==now);
    keys[VK_SHIFT]=0;
    foreground=false;REQUIRE(!tick().live&&!rendering&&deleted==1&&!ed.exportFrom);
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
    Take parked;
    std::istringstream valid("fade 1 2\n0 0 -5 0 0 0 0 30\n3 5 0 0 0 0 1.57 31\n");
    REQUIRE(parked.parse(valid,0xfade));
    parked.running=true;
    REQUIRE(parked.sample(.25f).valid()&&DirectorRideHeightV1(0xfade)&&!DirectorRideHeightV1(0x1234));
    parked.sample(1.f);
    REQUIRE(!DirectorRideHeightV1(0xfade));
    parked.stop();
    for(auto text:{"fade 0 2 0 0 0 0 0 0 0 30 26 0 0 0 0 0 0 30","1 0 2","fade 0 65","fade -1 2"}){
        std::istringstream invalid(text);
        REQUIRE(!parked.parse(invalid,0xfade));
    }
    overridden=true;
    REQUIRE(tick(VK_F11).live);
    int initial=activations;
    for(unsigned i=0;i<145;++i)tick();
    REQUIRE(activations>initial&&!ed.camera.active()&&!rendering&&created==deleted);
    return 0;
}
