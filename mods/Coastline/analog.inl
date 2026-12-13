// Analog faces share physical pivots, individual scales and a clear sector for speed.
static void analog(Pen& p,const Sample& s,const Settings& opt,Cluster mode,
                   Color theme,Color secondary,float limit,float f,const std::string& speed,
                   const std::string& gear,const std::string& unit,const std::string& rpm,int lights,double time){
    const bool glass=mode==Tuner||mode==Electric,ivory=mode==Heritage,track=mode==Track;
    const bool neon=mode==Tuner,retro=mode==Digital,muscle=mode==Muscle;
    const bool tool=mode==Trail||mode==Work;
    const Color paper=ivory?0xffbad8e7:muscle?0xff1ecaf8:0xff1c1520;
    const Color text=ivory||muscle?0xff211820:white;
    const Color trim=ivory?0xff496b92:muscle?ink:theme;
    const Color pointer=glass?secondary:ivory||muscle||mode==GT?0xff3939ed:theme;
    ImFont* face=ivory?serif:retro?lcd:tool||muscle?cond:track||neon?race:bold;
    constexpr float x=267,y=119,a=104,sweep=214;
    auto disc=[&](float cx,float cy,float r){
        p.dot(cx,cy+1,r+2,ink,.48f);
        p.dot(cx,cy,r,paper,.66f+opt.backdrop*.005f);
        if(!ivory&&!muscle)p.dot(cx,cy,r-2,ink,.42f);
        // Soft radial wash with a silver bevel, drawn with one vertex ring.
        auto center=p.p(cx,cy-r*.1f);
        Color wash=ivory||muscle?white:theme;
        auto uv=ImGui::GetFontTexUvWhitePixel();
        p.d->PrimReserve(48*3,48*3);
        for(int i=0;i<48;i++){
            p.d->PrimVtx(center,uv,p.c(wash,.19f));
            for(int j:{i,i+1}){
                float t=j*7.5f*rad;
                p.d->PrimVtx(p.p(cx+r*.96f*cosf(t),cy+r*.96f*sinf(t)),uv,p.c(wash,0));
            }
        }
        p.arc(cx,cy,r-1,0,360,trim,1.5f,.62f);
        p.arc(cx,cy,r-3,195,317,white,.95f,.46f);
        p.arc(cx,cy,r-4,13,143,ink,2.2f,.65f);
        if(glass){
            p.arc(cx,cy,r-1,104,318,theme,8,.11f);
            p.arc(cx,cy,r-1,104,318,theme,3,.36f);
        }
    };
    auto needle=[&](float cx,float cy,float r,float angle,Color color){
        float u=cosf(angle*rad),v=sinf(angle*rad),w=std::max(1.65f,.037f*r);
        auto point=[&](float along,float across,float drop=0.f){
            return p.p(cx+along*u-across*v,cy+along*v+across*u+drop);
        };
        p.d->AddTriangleFilled(point(-r*.17f,-w,2),point(r,0,2),point(-r*.17f,w,2),p.c(ink,.65f));
        p.d->AddTriangleFilled(point(-r*.17f,-w),point(r,0),point(-r*.17f,w),p.c(color));
        p.d->AddLine(point(r*.12f,0),point(r*.95f,0),p.c(white,.7f),p.k*.88f);
        p.dot(cx,cy,w*2.45f,ink);
        p.arc(cx,cy,w*2,0,360,trim,1.4f);
        p.dot(cx,cy,w*.88f,color);
    };
    disc(x,y,101);
    // Screen-printed face artwork, inside the number ring.
    if(neon){
        for(int i=0;i<3;i++){
            float l=x-60+9*i,t=y+22-13*i;
            p.d->AddBezierCubic(p.p(l,t),p.p(l+30,t-55),p.p(x+9,y-4),p.p(x+33,y-55+i*4),
                                p.c(i==1?secondary:theme,.26f),p.k*(5-i),24);
        }
    }else if(retro){
        for(int i=0;i<10;i++){
            float h=i*4.f-20,w=sqrtf(22*22-h*h);
            p.line(x-16-w,y-28+h,x-16+w,y-28+h,0xff9590ff,3-i*.18f,.56f);
        }
        for(int i=-3;i<=3;i++)p.line(x-14+i*6,y-2,x-14+i*15,y+34,theme,.9f,.25f);
        for(float h:{0.f,5.f,12.f,22.f,34.f})p.line(x-57,y+h,x+23,y+h,theme,1,.22f);
    }else if(tool){
        for(int i=0;i<6;i++){
            float r=14+i*6.f;
            p.arc(x-11,y-6,r,0,360,trim,1,.15f);
            p.ray(x-11,y-6,i*60.f,9,50,trim,.7f,.18f);
        }
    }else if(track||mode==Bike){
        for(int j=-3;j<=3;j++)for(int i=-4;i<=4;i++){
            if((i+j)%2==0)p.rect(x-14+i*8,y-10+j*8,8,8,white,0,.06f);
        }
    }else if(mode==Electric){
        for(int i=0;i<5;i++){
            p.line(x-52,y+12-i*7,x-25,y+12-i*7,trim,1,.32f);
            p.line(x-25,y+12-i*7,x+2,y-15-i*7,trim,1,.32f);
            p.dot(x+2,y-15-i*7,2,trim,.5f);
        }
    }else{
        for(int r:{51,55,59})p.arc(x,y,float(r),114,304,trim,1,.22f);
    }
    p.arc(x,y,94,a,a+sweep,text,2,.25f);
    p.arc(x,y,94,a+sweep*.882f,a+sweep,red,6,.88f);
    if(f>0){
        if(glass)p.arc(x,y,94,a,a+sweep*f,theme,12,.2f);
        p.arc(x,y,94,a,a+sweep*f,f>.9f?red:trim,glass?5.f:3.f);
    }
    const int step=limit>17000?4:limit>9500?2:1;
    for(int i=0;i*200*step<=limit;i++){
        float t=i*200*step/limit,angle=a+sweep*t;
        bool major=i%5==0;
        Color col=t>=.88f?red:text;
        if(major&&(neon||mode==GT))p.dot(x+87*cosf(angle*rad),y+87*sinf(angle*rad),3,col);
        else p.ray(x,y,angle,major?81.f:86.f,91,col,major?2.3f:1.f,major?1:.73f);
        if(major&&i)p.text(face,18,x+71*cosf(angle*rad),y+71*sinf(angle*rad),
                        number(i/5*step),col,.5f,ivory||muscle?0:.58f);
    }
    // The digital inset occupies only the unswept lower right quadrant.
    p.arc(x,y,91,327,454,trim,1.2f,.64f);
    p.text(face,gear.size()==1?28.f:21.f,x+47,y-23,gear,ivory||muscle?text:theme,.5f,ivory||muscle?0:.5f);
    p.text(face,speed.size()>2?(ivory?29.f:33.f):38.f,x+46,y+12,speed,text,.5f,ivory||muscle?0:.5f);
    p.text(bold,14,x+44,y+40,unit,text,.5f,0);
    p.rect(x-19,y+56,79,19,ink,4,ivory||muscle?.87f:.49f);
    p.text(lcd,14,x+20,y+65,rpm+" RPM",ivory?sand:muscle?white:theme,.5f,.1f);
    if(s.rpm>=0)needle(x,y,89,a+sweep*f,pointer);
    if(opt.reserveGauge&&(s.nos>=0||s.fuel>=0)){
        float level=s.nos>=0?s.nos:s.fuel;
        Color dye=s.nos>=0?(s.spraying?white:0xffffcd65):s.fuel<=opt.reserve*.01f?amber:theme;
        p.arc(x,y,108,140,316,ink,7,.8f);
        for(int i=0;i<40;i++)p.arc(x,y,108,140+i*4.4f,143.5f+i*4.4f,dye,5,i+.5f<=level*40?1:.22f);
        p.text(bold,14,378,24,s.nos>=0?"N2O":"FUEL",dye,1);
        p.text(bold,15,378,41,number(int(std::round(level*100)))+"%",white,1);
    }
    if(opt.speedDial){
        constexpr float sx=74,sy=167;
        disc(sx,sy,64);
        int maxSpeed=opt.km?(track?420:tool?240:320):(track?260:tool?140:200);
        int interval=opt.km?(track?60:40):tool?20:40;
        for(int n=0;n<=maxSpeed;n+=interval/4){
            float angle=137+n*266.f/maxSpeed;
            p.ray(sx,sy,angle,n%interval?56.f:52.f,59,text,n%interval?1.f:2.f,.9f);
            if(n%interval==0)p.text(bold,14,sx+43*cosf(angle*rad),sy+43*sinf(angle*rad),number(n),text,.5f,.15f);
        }
        p.text(bold,14,sx,sy+31,unit,trim,.5f,0);
        needle(sx,sy,54,137+266*std::clamp(s.speed*(opt.km?3.6f:2.236936f)/maxSpeed,0.f,1.f),pointer);
    }
    if(opt.boostGauge&&mode!=Electric){
        float bx=opt.speedDial?113.f:114.f,by=opt.speedDial?47.f:183.f;
        disc(bx,by,40);
        for(int n=0;n<=20;n++){
            float angle=140+13.f*n;
            p.ray(bx,by,angle,n%5?32.f:28.f,36,n>16?red:text,1.3f);
            if(n%10==0)p.text(bold,11,bx+22*cosf(angle*rad),by+22*sinf(angle*rad),number(n),text,.5f,0);
        }
        p.text(bold,11,bx,by+24,"PSI",trim,.5f,0);
        needle(bx,by,32,140+13*std::clamp(s.boost,0.f,20.f),pointer);
    }
    int j=0;
    for(int lamp:{Engine,Gas,Pressure,Traction})if(lights&lamp){
        p.lamp(4+31.f*(j%2),16+31.f*(j/2),lamp,lamp==Traction&&std::fmod(time,.36)>.21?.38f:1);
        ++j;
    }
}
