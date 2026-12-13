#include "menu.h"
#include "controller.h"
#include <vi_stance/vehicle.hpp>
#include <list>
#include <mutex>
#include <utility>
#include <stdexcept>
#include <fstream>

extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace fit {
using namespace vi_stance;
namespace fs=std::filesystem;
static std::mutex guard;
static View shown;
static Command pending;
static fs::path folder(){
    wchar_t path[32768]{};
    auto n=GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase),path,32768);
    if(!n||n>=32768)throw std::runtime_error("Cannot locate Fitment.dll");
    return fs::path(path).parent_path()/L"Fitment";
}
static void report(const std::string& msg){
    try{
        static std::string prior;
        if(prior==msg)return;
        prior=msg;
        fs::create_directories(folder());
        std::ofstream(folder()/L"Fitment.log",std::ios::app)<<GetTickCount64()<<" "<<msg<<'\n';
    }catch(...){}
}
struct Car {
    GeometryBinding rig{};
    Profile applied{};
    bool uncertain{};
};
struct Session {
    // Only the script tick touches a game handle, rig or profile store.
    std::list<Car> cars;
    Car* active{};
    U ride{},generation{},due{},messageUntil{};
    Suspension suspension{};
    Profile saved{},draft{};
    View v;
    void reset(U id){
        ride=id;active=nullptr;due=messageUntil=0;
        suspension={};v={};saved=draft={};
        ++generation;
    }
    void unavailable(const char* reason){
        v.ready=false;
        v.note=reason;
    }
    bool update(vise::NativeHandle h,U model,U id,float speed,bool blocked,Command cmd,U now){
        if(id!=ride)reset(id);
        if(!id)return false;
        if(blocked||!(speed>=0&&speed<300)){
            unavailable("Close the phone or pause menu to continue.");
            due=0;
            return false;
        }
        if(!cmd.token&&now<due){
            if(speed>=.5f)unavailable("Stop the car to adjust the suspension.");
            return false;
        }
        due=now+450;
        static ProfileStore store(folder()/L"Profiles");
        static bool verified=false;
        std::string error;
        if(!verified && !(verified=initialize_geometry_backend(error))){
            report(error);due=now+15000;
            unavailable("Unsupported game build. Fitment is disabled.");
            return false;
        }
        VehicleObservation o;
        if(!observe_vehicle(h,o)||o.model!=model||o.wheel_count!=4){
            unavailable("Waiting for a valid plate and four wheels.");
            return false;
        }
        VehicleIdentity key{o.model,o.plate};
        if(active && (active->rig.vehicle.address!=o.address||active->rig.vehicle.plate!=o.plate||
           active->rig.vehicle.handle!=h||active->rig.vehicle.model!=model))reset(id);
        if(!active){
            auto it=std::find_if(cars.begin(),cars.end(),[&](const Car& car){
                auto& a=car.rig.vehicle;
                return a.handle==h && a.address==o.address && a.model==o.model;
            });
            if(it!=cars.end() && it->rig.vehicle.plate!=o.plate){
                unavailable("Plate changed. Respawn this car to edit it.");
                return false;
            }
            auto loaded=store.load(key);
            if(it==cars.end()){
                GeometryBinding rig;
                if(!bind_geometry(o,rig,error)){
                    report(error);
                    unavailable(error.starts_with("Native lowered")?"Turn off native lowered suspension first.":"Waiting for a supported suspension rig.");
                    return false;
                }
                // Retain installed baselines across exits. A recycled handle with
                // a different address can never refer to its previous instance.
                cars.remove_if([&](auto& car){return car.rig.vehicle.handle==h;});
                cars.push_front({std::move(rig)});
                it=cars.begin();
            }
            active=&*it;
            saved=draft=loaded.value_or(Profile{});
            v.token=++generation;
            v.plate=o.plate;
            v.profile=draft;
            report(loaded?"Loaded vehicle setup":"Bound stock vehicle");
        }
        bool act=cmd.token==v.token&&v.ready&&speed<.5f;
        auto next=act?edit(draft,saved,cmd):draft;
        // Director can stage a parked take at normal driving height. Only the
        // parking timer sees this input. Geometry, profile and speed stay intact.
        float parkSpeed=speed;
        if(next.park_drop_mm>0&&speed>=0&&speed<.5f){
            if(auto dll=GetModuleHandleW(L"Director.dll")){
                using Raised=bool(*)(U);
                auto raised=reinterpret_cast<Raised>(GetProcAddress(dll,"DirectorRideHeightV1"));
                if(raised&&raised(model))parkSpeed=1.f;
            }
        }
        auto target=suspension.target(next,parkSpeed,now);
        if(next.park_drop_mm)due=now+45;
        auto& car=*active;
        bool changed=target!=car.applied;
        bool wake=false;
        if(changed||target!=Profile{}||car.uncertain){
            car.uncertain=true;
            if(!apply_geometry(car.rig,target,error)){
                if(!recover_geometry(car.rig,o,error)||!apply_geometry(car.rig,target,error)){
                    report(error);
                    unavailable("Suspension busy. Retrying safely.");
                    due=now+700;
                    return false;
                }
                wake=true;
            }
            car.applied=target;car.uncertain=false;wake|=changed;
        }
        draft=next;
        v.profile=draft;v.drop=suspension.drop;
        if(act){
            messageUntil=0;
            if(cmd.row==Save){
                if(draft==Profile{})store.erase(key);
                else store.save(key,draft);
                saved=draft;messageUntil=now+2300;
                report(draft==Profile{}?"Cleared vehicle setup":"Saved vehicle setup");
            }
        }
        v.ready=speed<.5f;
        v.dirty=draft!=saved;
        v.note=!v.ready?"Stop the car to adjust the suspension.":
            now<messageUntil?(saved==Profile{}?"Saved setup removed.":"Saved for this car."):
            v.dirty?"Live preview. Save to keep this setup.":
            saved==Profile{}?"Stock setup. Changes preview live.":"Saved setup active.";
        return wake;
    }
};
extern "C" __declspec(dllexport) bool FitmentTickV1(U lo,U hi,U model,U ride,float speed,bool blocked) noexcept {
    try{
        static Session session;
        Command cmd;
        {std::lock_guard lock(guard);cmd=std::exchange(pending,Command{});}
        bool wake=false;
        try{wake=session.update({lo,hi},model,ride,speed,blocked,cmd,GetTickCount64());}
        catch(const std::exception& e){
            report(e.what());session.unavailable("Profile error. See Fitment.log.");
            session.due=GetTickCount64()+1800;
        }
        {std::lock_guard lock(guard);shown=session.v;}
        return wake;
    }catch(...){return false;}
}

