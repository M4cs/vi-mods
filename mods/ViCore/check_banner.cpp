#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <vector>
#include <cstdio>
#include "banner.h"
using namespace coast::banner;
#define CHECK(x) do { if(!(x)){printf("Banner check failed at line %d\n",__LINE__);exit(1);} } while(0)

int wmain(int argc,wchar_t** argv){
    Gdiplus::GdiplusStartupInput init;
    ULONG_PTR token{};
    CHECK(Gdiplus::GdiplusStartup(&token,&init,nullptr)==Gdiplus::Ok);
    using namespace Gdiplus;
    for(int height:{720,1080,1440,2160}){
        int w=448*height/1080,h=272*height/1080,pitch=(w*4+255)&~255;
        std::vector<uint8_t> data(pitch*h);
        Bitmap b(w,h,pitch,PixelFormat32bppARGB,data.data());
        auto scan=[&](){return findLine(data.data(),w,h,pitch,false);};
        {
            Graphics g(&b);
            g.Clear(Color(255,44,39,52));
            Pen stripe(Color(255,255,254,226),3.f);
            for(int x=15;x<w;x+=13)g.DrawLine(&stripe,x,12,x,h-12);
        }
        CHECK(!scan().score);
        {
            Graphics g(&b);
            g.Clear(Color(255,42,36,49));
            g.ScaleTransform(height/1080.f,height/1080.f);
            g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            SolidBrush ink(Color(255,244,242,241));
            Font font(L"Segoe UI",19.f,FontStyleRegular,UnitPixel);
            CHECK(g.DrawString(L"Can you pick me up?",-1,&font,PointF(99,136),&ink)==Ok);
        }
        auto l=scan();
        printf("%dp  text score %d\n",height,l.score);
        CHECK(l.score>0);
        Watch tracker;
        tracker.observe(l,100);
        CHECK(!tracker.until);
        tracker.observe(l,180);
        CHECK(tracker.until==1280);
        for(int t=260;t<=5060;t+=80)tracker.observe(l,t);
        CHECK(tracker.until==6160);
        tracker.observe({},5300);
        CHECK(tracker.until==6160);
        for(int j=0;j<h;j++){
            auto row=reinterpret_cast<uint32_t*>(data.data()+pitch*j);
            for(int x=0;x<w;x++){
                uint32_t p=row[x];
                row[x]=((p&255)<<2)|(((p>>8)&255)<<12)|(((p>>16)&255)<<22);
            }
        }
        CHECK(findLine(data.data(),w,h,pitch,true).score>0);
    }
    // Optional local reference frames. Never copy or save their contents.
    for(int i=1;i<argc;i++){
        Bitmap src(argv[i]);
        CHECK(src.GetWidth()>=448&&src.GetHeight()>=272);
        int w=448*src.GetHeight()/1080,h=272*src.GetHeight()/1080;
        Rect area(src.GetWidth()-w,src.GetHeight()-h,w,h);
        BitmapData map{};
        CHECK(src.LockBits(&area,ImageLockModeRead,PixelFormat32bppARGB,&map)==Ok);
        auto line=findLine(static_cast<uint8_t*>(map.Scan0),w,h,map.Stride,false);
        printf("Reference frame %d  score %d at %d,%d\n",i,line.score,line.x,line.y);
        src.UnlockBits(&map);
    }
    Gdiplus::GdiplusShutdown(token);
}
