#include <windows.h>
#include <imgui.h>
#include <filesystem>
namespace coast {
void fonts(){
    auto atlas=ImGui::GetIO().Fonts;
    wchar_t win[MAX_PATH]{};
    GetWindowsDirectoryW(win,MAX_PATH);
    atlas->AddFontDefault();
    auto load=[&](const char* name,float size){
        auto p=std::filesystem::path(win)/"Fonts"/name;
        std::error_code ec;
        if(std::filesystem::is_regular_file(p,ec)){
            ImFontConfig cfg;cfg.OversampleH=2;cfg.OversampleV=2;
            if(auto f=atlas->AddFontFromFileTTF(p.string().c_str(),size,&cfg))return f;
        }
        return atlas->AddFontDefault();
    };
    load("segoeui.ttf",27);
    load("seguisb.ttf",94);
    load("segoeuiz.ttf",106);
    load("georgiab.ttf",62);
    load("consolab.ttf",84);
    load("impact.ttf",96);
}
}