extern "C" __declspec(dllexport) bool FitmentFrameV1(const nav::Canvas* ctx) noexcept {
    using namespace coast;
    static bool open=false,held=false;
    static int row=Axle,axle=Both;
    static Repeat repeat;
    static U lastToken=0;
    try{
        DWORD pid=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        auto key=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
        bool toggle=key(VK_F1)&&!held;
        held=key(VK_F1);
        if(!ctx||ctx->busy||pid!=GetCurrentProcessId())return open=false;
        if(toggle){open=!open;repeat={};}
        if(!open)return false;
        View v;
        {std::lock_guard lock(guard);v=shown;}
        if(v.token!=lastToken){row=Axle;axle=Both;repeat={};lastToken=v.token;}
        unsigned bits=ctx->buttons|(key(VK_UP)?Up:0)|(key(VK_DOWN)?Down:0)|
            (key(VK_LEFT)?Left:0)|(key(VK_RIGHT)?Right:0)|
            (key(VK_RETURN)?Accept:0)|(key(VK_BACK)?Cancel:0);
        unsigned edge=repeat.edges(bits,GetTickCount64());
        if(edge&Cancel)return open=false;
        int dir=int(bool(edge&Right))-int(bool(edge&Left));
        if(edge&Up)row=(row+Count-1)%Count;
        else if(edge&Down)row=(row+1)%Count;
        else if(v.ready&&(dir||edge&Accept)){
            if(row==Axle)axle=(axle+3+(dir?dir:1))%3;
            else if(row<Save||edge&Accept){
                std::lock_guard lock(guard);
                if(!pending.token)pending={v.token,row,axle,row>=Save?0:dir};
            }
        }
        float scale=std::min(ctx->w/1600.f,ctx->h/900.f);
        paint(*ctx,v,row,axle,scale,ctx->w*.035f,(ctx->h-616*scale)*.45f);
        return true;
    }catch(...){return open=false;}
}
}
