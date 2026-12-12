#pragma once
#include "catalog.h"
#include "finish.h"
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
bool drawCard(Surface& frame,fs::path dir,const Model &car,uint32_t vehicle=scooter::invalid){
    using namespace Gdiplus;
    if(!frame.data)return false;
    auto key=storedName(car,vehicle);
    unique_ptr<Bitmap> image;
    if(!key.empty()){
        auto path=dir/L"Stored"/(key+L".png");
        if(fs::is_regular_file(path))image=make_unique<Bitmap>(path.c_str());
    }
    bool custom=image && image->GetLastStatus()==Ok && image->GetWidth() && image->GetHeight()
        && image->GetWidth()<=4096 && image->GetHeight()<=4096;
    if(!custom)image=make_unique<Bitmap>((dir/(car.id+L".png")).c_str());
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
    g.DrawPath(&rim,&path);
    SolidBrush mint(Color(255,115,234,210)),text(Color(255,250,247,249));
    Pen line(Color(44,235,235,250),1.f);
    g.DrawLine(&line,19,166,317,166);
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
    label(brand,16,5,290,32,14,&mint);
    if(custom){
        float factor=std::min(272.f/image->GetWidth(),141.f/image->GetHeight());
        float width=image->GetWidth()*factor,height=image->GetHeight()*factor;
        g.DrawImage(image.get(),168.f-width/2,92.5f-height/2,width,height);
    }else{
        finish::Footprint footprint;
        if(!footprint.prepare(*image,car,dir,vehicle))return false;
        footprint.shadow(g);
        g.DrawImage(image.get(),32,22,272,141);
    }
    label(car.name,15,165,306,48,23,&text);
    return g.Flush(FlushIntentionSync),true;
}
