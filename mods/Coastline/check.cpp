#include "runtime.cpp"
#include "../ViCore/host.cpp"
#include "hologram.h"
#include <iostream>
#include "../Fitment/menu.h"
#include "../Director/timeline.h"
#include <objidl.h>
#include <gdiplus.h>
#pragma comment(lib,"gdiplus.lib")
using namespace coast;
#define REQUIRE(q) do{if(!(q)){std::cerr<<__LINE__<<" failed: " #q "\n";exit(2);}}while(0)
static U id(std::string_view name){
    for(auto c:cars)if(c.model==name)return c.id;
    return 0;
}
static bool routeSet=true,mission=true,renderRoute=true;
static int fakePoints=0;
static bool atWheel=true,alert=false,phoneUp=false,typing=false;
static int phoneMode=0;
static vise_status_t fake(void* key,vise::core::NativeCallContext& ctx)noexcept{
    ctx.return_count=4; // Match the live bridge, including the high half of entity handles.
    auto vec=[&](float x,float y,float z=0){
        ctx.set_return_u64(uint64_t(std::bit_cast<uint32_t>(x)) | (uint64_t(std::bit_cast<uint32_t>(y))<<32));
        ctx.set_return_f32(z,1);
    };
    switch(U(key)){
        case MAP::IS_WAYPOINT_ACTIVE:ctx.set_return_i32(routeSet);break;
        case PATH::_HAS_ROUTE_IN_GPS_SLOT:ctx.set_return_i32(mission&&ctx.arg_u64(0)==2);break;
        case PATH::_GET_RENDER_ROUTE_IN_GPS_SLOT:ctx.set_return_i32(renderRoute);break;
        case PATH::_GET_POINTS_COUNT_OF_ROUTE_IN_GPS_SLOT:ctx.set_return_i32(routeSet||mission?4:0);break;
        case MAP::_GET_ACTIVE_WAYPOINT_COORDS:vec(144,115);break;
        case CAMERA::GET_GAMEPLAY_CAM_ROT:vec(0,0);break;
        case ENTITY::GET_ENTITY_COORDS:vec(100,110);break;
        case PATH::_GET_POINT_OF_ROUTE_IN_GPS_SLOT:{
            REQUIRE(ctx.arg_u64(0)==(routeSet?0:2));
            const int i=*reinterpret_cast<int*>(ctx.arg_u64(1));
            auto out=reinterpret_cast<float*>(ctx.arg_u64(2));
            REQUIRE(i>=0&&i<4&&!(uintptr_t(out)%16));
            // The target comes first to exercise reverse-ordered GPS data.
            constexpr nav::P pts[]={{144,115},{114,115},{100,115},{100,104}};
            out[0]=pts[i].x;out[1]=pts[i].y;out[2]=0;out[3]=0;
            ++fakePoints;ctx.set_return_i32(1);break;
        }
        case PLAYER::PLAYER_PED_ID:ctx.set_return_u64(12);break;
        case PED::GET_VEHICLE_PED_IS_USING:ctx.set_return_u64(16);break;
        case VEHICLE::GET_PED_IN_VEHICLE_SEAT:ctx.set_return_u64(atWheel?12:11);break;
        case PED::IS_PED_SITTING_IN_ANY_VEHICLE:ctx.set_return_i32(1);break;
        case VEHICLE::_GET_CURRENT_MOD_ITEM_IN_SLOT_ON_VEHICLE:
            ctx.set_return_i32(ctx.arg_u64(2)==0xfdb508cb?543:0);break;
        case VEHICLE::_GET_PURCHASABLE_PAINT_RGB:
            REQUIRE(ctx.arg_u64(0)==543);
            *reinterpret_cast<int*>(ctx.arg_u64(1))=0x11;
            *reinterpret_cast<int*>(ctx.arg_u64(2))=0x77;
            *reinterpret_cast<int*>(ctx.arg_u64(3))=0x99;
            ctx.set_return_i32(1);break;
        case ENTITY::GET_ENTITY_MODEL:ctx.set_return_u64(id("emerus"));break;
        case ENTITY::GET_ENTITY_SPEED:ctx.set_return_f32(20.f);break;
        case VEHICLE::GET_VEHICLE_ENVEFF_SCALE:ctx.set_return_f32(3425.f);break;
        case VEHICLE::GET_VEHICLE_ENGINE_HEALTH:ctx.set_return_f32(.5f);break;
        case VEHICLE::_GET_VEHICLE_PETROL_CAPACITY_AND_LEVEL:
            *reinterpret_cast<float*>(ctx.arg_u64(2))=50;
            *reinterpret_cast<float*>(ctx.arg_u64(3))=5;break;
        case VEHICLE::_IS_VEHICLE_ANY_TYRE_BURST:
        case VEHICLE::IS_VEHICLE_IN_BURNOUT:ctx.set_return_i32(1);break;
        case HUD::_IS_UI_MESSAGE_QUEUE_EMPTY:ctx.set_return_i32(!alert);break;
        case MOBILE::_IS_PED_MOBILE_PHONE_ACTIVE:ctx.set_return_i32(phoneUp);break;
        case MOBILE::_GET_PLAYER_MOBILE_PHONE_MODE:ctx.set_return_i32(phoneMode);break;
        case PED::IS_PED_RUNNING_MOBILE_PHONE_TASK:ctx.set_return_i32(typing&&ctx.arg_u64(2));break;
        default:ctx.set_return_i32(0);
    }
    return VISE_OK;
}
static void check(const wchar_t* exe){
    using namespace vise::core;
    auto profile=parse_profile_json(profileJSON);
    auto db=parse_native_map_json(nativeJSON);
    REQUIRE(profile.error==ProfileError::none);
    REQUIRE(db.error==NativeMapError::none && db.entries.size()==55);
    XINPUT_GAMEPAD p{};
    p.wButtons=XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_DPAD_LEFT;
    REQUIRE(decode(p)==(Accept|Left));
    p.wButtons=XINPUT_GAMEPAD_B;p.sThumbLY=20500;
    REQUIRE(decode(p)==(Cancel|Up));
    Repeat rep;
    REQUIRE(!rep.edges(Accept,0) && !rep.edges(Accept,500));
    REQUIRE(!rep.edges(0,550) && rep.edges(Down,610)==Down && !rep.edges(Down,660));
    REQUIRE(rep.edges(Down,1000)==Down && !rep.edges(Down,1020));
    REQUIRE(rep.edges(Cancel,1070)==Cancel);
    puts("Controller edges, hold repeat and stick checks passed.");
    if(exe){
        // Only read the known game file as data. Never execute a mapped instruction.
        std::ifstream file(exe,std::ios::binary);
        auto& p=profile.profile;
        std::vector<unsigned char> bytes(p.pe_image_size);
        file.read((char*)bytes.data(),4096);REQUIRE(file);
        auto* dos=(IMAGE_DOS_HEADER*)bytes.data();
        REQUIRE(dos->e_magic==IMAGE_DOS_SIGNATURE && dos->e_lfanew<1024 && dos->e_lfanew>0);
        auto* pe=(IMAGE_NT_HEADERS64*)(bytes.data()+dos->e_lfanew);
        REQUIRE(pe->Signature==IMAGE_NT_SIGNATURE && pe->FileHeader.TimeDateStamp==p.coff_timestamp &&
                pe->OptionalHeader.SizeOfImage==bytes.size() && pe->FileHeader.NumberOfSections<60);
        auto* sec=IMAGE_FIRST_SECTION(pe);
        for(int i=0;i<pe->FileHeader.NumberOfSections;i++,sec++){
            if(!sec->SizeOfRawData)continue;
            REQUIRE(U(sec->VirtualAddress)+sec->SizeOfRawData<=bytes.size());
            file.seekg(sec->PointerToRawData);
            file.read((char*)&bytes[sec->VirtualAddress],sec->SizeOfRawData);
            REQUIRE(file);
        }
        auto base=U(bytes.data());
        REQUIRE(code_bytes_match(bytes.data()+p.script_tick->rva,p.script_tick->prologue));
        for(const auto& n:db.entries){
            if(!n.rva || !verify_gta6_native_handler(bytes.data()+*n.rva,base,p.pe_image_size,n.hash)){
                std::cerr<<n.name<<" handler mismatch\n";exit(3);
            }
        }
        std::string issue;
        auto ranges=game_code_ranges(base,p.pe_image_size,issue);
        auto ctx=locate_in_game(p.script_context->locate,base,p.pe_image_size,ranges);
        REQUIRE(ctx.ok && ctx.rva(script_context_locate_step).has_value());
        const unsigned char storage[]={0x56,0x57,0x44,0x8b,0x15,0xd3,0xa5,0xfc,0x07};
        REQUIRE(!memcmp(bytes.data()+0x24ef650,storage,sizeof storage));
        configure(GetModuleHandle(nullptr),base);REQUIRE(transmission&&customization&&powertrain);
        transmission=false;
        puts("Profile, script context, script tick, gearbox checks and 55/55 native identities matched.");
    }
    NativeRegistry reg;
    for(auto& e:db.entries)REQUIRE(reg.register_native(e.hash,fake,(void*)e.hash,e.name)==VISE_OK);
    vise::offline::Core core(nullptr,nullptr,true);
    core.set_native_registry(&reg);
    vise::offline::Core::Plugin plugin(core);
    REQUIRE(plugin.start(coast::start)==VISE_OK);
    REQUIRE(core.dispatch(.02)==VISE_OK);
    std::cout<<"Mock telemetry "<<int(latest.face)<<" rpm="<<latest.rpm<<" m/s="<<latest.speed<<" lamps="<<lamps(latest,10)<<"\n";
    REQUIRE(latest.primary==0x117799&&latest.secondary==0xffffffff);
    REQUIRE(fakePoints==4 && navigationFrame.load());
    ImGui::CreateContext();
    auto& io=ImGui::GetIO();io.DisplaySize={1920,1080};io.IniFilename=nullptr;io.DeltaTime=1.f/30;
    fonts();bindFonts();io.Fonts->Build();
    auto frame=[&](){
        ImGui::NewFrame();
        renderNavigation(false);
        auto d=ImGui::GetForegroundDrawList();
        int n=d->VtxBuffer.Size;float x0=1920,y0=1080,x1=0,y1=0;
        for(auto& v:d->VtxBuffer){
            x0=std::min(x0,v.pos.x);x1=std::max(x1,v.pos.x);
            y0=std::min(y0,v.pos.y);y1=std::max(y1,v.pos.y);
        }
        ImGui::Render();
        if(n){REQUIRE(n>200&&x0>870&&x1<1050&&y0>40&&y1<195);}
        return n;
    };
    // Load the actual dashboard as a consumer of the test host's ImGui context.
    {
        auto module=LoadLibraryW(L"Coastline.dll");REQUIRE(module);
        auto dash=reinterpret_cast<Dashboard>(GetProcAddress(module,"CoastlineDrawV1"));REQUIRE(dash);
        ImGuiMemAllocFunc alloc; ImGuiMemFreeFunc release;void* ctx;
        ImGui::GetAllocatorFunctions(&alloc,&release,&ctx);
        bool watch=false;
        auto data=latest;data.time=GetTickCount64();
        ImGui::NewFrame();
        dash(ImGui::GetCurrentContext(),alloc,release,ctx,&data,sizeof(data),0,&watch);
        REQUIRE(ImGui::GetForegroundDrawList()->VtxBuffer.Size>100);
        ImGui::Render();
        puts("Coastline rendered across the shared ViCore ABI.");
    }
    REQUIRE(frame()>0);
    routeSet=false;REQUIRE(core.dispatch(.02)==VISE_OK);
    REQUIRE(fakePoints==8&&frame()>0);
    renderRoute=false;REQUIRE(core.dispatch(.02)==VISE_OK);
    REQUIRE(fakePoints==8);
    mission=false;
    for(int i=0;i<15;i++)frame();
    REQUIRE(frame()==0);ImGui::DestroyContext();
    nav::Path path;path.add({0,0});path.add({0,30});path.add({0,30});path.add({60,30});
    REQUIRE(path.count==3);
    REQUIRE(fabsf(path.aim({0,1},0,1,1,true).turn)<.001f);
    REQUIRE(path.aim({0,25},0,22,1,true).turn>1.2f);
    REQUIRE(path.aim({0,25},0,1,1,true).turn<1.f);
    REQUIRE(fabsf(path.aim({10,30},-nav::pi/2,22,1,true).turn)<.001f);
    REQUIRE(!path.aim({59,30},0,2,1,true).valid&&!path.aim({-180,55},0,0,1,true).valid);
    nav::Motion turn;turn.advance({0,3.13f,true},.016f,.12f);
    turn.advance({0,-3.13f,true},.016f,.12f);REQUIRE(fabsf(turn.az)>3.12f);
    puts("Meridian DLL connected. Reversed GPS route, arrival, corner, look-ahead, yaw, seam and fade checks passed.");
    REQUIRE(latest.face==Sport && latest.rpm==3425 && latest.speed==20 && lamps(latest,10)==15);
    {
        auto old=latest;
        U model=0,ride=0;
        bool parked=false;
        auto canCapture=[&](){return ViDriveV1(&model,&ride,&parked)&&parked;};
        latest.time=GetTickCount64();
        REQUIRE(!canCapture()&&model==id("emerus")&&ride!=0);
        latest.speed=0;REQUIRE(canCapture());
        latest.phone=true;REQUIRE(!canCapture());latest.phone=false;
        latest.firstPerson=true;REQUIRE(!canCapture());latest.firstPerson=false;
        latest.queue=true;REQUIRE(!canCapture());latest.queue=false;
        latest.cinema=true;REQUIRE(!canCapture());latest.cinema=false;
        latest.time-=400;REQUIRE(!canCapture());
        latest=old;
    }
    REQUIRE(velocity(20,true)==72 && velocity(20,false)==45);
    PauseClock timer;
    REQUIRE(!timer.paused(12,500)&&timer.paused(12,670)&&!timer.paused(13,700));
    REQUIRE(cluster(id("elegy"),Retro)==Tuner && cluster(id("emerus"),Sport)==Track);
    REQUIRE(cluster(id("elegy"),Retro,true)==Digital && cluster(id("dominatorbuggy"),Utility)==Trail);
    REQUIRE(nitrous(50,100)==.5f&&nitrous(0,100)==0&&nitrous(1,0)<0&&nitrous(120,100)<0);
    Sample turbo;Spool spool;
    turbo.ride=2;turbo.time=100;turbo.speed=10;turbo.gear=2;turbo.rpm=6000;
    REQUIRE(spool.update(turbo)==0);
    for(int j=0;j<10;j++){turbo.time+=50;turbo.speed+=.4f;spool.update(turbo);}
    REQUIRE(spool.pressure>15&&spool.pressure<=20);
    turbo.time+=50;turbo.gear=3;REQUIRE(spool.update(turbo)<11);
    turbo.ride++;REQUIRE(spool.update(turbo)==0);
    Settings cfg;
    cfg.large=1;cfg.size=150;
    for(int corner=0;corner<4;corner++){
        cfg.corner=corner;
        auto pos=placement(cfg,1920,1080,1.08f);
        REQUIRE(pos.x>=0&&pos.y>=0&&pos.x+382*1.62f<=1920&&pos.y+240*1.62f<=1080);
    }
    cfg={};
    REQUIRE(cfg.backdrop==30);
    auto xy=placement(cfg,1920,1080,1.08f);
    cfg.offsetX=-60;cfg.offsetY=16;
    auto ab=placement(cfg,1920,1080,1.08f);
    REQUIRE(ab.x<xy.x&&ab.y>xy.y);
    cfg.offsetX=1600;cfg.offsetY=1000;
    ab=placement(cfg,1920,1080,1.08f);
    REQUIRE(ab.x+216*1.08f<=1920.01f&&ab.y+118*1.08f<=1080.01f);
    cfg={};
    Visibility show;
    auto visible=[&](){core.dispatch(.02);return show.visible(latest,cfg,latest.time);};
    REQUIRE(visible());alert=true;core.dispatch(.02);alert=false;
    REQUIRE(!visible()); // queue pulse between frames
    REQUIRE(!show.visible(latest,cfg,latest.time+2400)); // stale telemetry
    auto fresh=[&](U when){auto copy=latest;copy.time=when;return show.visible(copy,cfg,when);};
    REQUIRE(!fresh(latest.quietUntil-1)&&fresh(latest.quietUntil));
    alerts={};phoneUp=true;REQUIRE(!visible());phoneUp=false;
    REQUIRE(!visible()&&!fresh(latest.time+1500)&&fresh(latest.time+3000));
    alerts={};typing=true;REQUIRE(!visible()&&latest.phone);
    typing=false;REQUIRE(!visible());alerts={};REQUIRE(visible());
    phoneMode=2;REQUIRE(!visible());REQUIRE(fresh(latest.time+3200));
    cfg.hide=0;REQUIRE(visible());
    REQUIRE(show.visible(latest,cfg,latest.time,latest.time+5000));
    puts("Phone task, typing, mode switch, missed queue pulse, hang-up and auto-hide override passed.");
    atWheel=false;REQUIRE(!visible() && latest.face==Hidden);
    plugin.stop();
    Sample s{};
    REQUIRE(lamps(s,10)==0 && tank(0,0)<0);
    s.health=.5001f;s.fuel=.101f;REQUIRE(!lamps(s,10));
    s.health=.5f; REQUIRE(lamps(s,10)==Engine);
    s.health=1;s.fuel=.1f; REQUIRE(lamps(s,10)==Gas);
    s.fuel=1;s.popped=true; REQUIRE(lamps(s,10)==Pressure);
    s.popped=false;s.slip=true; REQUIRE(lamps(s,10)==Traction);
    REQUIRE(identify(id("phoenix"),false,false)==Classic);
    REQUIRE(identify(id("ruiner"),false,false)==Retro);
    REQUIRE(identify(id("bison"),false,false)==Utility);
    REQUIRE(identify(id("sanchez"),false,false)==Moto);
    REQUIRE(identify(id("jubilee"),false,false)==Modern);
    REQUIRE(identify(id("bmx"),false,false)==Hidden);
    REQUIRE(identify(1,true,false)==Moto && identify(1,false,true)==Modern && identify(1,false,false)==Hidden);
    REQUIRE(selectedGear(0,1,0,6)==-1 && selectedGear(1,1,0,6)==1 && selectedGear(5,1,0,6)==5);
    REQUIRE(selectedGear(1,2,0,5)==0 && selectedGear(7,1,0,7)==unknown);
    Grip gripTest;s.gear=2;s.speed=s.forward=12;s.rpm=2400;s.time=500;
    REQUIRE(!gripTest.update(s,false,true));s.time+=500;REQUIRE(!gripTest.update(s,false,true));
    s.rpm=4100;s.time+=20;REQUIRE(!gripTest.update(s,false,true));s.time+=150;
    REQUIRE(gripTest.update(s,false,true));s.time+=500;s.gear=3;REQUIRE(!gripTest.update(s,false,true));
    puts("Mock script thread, driver gating, alerts, units, gear, model selection and traction checks passed.");
}
// Software preview of the same draw lists used by DirectX, with an alpha font atlas.
static void preview(bool settings=false,bool large=false,bool needles=false){
    constexpr int W=1560;const int H=large&&!settings?1770:1050;
    ImGui::CreateContext();
    ImGuiIO& io=ImGui::GetIO();io.BackendFlags|=ImGuiBackendFlags_RendererHasVtxOffset;io.IniFilename=nullptr;io.DisplaySize={float(W),float(H)};
    fonts();bindFonts();unsigned char* atlas=nullptr;int tw,th;
    io.Fonts->GetTexDataAsAlpha8(&atlas,&tw,&th);
    ImGui::NewFrame();
    auto d=ImGui::GetForegroundDrawList();
    auto label=[&](int font,float size,float x,float y,const char* str,ImU32 c){
        d->AddText(io.Fonts->Fonts[font],size,{x,y},c,str);
    };
    Settings layout;layout.large=large;layout.analog=needles;
    if(settings){
        menu(layout,11,56,56,1.26f,true,true,"Lamp test");
        Sample s{};s.face=Modern;s.speed=30.8f;s.gear=4;s.rpm=4620;
        s.boost=12;s.nos=.7f;paint(s,layout,803,345,1.8f,1,15,0);
    } else {
    label(3,59,54,25,"Coastline",0xffffffff);
    label(1,23,58,97,"DRIVING HUD     /     OFFLINE PREVIEW",0xffe4f982);
    label(1,23,1090,97,"F3    DASHBOARD SETTINGS",0xffe4f982);
    d->AddLine({56,146},{1504,146},0x48ffffff,1);
    for(int ix=0;ix<(large?12:6);ix++){
        int i=ix%6;
        Sample s{}; s.face=Face(i+1);
        s.gear=std::array{4,5,3,3,2,4}[i];
        s.speed=std::array{31.f,57.f,26.f,55.f,17.f,46.f}[i];
        s.limit=std::array{7000.f,8800.f,6000.f,7500.f,4800.f,13500.f}[i];
        s.rpm=std::array{3470.f,7630.f,3260.f,4890.f,2130.f,9230.f}[i];
        float x=50+507.f*(ix%3),y=182+(large?390.f:411.f)*(ix/3);
        if(large){
            constexpr Cluster styles[]={Tuner,Track,Heritage,Digital,Trail,Bike,City,GT,Muscle,Electric,Work,Tuner};
            layout.clusterStyle=styles[ix];
            if(ix==11){s.primary=0x042aa1;s.secondary=0xeb4684;s.speed=36;}
            if(ix==7)s.primary=0x055341;
            if(ix==2)s.primary=0x020202;
            if(ix==0){s.rpm=5780;s.speed=45;}
        }
        label(1,25,x+6,y,large?ix==11?"Tuner   /   Paint matched":clusterNames[layout.clusterStyle]:names[i+1],0xffded8d0);
        s.boost=std::array{6.f,18.f,4.f,12.f,7.f,15.f}[i];
        if(i%3!=2)s.nos=.82f-.09f*i;else s.fuel=.43f;
        paint(s,layout,x+(large?3.f:31.f),y+(large?52.f:74.f),large?1.14f:1.76f,1,std::array{0,8,1,2,4,15}[i],0);
    }
    }
    ImGui::Render();
    auto data=ImGui::GetDrawData();REQUIRE(data->TotalVtxCount>1000);
    std::vector<uint32_t> pixels(W*H);
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        int h=int(10*(1.f-float(y)/H));
        pixels[y*W+x]=0xff121820+h*0x010202;
    }
    for(auto list:data->CmdLists)for(const auto& cmd:list->CmdBuffer)
    for(unsigned i=cmd.IdxOffset;i<cmd.IdxOffset+cmd.ElemCount;i+=3){
        auto v=[&](int n){return list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[i+n]];};
        auto a=v(0),b=v(1),c=v(2);
        float x0=a.pos.x,y0=a.pos.y,x1=b.pos.x,y1=b.pos.y,x2=c.pos.x,y2=c.pos.y;
        float area=(y1-y2)*(x0-x2)+(x2-x1)*(y0-y2);if(fabsf(area)<1.e-5f)continue;
        for(int y=std::max(0,int(std::min({y0,y1,y2})));y<std::min(float(H),std::max({y0,y1,y2}));++y)
        for(int x=std::max(0,int(std::min({x0,x1,x2})));x<std::min(float(W),std::max({x0,x1,x2}));++x){
            float u=((y1-y2)*(x+.5f-x2)+(x2-x1)*(y+.5f-y2))/area;
            float z=((y2-y0)*(x+.5f-x2)+(x0-x2)*(y+.5f-y2))/area,w=1-u-z;
            if(u<0||z<0||w<0)continue;
            auto col=[&](int shift){return u*((a.col>>shift)&255)+z*((b.col>>shift)&255)+w*((c.col>>shift)&255);};
            float tx=std::clamp((a.uv.x*u+b.uv.x*z+c.uv.x*w)*tw-.5f,0.f,tw-1.01f);
            float ty=std::clamp((a.uv.y*u+b.uv.y*z+c.uv.y*w)*th-.5f,0.f,th-1.01f);
            auto tex=&atlas[int(ty)*tw+int(tx)];
            float fx=tx-int(tx),fy=ty-int(ty);
            float alpha=col(24)*((1-fy)*(tex[0]*(1-fx)+tex[1]*fx)+fy*(tex[tw]*(1-fx)+tex[tw+1]*fx))/65025.f;
            auto& pixel=pixels[y*W+x];uint32_t dst=0xff000000;
            for(int j:{0,8,16})dst|=uint32_t(std::clamp(.5f+col(16-j)*alpha+((pixel>>j)&255)*(1-alpha),0.f,255.f))<<j;
            pixel=dst;
        }
    }
    ULONG_PTR token{};Gdiplus::GdiplusStartupInput init;
    Gdiplus::GdiplusStartup(&token,&init,nullptr);
    {
        Gdiplus::Bitmap bmp(W,H,W*4,PixelFormat32bppARGB,(BYTE*)pixels.data());
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        REQUIRE(bmp.Save(settings?L"Menu.png":needles?L"Analog.png":large?L"Large.png":L"Preview.png",&png,nullptr)==Gdiplus::Ok);
    }
    Gdiplus::GdiplusShutdown(token);
    ImGui::DestroyContext();
}
static void reel(bool film){
    constexpr int W=960,H=480;
    ImGui::CreateContext();
    auto& io=ImGui::GetIO();io.BackendFlags|=ImGuiBackendFlags_RendererHasVtxOffset;io.IniFilename=nullptr;io.DisplaySize={float(W),float(H)};
    fonts();bindFonts();unsigned char* atlas=nullptr;int tw,th;
    io.Fonts->GetTexDataAsAlpha8(&atlas,&tw,&th);
    ULONG_PTR token{};Gdiplus::GdiplusStartupInput init;
    Gdiplus::GdiplusStartup(&token,&init,nullptr);
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    std::vector<uint32_t> pixels(W*H),base(W*H);
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        float u=float(y)/H,t=float(x)/W;
        float haze=expf(-2.f*(t-.8f)*(t-.8f)-5.f*(u-.96f)*(u-.96f));
        auto col=nav::blend(nav::rgb(13,18,39),nav::rgb(53,67,103),u);
        col=nav::blend(col,nav::rgb(152,82,121),haze*.67f);
        base[y*W+x]=0xff000000|((col&255)<<16)|(col&0xff00)|(col>>16);
    }
    FILE* file=film?fopen("motion.bgra","wb"):nullptr;
    nav::Motion motion;
    for(int frame=-3;frame<(film?420:0);++frame){
        pixels=base;
        ImGui::NewFrame();
        auto canvas=navCanvas(false,0);
        nav::Options cfg;
        if(frame==-3){
            director::Status status;
            status.live=true;status.running=true;status.path=true;status.time=7.45f;status.seconds=24.6f;
            status.lens=42;status.roll=-.07f;status.marks={0,3,6,10,15,20,26,30};
            auto preview=canvas;preview.w=960;preview.h=220;
            director::draw(preview,status,.88f);
            preview.h=390;status.review=true;status.running=false;status.time=12.5f;status.marks.clear();
            status.in=4.0f;status.out=23.8f;
            director::draw(preview,status,.88f);
        }else if(frame==-2){
            fit::View demo;
            demo.plate="COAST 01";demo.ready=true;demo.dirty=true;
            demo.note="Live preview. Save to keep this setup.";
            demo.profile={-32,-28,30,40,-32,-22,100,102,105,112};
            demo.profile.park_drop_mm=25;
            fit::paint(canvas,demo,fit::Camber,fit::Both,.74f,332,12);
        }else if(frame<0){
            for(int i=0;i<6;i++){
                cfg.tint=i;
                nav::P pos{160.f+320*(i%3),100.f+238*(i/3)};
                float yaw=std::array{0.f,.9f,-1.4f,1.55f,-.74f,2.8f}[i];
                nav::hologram(canvas,cfg,pos,1.93f,yaw,0,1,.64f);
                canvas.label({pos.x,pos.y+98},nav::looks[i].name,21,0xfff9f8f7,.5f,false);
            }
        }else{
            float t=frame/60.f;
            auto tween=[](float x){x=nav::unit(x);return x*x*(3-2*x);};
            float yaw=1.52f*(tween((t-.48f)/.77f)-tween((t-1.62f)/.74f))
                -1.43f*(tween((t-2.47f)/.78f)-tween((t-3.52f)/.8f))
                +2*nav::pi*tween((t-4.42f)/1.86f);
            motion.advance({0,nav::wrap(yaw),true},1/60.f,.12f);
            nav::hologram(canvas,cfg,{480,227},3.75f,motion.az,motion.bank,1,t);
        }
        ImGui::Render();auto data=ImGui::GetDrawData();
    for(auto list:data->CmdLists)for(const auto& cmd:list->CmdBuffer)
    for(unsigned i=cmd.IdxOffset;i<cmd.IdxOffset+cmd.ElemCount;i+=3){
        auto v=[&](int n){return list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[i+n]];};
        auto a=v(0),b=v(1),c=v(2);
        float x0=a.pos.x,y0=a.pos.y,x1=b.pos.x,y1=b.pos.y,x2=c.pos.x,y2=c.pos.y;
        float area=(y1-y2)*(x0-x2)+(x2-x1)*(y0-y2);if(fabsf(area)<1.e-5f)continue;
        for(int y=std::max(0,int(std::min({y0,y1,y2})));y<std::min(float(H),std::max({y0,y1,y2}));++y)
        for(int x=std::max(0,int(std::min({x0,x1,x2})));x<std::min(float(W),std::max({x0,x1,x2}));++x){
            float u=((y1-y2)*(x+.5f-x2)+(x2-x1)*(y+.5f-y2))/area;
            float z=((y2-y0)*(x+.5f-x2)+(x0-x2)*(y+.5f-y2))/area,w=1-u-z;
            if(u<0||z<0||w<0)continue;
            auto col=[&](int shift){return u*((a.col>>shift)&255)+z*((b.col>>shift)&255)+w*((c.col>>shift)&255);};
            float tx=std::clamp((a.uv.x*u+b.uv.x*z+c.uv.x*w)*tw-.5f,0.f,tw-1.01f);
            float ty=std::clamp((a.uv.y*u+b.uv.y*z+c.uv.y*w)*th-.5f,0.f,th-1.01f);
            auto tex=&atlas[int(ty)*tw+int(tx)];
            float fx=tx-int(tx),fy=ty-int(ty);
            float alpha=col(24)*((1-fy)*(tex[0]*(1-fx)+tex[1]*fx)+fy*(tex[tw]*(1-fx)+tex[tw+1]*fx))/65025.f;
            auto& pixel=pixels[y*W+x];uint32_t dst=0xff000000;
            for(int j:{0,8,16})dst|=uint32_t(std::clamp(.5f+col(16-j)*alpha+((pixel>>j)&255)*(1-alpha),0.f,255.f))<<j;
            pixel=dst;
        }
    }

        if(frame<0){
            Gdiplus::Bitmap bmp(W,H,W*4,PixelFormat32bppARGB,(BYTE*)pixels.data());
            REQUIRE(bmp.Save(frame==-3?L"Director.png":frame==-2?L"Fitment.png":L"Meridian.png",&png,nullptr)==Gdiplus::Ok);
        }else REQUIRE(file&&fwrite(pixels.data(),4,pixels.size(),file)==pixels.size());
    }
    if(file)fclose(file);
    ImGui::DestroyContext();Gdiplus::GdiplusShutdown(token);
}
void smoke(){
    wchar_t p[32768]{};
    GetModuleFileNameW(nullptr,p,32768);
    auto path=std::filesystem::path(p).parent_path()/L"ViCore.dll";
    HMODULE dll=LoadLibraryW(path.c_str());
    REQUIRE(dll);
    auto boot=(decltype(&vise_core_bootstrap))GetProcAddress(dll,"vise_core_bootstrap");
    auto stop=(decltype(&vise_core_shutdown))GetProcAddress(dll,"vise_core_shutdown");
    auto state=(decltype(&vise_core_get_status))GetProcAddress(dll,"vise_core_get_status");
    REQUIRE(boot && stop && state);
    vise_core_status_info_t info{sizeof(info)};
    REQUIRE(state(&info) && info.state==VISE_CORE_STOPPED);
    REQUIRE(boot(nullptr));
    Sleep(100);
    REQUIRE(state(&info) && info.state==VISE_CORE_WAITING_FOR_IMAGE);
    stop();
    REQUIRE(state(&info) && info.state==VISE_CORE_STOPPED);
    puts("ViCore.dll loaded, started, waited for a game image and stopped cleanly.");
}
int wmain(int argc,wchar_t** argv){
    auto mod=LoadLibraryW(L"Meridian.dll");REQUIRE(mod);
    smoke();preview();preview(false,true);preview(false,true,true);preview(true,true,true);check(argc>1?argv[1]:nullptr);
    reel(argc>2);
}


