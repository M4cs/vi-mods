#pragma once
#include "ocr.h"
// Inputs use a centered crop of the game view. No absolute phone coordinates.
struct Edge {float y,slope,left,right;};
struct Row {Edge top,bot;};
int light(uint32_t c){return (int(c>>16&255)+int(c>>8&255)*2+int(c&255))/4;}
bool detect(Buffer& b,Row &row){
    int W=b.w,H=b.h,X=W/2;
    if(W<150||H<150)return false;
    float unit=W/840.f;
    int radius=max(1,int(1.9*unit+.4f));
    int dy=max(3,int(5*unit));
    auto xy=[&](int x,int y){return light(b.at(x,y));};
    auto peak=[&](int x,int y){
        if(y<dy||y>=H-dy)return 0;
        int val=0;
        for(int j=y-radius;j<=y+radius;++j)val=max(val,xy(x,j));
        return min(val-79,val-max(xy(x,y-dy),xy(x,y+dy))-34);
    };
    vector<Edge> lines;
    for(int y=dy;y<H-dy-1;++y){
        if(xy(X,y)<97 || xy(X,y)<xy(X,y-1)||xy(X,y)<xy(X,y+1)||peak(X,y)<10)continue;
        float slope=0;int best=0;
        for(int k=-45;k<=45;k++){
            float m=k*.006f;int score=0;
            for(int i=-5;i<=5;++i){
                int dx=int(i*18*unit);
                int yy=int(y+.5f+m*dx);
                if(yy>=dy&&yy<H-dy)score+=clamp(peak(X+dx,yy),0,80)+max(0,xy(X+dx,yy)-90)/2;
            }
            if(score>best){slope=m;best=score;}
        }
        if(best<410)continue;
        int ends[2]={};
        for(int side=0;side<2;side++){
            int step=side?1:-1;
            int last=X;
            for(int x=X; x>2&&x<W-2; x+=step){
                if(peak(x,int(y+.5f+slope*(x-X)))>4)last=x;
                if(abs(x-last)>max(3,int(6*unit)))break;
            }
            ends[side]=last;
        }
        if(ends[1]-ends[0]<125*unit || ends[1]-ends[0]>475*unit)continue;
        // Refit using bright border pixel centroids for subpixel slopes.
        double sx=0,sy=0,sxx=0,sxy=0,n=0;
        for(int x=ends[0]+3;x<ends[1]-3;++x){
            int yc=int(y+.5f+slope*(x-X));
            if(yc<dy||yc>=H-dy)continue;
            for(int j=yc-radius;j<=yc+radius;++j){
                int a=max(0,xy(x,j)-90);
                double u=x-X;
                n+=a;sx+=u*a;sy+=j*a;sxx+=u*u*a;sxy+=u*j*a;
            }
        }
        if(n<=0||n*sxx<=sx*sx)continue;
        slope=float((sxy*n-sx*sy)/(sxx*n-sx*sx));
        Edge line{float((sy-slope*sx)/n),slope,float(ends[0]),float(ends[1])};
        for(int side=0;side<2;side++){
            int step=side?1:-1,last=X;
            for(int x=X;x>2&&x<W-2;x+=step){
                if(peak(x,int(line.y+.5f+slope*(x-X)))>4)last=x;
                if(abs(last-x)>max(4,int(7*unit)))break;
            }
            if(side)line.right=float(last);else line.left=float(last);
        }
        if(line.right-line.left<210*unit||line.right-line.left>465*unit)continue;
        for(auto &t:lines){
            float w=t.right-t.left,h=line.y-t.y;
            if(h<w*.183f||h>w*.30f||abs(t.slope-slope)>.045f||abs(w-line.right+line.left)>.13f*w||abs(t.left-line.left)>w*.17f)continue;
            int dark=0;
            for(int i=1;i<=9;i++){
                int x=int(t.left+w*i*.1f);
                int yy=int(t.y+t.slope*(x-X)+h*.20f);
                if(yy>=0&&yy<H&&xy(x,yy)<120)dark++;
            }
            if(dark>=7){row={t,line};return true;}
        }
        lines.push_back(line);
        if(lines.size()>30)break;
        y+=radius;
    }
    return false;
}
Buffer straighten(Buffer& b,Row r,int mode=0){
    Buffer result(820,148);
    for(int j=0;j<result.h;j++)for(int i=0;i<result.w;i++){
        float v=.21f+.58f*j/result.h;
        float u=(mode==2?.17f:.185f)+.735f*i/result.w;
        auto lerp=[](float a,float b,float t){return a+t*(b-a);};
        float x=lerp(lerp(r.top.left,r.top.right,u),lerp(r.bot.left,r.bot.right,u),v);
        float y=lerp(r.top.y,r.bot.y,v)+lerp(r.top.slope,r.bot.slope,v)*(x-b.w/2);
        int ix=clamp(int(x),0,b.w-2),iy=clamp(int(y),0,b.h-2);
        auto l=[&](int k){return lerp(float(light(b.at(ix,k))),float(light(b.at(ix+1,k))),x-ix);};
        float a=lerp(l(iy),l(iy+1),y-iy);
        int gray=clamp(int((a-(mode?59:72))*(mode?1.9f:2.45f)),0,255);
        if(!mode)gray=255-gray;
        result.at(i,j)=0xff000000|gray*0x10101;
    }
    return result;
}
