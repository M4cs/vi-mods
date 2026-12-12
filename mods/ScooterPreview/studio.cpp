#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
using namespace std;
struct P { float x,y,z; };
P operator-(P a, P b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
P operator+(P a, P b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
P operator*(P a,float b){return {a.x*b,a.y*b,a.z*b};}
P unit(P a){float l=sqrtf(a.x*a.x+a.y*a.y+a.z*a.z);return a*(1/max(.00001f,l));}
float dot(P a,P b){return a.x*b.x+a.y*b.y+a.z*b.z;}
float sat(float a){return clamp(a,0.f,1.f);}
P cross(P a,P b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
P view(P v){
    // Right-handed glTF, front -Z. Slightly elevated front quarter.
    float h=v.x*.622f+v.z*.783f, d=v.x*.783f-v.z*.622f;
    return {h,-v.y*.963f+d*.269f,d*.963f+v.y*.269f};
}
P lit(P n,int material,float h,float ground){
    if(n.z<0)n=n*(-1);
    auto lambert=sat(dot(n,{-.44f,-.81f,.38f}));
    float sky=sat(.5f-.5f*n.y);
    float fres=powf(1-n.z,3);
    float ry=-2*n.y*n.z, rx=2*n.x*n.z;
    float card=sat(1-abs(ry-.42f)*8)*.6f+sat(1-abs(ry-.7f)*19)*.4f;
    float reflected=(.07f+sat(ry*6)*.24f+.2f*card)*(.6f+.4f*sky);
    float glint=sat(1-abs(rx+.65f)*9)*sat(ry*3+.1f)+powf(sat(dot(n,{-.31f,-.35f,.884f})),60);
    P paint={93,140,157};
    if(material==1)paint={31,41,51}; // glass
    if(material==2)paint={36,38,42}; // rubber
    if(material==3)paint={202,212,210};
    if(material==4)paint={194,41,39};
    if(material==5)paint={230,234,225};
    if(material==6)paint={49,55,62};
    if(material==7)paint={132,136,145};
    if(material==8)paint={26,31,35};
    float metal=material==2||material==6||material==8?.10f:material==1?.63f:1.f;
    float ao=.64f+.36f*sat(h*2.3f);
    auto col=paint*(.23f+.45f*lambert+.32f*sky)+P{219,241,255}*(reflected*metal+(.3f*fres+.55f*glint)*metal);
    if(material==1)col=P{13,23,32}+P{140,173,187}*(.07f+sat(ry*2)*.22f+.42f*fres+.16f*card);
    return col*(ao*(.7f+.3f*sat(ground*16)));
}
extern "C" __declspec(dllexport) void render(int W,int H,uint8_t* pixels,int count,const P* pos,const P* normals,const uint8_t* mat,const float* box){
    vector<float> depth(W*H,-1e3);
    float scale=min(W*.926f/(box[1]-box[0]),H*.865f/(box[3]-box[2]));
    auto project=[&](P p){P v=view(p);return P{(v.x-(box[0]+box[1])*.5f)*scale+W*.5f,(v.y-(box[2]+box[3])*.5f)*scale+H*.49f,v.z};};
    for(int i=0;i<count*3;i+=3){
        P a=project(pos[i]),b=project(pos[i+1]),c=project(pos[i+2]);
        float det=(b.y-c.y)*(a.x-c.x)+(c.x-b.x)*(a.y-c.y);
        if(!isfinite(det)||abs(det)<.001f)continue;
        int x0=max(0,int(min({a.x,b.x,c.x}))),x1=min(W-1,int(max({a.x,b.x,c.x})));
        int y0=max(0,int(min({a.y,b.y,c.y}))),y1=min(H-1,int(max({a.y,b.y,c.y})));
        P normal=unit(view(cross(pos[i+1]-pos[i],pos[i+2]-pos[i])));
        for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
            float l=((b.y-c.y)*(x+.5f-c.x)+(c.x-b.x)*(y+.5f-c.y))/det;
            float m=((c.y-a.y)*(x+.5f-c.x)+(a.x-c.x)*(y+.5f-c.y))/det;
            float r=1-l-m;
            if(min({l,m,r})<0)continue;
            float z=a.z*l+b.z*m+c.z*r;
            int idx=y*W+x;
            if(z<=depth[idx])continue;
            depth[idx]=z;
            P n=unit(view(normals[i]*l+normals[i+1]*m+normals[i+2]*r));
            if(dot(n,n)<.6f)n=normal;
            float height=l*pos[i].y+m*pos[i+1].y+r*pos[i+2].y-box[4];
            P color=lit(n,mat[i/3],height/(box[5]-box[4]),height);
            auto px=pixels+idx*4;
            px[0]=uint8_t(min(255.f,color.x));px[1]=uint8_t(min(255.f,color.y));px[2]=uint8_t(min(255.f,color.z));px[3]=255;
        }
    }
}
