// Exercise the real game-thread state machine with simulated live vehicles.
// Redirect its DLL directory to a private test directory before including it.
#include <windows.h>
#include <filesystem>
#include <iostream>
#include <string>
namespace fs=std::filesystem;
static fs::path root;
static DWORD testPath(HMODULE,wchar_t* dest,DWORD n){
    auto file=(root/L"Fitment.dll").wstring();
    wcscpy_s(dest,n,file.c_str());
    return static_cast<DWORD>(file.size());
}
#define GetModuleFileNameW testPath
#include "plugin.cpp"
#undef GetModuleFileNameW

namespace vi_stance {
static Profile live[4];
static int writes=0,binds=0;
static bool busy=false;
bool initialize_geometry_backend(std::string&) noexcept{return true;}
bool observe_vehicle(vise::NativeHandle h,VehicleObservation& o,bool) noexcept{
    o.handle=h;o.address=h.lo*16;o.plate=h.lo==2?"B":"A";
    o.model=101;o.wheel_count=4;
    return true;
}
bool bind_geometry(const VehicleObservation& o,GeometryBinding& g,std::string&) noexcept{
    ++binds;g.vehicle=o;g.bound=true;return true;
}
bool apply_geometry(GeometryBinding& g,Profile p,std::string&) noexcept{
    if(busy)return false;
    live[g.vehicle.handle.lo]=p;++writes;return true;
}
bool recover_geometry(GeometryBinding&,const VehicleObservation&,std::string&) noexcept{return false;}
}
#define REQUIRE(x) do{if(!(x)){std::cerr<<"Failed at line "<<__LINE__<<"\n";return 1;}}while(0)
int main(){
    using namespace fit;
    using namespace vi_stance;
    root=fs::temp_directory_path()/("FitmentSession-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
    REQUIRE(fs::create_directory(root));
    ProfileStore store(root/L"Fitment"/L"Profiles");
    VehicleIdentity a{101,"A"},b{101,"B"};
    Session s;
    U now=5000;
    auto tick=[&](U handle,U ride,Command cmd={},float speed=0.f,bool blocked=false){
        now+=600;
        return s.update({handle,0},101,ride,speed,blocked,cmd,now);
    };
    REQUIRE(!tick(1,1)&&s.v.ready&&writes==0);
    U one=s.v.token;
    REQUIRE(tick(1,1,{one,Offset,Rear,1}));
    REQUIRE(s.v.dirty&&live[1].rear_track_width_mm==2&&!store.load(a));
    tick(1,1,{one,Save});
    REQUIRE(!s.v.dirty&&store.load(a)==live[1]);
    tick(1,1,{one,Height,Both,-1},10);
    REQUIRE(!s.v.ready&&live[1].front_height_mm==0);
    tick(1,1);
    tick(1,1,{one,Height,Both,-1},0,true);
    REQUIRE(!s.v.ready&&live[1].front_height_mm==0);
    tick(1,1);
    REQUIRE(tick(1,1,{one,Camber,Front,-1}));
    REQUIRE(live[1].front_camber_tenths==-1&&s.v.dirty);
    tick(0,0);tick(2,2,{one,Save});
    REQUIRE(!store.load(b)&&live[2]==Profile{}&&s.v.token!=one);
    tick(2,2,{one,Height,Both,1});
    REQUIRE(live[2]==Profile{});
    REQUIRE(tick(1,3)&&live[1]==store.load(a)&&binds==2);
    REQUIRE(tick(3,4)&&live[3]==store.load(a)&&binds==3);
    U current=s.v.token;
    busy=true;
    tick(3,4,{current,Width,Rear,1});
    REQUIRE(!s.v.ready&&!s.v.dirty&&live[3]==store.load(a));
    busy=false;tick(3,4);tick(3,4);
    REQUIRE(s.v.ready);
    REQUIRE(tick(3,4,{current,Stock}));
    REQUIRE(live[3]==Profile{}&&store.load(a).has_value());
    tick(3,4,{current,Save});
    REQUIRE(!store.load(a)&&!s.v.dirty);
    fs::remove(root/L"Fitment"/L"Fitment.log");
    fs::remove(store.directory());fs::remove(root/L"Fitment");fs::remove(root);
    return 0;
}
