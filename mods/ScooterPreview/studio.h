#pragma once
#include "garage.h"
#include <deque>
#include <set>

namespace scooter {
inline bool validId(const wstring& s){
    return s.size()==16&&s.find_first_not_of(L"0123456789ABCDEF")==wstring::npos;
}
struct StudioImage {
    fs::path path;
    Word color=invalid;
};
inline StudioImage lookup(const fs::path& dir,const wstring& key){
    StudioImage out;
    if(key.empty())return out;
    auto cache=dir/L"StudioCache";
    string stamp;
    ifstream ref(cache/(key+L".ref"));
    Word color;
    if(ref>>setw(18)>>stamp>>hex>>color){
        wstring id(stamp.begin(),stamp.end());
        if(!validId(id))return out;
        auto png=cache/(key+L"-"+id+L".png");
        error_code ec;
        if(fs::is_regular_file(png,ec))out.path=png;
        if(color<=0xffffff)out.color=color;
    }
    return out;
}
struct Studio {
    using Log=void(*)(const fs::path&,const char*);
    fs::path dir;
    Log log;
    HANDLE running=nullptr;
    deque<fs::path> jobs;
    set<fs::path> tried;
    wstring active;
    uint64_t changed=0;
    bool scanned=false;
    Studio(const fs::path& path,Log logger):dir(path),log(logger){}
    ~Studio(){if(running)CloseHandle(running);}
    bool publish(const Model& m,Word id,const Equipment& equipment){
        if(id==invalid||equipment.parts.empty()||m.id.empty()||
           m.id.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789_")!=wstring::npos)return false;
        auto key=storedName(m,id);
        auto hash=equipment.fingerprint();
        auto cache=dir/L"StudioCache";
        fs::create_directories(cache);
        auto name=key+L"-"+hash;
        auto job=cache/(name+L".fit");
        if(!fs::exists(job)){
            auto stage=cache/(name+L".tmp");
            ofstream f(stage);
            f<<equipment.recipe()<<'\n';f.close();
            if(!f||!MoveFileW(stage.c_str(),job.c_str()))return false;
        }
        auto mark=cache/(key+L".ref"),temp=cache/(key+L".next");
        {
            ofstream f(temp);
            for(auto ch:hash)f<<static_cast<char>(ch);
            f<<' '<<hex<<equipment.paint[0]<<'\n';
            f.close();
            if(!f||!MoveFileExW(temp.c_str(),mark.c_str(),MOVEFILE_REPLACE_EXISTING))return false;
        }
        char text[170]{};
        snprintf(text,sizeof text,"%ls: %zu fitted IDs, kit %08X, primary %08X.",key.c_str(),
                 equipment.parts.size(),equipment.kit,equipment.paint[0]);
        log(dir,text);
        if(!fs::exists(cache/(name+L".png")) && fs::exists(dir/L"Studio"/L"local.json") &&
           tried.insert(job).second)jobs.push_back(job);
        return true;
    }
    bool pump(){
        if(running){
            if(WaitForSingleObject(running,0)!=WAIT_OBJECT_0)return false;
            DWORD code=1;GetExitCodeProcess(running,&code);
            CloseHandle(running);running=nullptr;
            log(dir,code?"Studio job failed. Check StudioCache for details.":"Studio preview rendered.");
            return code==0;
        }
        if(jobs.empty())return false;
        auto job=jobs.front();jobs.pop_front();
        auto folder=dir/L"Studio";
        auto script=folder/L"studio_render.py";
        // The optional, separately prepared local studio has a fixed entry point.
        fs::path blender=LR"(C:\Program Files\Blender Foundation\Blender 5.0\blender.exe)";
        if(!fs::is_regular_file(blender)||!fs::is_regular_file(script)||!fs::is_regular_file(folder/L"local.json"))return false;
        wstring cmd=L"\""+blender.wstring()+L"\" --background --factory-startup --disable-autoexec --threads 3 "
                    L"--python-exit-code 1 --python \""+script.wstring()+L"\" -- \""+job.wstring()+L"\"";
        STARTUPINFOW startup{sizeof(STARTUPINFOW)};
        startup.dwFlags=STARTF_USESHOWWINDOW;startup.wShowWindow=SW_HIDE;
        PROCESS_INFORMATION proc{};
        if(CreateProcessW(blender.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS,
                          nullptr,folder.c_str(),&startup,&proc)){
            CloseHandle(proc.hThread);
            running=proc.hProcess;
            log(dir,"Started one local studio render.");
        }else log(dir,"Studio launch failed.");
        return false;
    }
    bool update(Addr base,const Selection& sel,const Model* model,uint64_t now){
        bool reload=pump();
        auto key=model?storedName(*model,sel.vehicle):wstring{};
        if(key!=active){active=key;changed=now;scanned=false;}
        if(!model||!sel||scanned||now-changed<400)return reload;
        scanned=true;
        auto garage=Garage::from(base);
        auto e=garage.read(sel);
        if(e)return publish(*model,sel.vehicle,*e)||reload;
        char note[160]{};
        snprintf(note,sizeof note,"No verified stored setup for %ls (%u states). Ctrl+Shift+F2 learns on next drive.",
                 key.c_str(),at<Word>(garage.records));
        log(dir,note);
        return reload;
    }
    bool learn(Addr base,const Model& m,Word id,uint64_t ride){
        auto host=GetModuleHandleW(L"ViCore.dll");
        using Read=Word (*)(uint64_t,Word*,Word*,Word);
        auto read=host?reinterpret_cast<Read>(GetProcAddress(host,"ViPartsV1")):nullptr;
        if(!read)return false;
        Equipment e;
        e.parts.resize(1024);
        Word n=read(ride,&e.kit,e.parts.data(),1024);
        if(!n||n>1024)return false;
        e.parts.resize(n);
        if(!Garage::from(base).resolve(e,m.hash))return false;
        return publish(m,id,e);
    }
};
}
