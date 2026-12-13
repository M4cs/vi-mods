#pragma once
#include "catalog.h"
#include "finish.h"
#include "studio.h"
// Premultiplied alpha is shared by GDI+ and the GPU card converter.
struct Surface {
    HDC dc;
    HBITMAP bitmap;
    HGDIOBJ old;
    BYTE* data=nullptr;
    int w,h;
    Surface(int width,int height):w(width),h(height){
        BITMAPINFO info{};
        info.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
        dc=CreateCompatibleDC(nullptr);
        bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&data,nullptr,0);
        old=dc&&bitmap?SelectObject(dc,bitmap):nullptr;
    }
    Surface(const Surface&)=delete;
    ~Surface(){
        if(old)SelectObject(dc,old);
        if(bitmap)DeleteObject(bitmap);
        if(dc)DeleteDC(dc);
    }
};
bool drawCard(Surface& frame,fs::path dir,const Model &car,uint32_t vehicle=scooter::invalid,const wstring& caption={}){
    using namespace Gdiplus;
    if(!frame.data)return false;
    auto key=storedName(car,vehicle);
    unique_ptr<Bitmap> image;
    bool custom=false,photo=false;
    if(!key.empty())for(auto folder:{L"Photos",L"Stored"}){
        auto path=dir/folder/(key+L".png");
        error_code ec;
        if(!fs::is_regular_file(path,ec))continue;
        image=make_unique<Bitmap>(path.c_str());
        custom=image->GetLastStatus()==Ok && image->GetWidth() && image->GetHeight()
            && image->GetWidth()<=4096 && image->GetHeight()<=4096;
        if(custom){photo=path.parent_path().filename()==L"Photos";break;}
    }
    auto studio=scooter::lookup(dir,key);
    bool rendered=false;
    // Prefer the studio by default. A later explicit photo or imported
    // image overrides that render until the fit changes.
    error_code stampError;
    auto manual=dir/(photo?L"Photos":L"Stored")/(key+L".png");
    bool prefer=!custom;
    if(custom&&!studio.path.empty()){
        auto saved=fs::last_write_time(manual,stampError);
        if(!stampError){
            auto built=fs::last_write_time(studio.path,stampError);
            prefer=!stampError&&built>saved;
        }
    }
    if(prefer&&!studio.path.empty()){
        auto candidate=make_unique<Bitmap>(studio.path.c_str());
        rendered=candidate->GetLastStatus()==Ok&&candidate->GetWidth()==816&&candidate->GetHeight()==423;
        if(rendered){image=std::move(candidate);custom=photo=false;}
    }
    if(!custom&&!rendered)image=make_unique<Bitmap>((dir/(car.id+L".png")).c_str());
    if(image->GetLastStatus()!=Ok)return false;
    Bitmap canvas(frame.w,frame.h,frame.w*4,PixelFormat32bppPARGB,frame.data);
    Graphics g(&canvas);
    g.Clear(Color(0,0,0,0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.ScaleTransform(frame.w/336.f,frame.h/218.f);
    GraphicsPath path;
    path.AddArc(2,2,28,28,180,90);path.AddArc(306,2,28,28,270,90);
    path.AddArc(306,188,28,28,0,90);path.AddArc(2,188,28,28,90,90);
    path.CloseFigure();
    LinearGradientBrush back(Point(0,0),Point(0,218),Color(241,44,42,55),Color(246,21,20,28));
    g.FillPath(&back,&path);
    Pen rim(Color(54,230,226,244),1.1f);

    SolidBrush mint(Color(255,115,234,210)),text(Color(255,250,247,249));
    Pen line(Color(44,235,235,250),1.f);

    FontFamily family(L"Segoe UI");
    StringFormat format;
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    auto label=[&](wstring value,REAL x,REAL y,REAL width,REAL height,REAL size,Brush* ink){
        while(size>13){
            Gdiplus::Font font(&family,size,FontStyleBold,UnitPixel);
            RectF bounds;
            g.MeasureString(value.c_str(),-1,&font,PointF(0,0),&bounds);
            if(bounds.Width<width)break;
            size-=1;
        }
        Gdiplus::Font font(&family,size,FontStyleBold,UnitPixel);
        g.DrawString(value.c_str(),-1,&font,RectF(x,y,width,height),&format,ink);
    };
    wstring brand=car.make.empty()?L"Scooter Bros":car.make;
    for(auto &c:brand)c=towupper(c);
    if(photo){
        // Fill the top of the card with the photo, keeping the original aspect ratio.
        auto saved=g.Save();
        g.SetClip(&path);
        g.SetClip(RectF(2,2,332,164),CombineModeIntersect);
        float scale=max(332.f/image->GetWidth(),164.f/image->GetHeight());
        float w=image->GetWidth()*scale,h=image->GetHeight()*scale;
        g.DrawImage(image.get(),168.f-w/2,84.f-h/2,w,h);
        LinearGradientBrush shade(Point(0,0),Point(0,62),Color(194,14,13,22),Color(0,14,13,22));
        g.FillRectangle(&shade,0,0,336,61);
        g.Restore(saved);
    }else if(custom){
        float factor=std::min(272.f/image->GetWidth(),128.f/image->GetHeight());
        float width=image->GetWidth()*factor,height=image->GetHeight()*factor;
        g.DrawImage(image.get(),168.f-width/2,98.f-height/2,width,height);
    }else{
        finish::Footprint footprint;
        if(!footprint.prepare(*image,car,dir,vehicle,studio.color,rendered))return false;
        footprint.shadow(g);
        g.DrawImage(image.get(),32,22,272,141);
    }
    g.DrawPath(&rim,&path);
    g.DrawLine(&line,19,166,317,166);
    label(caption.empty()?brand:car.name,16,5,300,32,14,&mint);
    label(caption.empty()?car.name:caption,15,165,306,48,caption.empty()?23.f:16.f,&text);
    return g.Flush(FlushIntentionSync),true;
}
