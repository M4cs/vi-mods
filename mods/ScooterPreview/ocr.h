#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Globalization.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Security.Cryptography.h>
#include <winrt/Windows.Storage.Streams.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <string>
#include <cmath>
#pragma comment(lib,"windowsapp.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"user32.lib")
using namespace std;
namespace fs=std::filesystem;
namespace gp=Gdiplus;
using winrt::Windows::Media::Ocr::OcrEngine;
struct Buffer{
    int w,h;
    vector<uint32_t> px;
    Buffer(int x,int y):w(x),h(y),px(x*y){}
    uint32_t& at(int x,int y){return px[y*w+x];}
};
struct TextLine {wstring text; int x,y,w,h;};
vector<TextLine> recognize(OcrEngine const& engine,Buffer const& b){
    using namespace winrt::Windows::Graphics::Imaging;
    using winrt::Windows::Security::Cryptography::CryptographicBuffer;
    SoftwareBitmap img(BitmapPixelFormat::Bgra8,b.w,b.h,BitmapAlphaMode::Ignore);
    auto first=reinterpret_cast<const uint8_t*>(b.px.data());
    img.CopyFromBuffer(CryptographicBuffer::CreateFromByteArray(winrt::array_view<const uint8_t>(first,first+4*b.px.size())));
    auto result=engine.RecognizeAsync(img).get();
    vector<TextLine> lines;
    for(auto line:result.Lines()){
        int x=b.w,y=b.h,r=0,d=0;
        for(auto word:line.Words()){
            auto rect=word.BoundingRect();
            x=min(x,int(rect.X));y=min(y,int(rect.Y));
            r=max(r,int(rect.X+rect.Width));d=max(d,int(rect.Y+rect.Height));
        }
        if(r>x && d>y) lines.push_back({line.Text().c_str(),x,y,r-x,d-y});
    }
    return lines;
}
OcrEngine newEngine(){
    using winrt::Windows::Globalization::Language;
    auto engine=OcrEngine::TryCreateFromLanguage(Language(L"en-US"));
    if(!engine)engine=OcrEngine::TryCreateFromUserProfileLanguages();
    return engine;
}
