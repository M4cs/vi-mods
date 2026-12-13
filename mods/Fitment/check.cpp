#include "setup.h"
#include <vi_stance/vehicle.hpp>
#include <windows.h>
#include <iostream>
#define REQUIRE(x) do{if(!(x)){std::cerr<<"Failed at line "<<__LINE__<<"\n";return 1;}}while(0)
int wmain(int argc,wchar_t** argv){
    using namespace fit;
    using namespace vi_stance;
    Profile p;
    for(int i=0;i<300;++i){
        p=edit(p,{},{1,Height,Front,-1});
        p=edit(p,{},{1,Offset,Rear,1});
        p=edit(p,{},{1,Camber,Both,-1});
        p=edit(p,{},{1,Air,Both,1});
    }
    REQUIRE(p.front_height_mm==-200&&p.rear_height_mm==0);
    REQUIRE(p.front_track_width_mm==0&&p.rear_track_width_mm==200);
    REQUIRE(p.front_camber_tenths==-150&&p.rear_camber_tenths==-150);
    REQUIRE(p.park_drop_mm==80);
    REQUIRE(edit(p,{},{1,Camber,Rear,0}).rear_camber_tenths==0);
    REQUIRE(edit(p,{},{1,Stock,Both,0})==Profile{});
    REQUIRE(edit({},p,{1,Undo,Both,0})==p);
    Suspension s;
    REQUIRE(s.target(p,0,1000).rear_height_mm==0);
    REQUIRE(s.target(p,0,2700).rear_height_mm==0);
    for(int i=0;i<20;++i)s.target(p,0,2800+i*50);
    REQUIRE(s.target(p,0,3800).rear_height_mm==-80);
    REQUIRE(s.target(p,0,3900).front_height_mm==-200);
    for(int i=0;i<10;++i)s.target(p,3,4000+i*50);
    REQUIRE(s.drop==0);
    auto tmp=std::filesystem::temp_directory_path()/("FitmentTest-"+std::to_string(GetCurrentProcessId()));
    ProfileStore store(tmp);
    VehicleIdentity a{1,"CAR A"},b{1,"CAR B"};
    store.save(a,p);
    REQUIRE(ProfileStore(tmp).load(a)==p&&!store.load(b));
    REQUIRE(store.erase(a)&&!store.load(a));
    std::filesystem::remove(tmp);
    if(argc==2){
        HANDLE file=CreateFileW(argv[1],GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
        REQUIRE(file!=INVALID_HANDLE_VALUE);
        HANDLE map=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);
        REQUIRE(map!=nullptr);
        auto view=MapViewOfFile(map,FILE_MAP_READ,0,0,0);
        REQUIRE(view&&check_fitment_image(reinterpret_cast<uintptr_t>(view)));
        UnmapViewOfFile(view);CloseHandle(map);CloseHandle(file);
        std::cout<<"Verified Scarlett image, suspension, axle, wheel and contact guards.\n";
    }
    return 0;
}
