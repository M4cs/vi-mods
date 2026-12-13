// Included after Pen in hud.cpp. Logical bounds are 354 x 228 at 100%.
static void largeDash(Pen& p,const Sample& s,const Settings& opt,const std::string& speed,
                      const std::string& gear,const std::string& unit,const std::string& rpm,
                      Color theme,float limit,float f,int lights,double time){
    Cluster mode=opt.clusterStyle?Cluster(opt.clusterStyle):cluster(s.model,s.face,opt.style!=0);
    constexpr Color palette[]={ice,ice,0xfffb83ff,0xff76fbcc,0xffac7eff,sand,green,amber,ice,0xff669bff,0xff77cfff,0xfff9dc69};
    theme=palette[mode];
    auto tint=[&](uint32_t rgb,Color fallback)->Color{
        if(!opt.paintAccent||rgb>0xffffff)return fallback;
        float r=float(rgb>>16),g=float(rgb>>8&255),b=float(rgb&255);
        float peak=std::max({r,g,b}),low=std::min({r,g,b});
        if(peak-low<14||peak<26)return fallback;
        // Lift dark finishes and temper pure red so the warning sector stays distinct.
        float floor=std::clamp(88.f+low*.35f,88.f,172.f);
        auto ch=[&](float c){return unsigned(floor+(255-floor)*(c-low)/(peak-low));};
        return IM_COL32(ch(r),ch(g),ch(b),255);
    };
    theme=tint(s.primary,tint(s.secondary,theme));
    Color second=tint(s.secondary,mode==Tuner?0xffffce61:white);
    if(second==theme)second=mode==Tuner?0xffffce61:white;
    const bool vintage=mode==Heritage,retro=mode==Digital,truck=mode==Work;
    const bool bike=mode==Bike,sport=mode==GT;
    auto digits=vintage?serif:retro?lcd:truck?cond:sport?race:bold;
    const Color bright=f>=.91f?red:theme;
    constexpr Color blue=0xffffce68;
    if(opt.backdrop){
        Pen shade{p.x,p.y,p.k*1.64f,p.a};
        shade.y+=p.k*25;
        shade.backdrop(opt.backdrop*.01f);
    }
    const bool dialDefault=mode!=Track&&mode!=Electric&&mode!=Digital&&mode!=Trail&&mode!=Work;
    if(opt.analog==1||(opt.analog==2&&dialDefault)){
        analog(p,s,opt,mode,theme,second,limit,f,speed,gear,unit,rpm,lights,time);
        return;
    }
    p.x+=28*p.k;p.y+=12*p.k;
    auto meter=[&](float x0,float y,const char* name,std::string value,float amount,Color tint){
        p.text(bold,15,x0,y,name,white,0);
        p.text(bold,17,x0+112,y,value,tint,1);
        for(int i=0;i<14;i++){
            float x=x0+8.f*i;
            p.rect(x,y+12,6,6,ink,1,.65f);
            p.rect(x,y+11,6,6,white,1,.31f);
            float fill=std::clamp(amount*14-i,0.f,1.f);
            if(fill>0)p.rect(x,y+11,6*fill,6,tint,1);
        }
    };
    auto fuel=[&](float x,float y){
        if(!opt.reserveGauge)return;
        if(s.nos>=0)meter(x,y,"N2O",number(int(std::round(100*s.nos)))+"%",s.nos,
            s.spraying?(std::fmod(time,.24)<.12?white:blue):blue);
        else if(s.fuel>=0)meter(x,y,"FUEL",number(int(std::round(100*s.fuel)))+"%",s.fuel,
            s.fuel<=opt.reserve*.01f?amber:second);
    };
    auto glow=[&](float x,float y,float radius,float a,float b,Color col,float width){
        for(int j=4;j>0;j--)p.arc(x,y,radius,a,b,col,width+j*4,.18f/j);
        p.arc(x,y,radius,a,b,col,width);
    };
    auto blend=[](Color a,Color b,float t){
        Color value=0xff000000;
        for(int j:{0,8,16})value|=Color(std::lerp(float((a>>j)&255),float((b>>j)&255),t))<<j;
        return value;
    };
    if(mode==Track||mode==Trail||mode==Electric){
        bool dirt=mode==Trail,ev=mode==Electric;
        // Shift lights and tach share the same RPM fraction. Keep the speed baseline
        // fixed while composing the gear block and right-hand numeric telemetry.
        int bars=dirt?23:ev?62:48;
        for(int i=0;i<bars;i++){
            float t=(i+.5f)/bars,x=9+335*t;
            float y=ev?58-26*std::sin(t*3.141593f):dirt?52:55-std::min(1.f,t*3)*19;
            float h=dirt?12.f:ev?4+11*t:6+13*t;
            float lean=ev?0:dirt?4:std::min(6.f,h*.32f);
            Color color=!ev&&t>=.88f?red:blend(theme,second,t*.55f);
            bool on=t<=f;
            float weight=335.f/bars*(dirt?.78f:ev?.62f:.74f);
            p.line(x,y+1,x+lean,y-h+1,ink,weight+1,.58f);
            if(on&&!dirt)p.line(x,y,x+lean,y-h,color,weight+6,.1f);
            p.line(x,y,x+lean,y-h,color,weight,on?1:.32f);
        }
        for(int n=0;n*1000<=limit;n+=limit>9500?2:1){
            float t=n*1000/limit;
            float y=ev?58-26*std::sin(t*3.141593f):dirt?52:55-std::min(1.f,t*3)*19;
            p.text(dirt?cond:lcd,15,10+334*t,y+13,number(n),!ev&&t>.88?red:white);
        }
        if(!ev){
            for(int i=0;i<10;i++){
                bool on=f>.58f+.04f*i;
                Color led=i>=8?red:i>=6?amber:theme;
                float x=158+i*13.f,y=10;
                if(on)p.dot(x,y,7,led,.16f);
                p.rect(x-4,y-2,9,4,led,2,on?1:.22f);
            }
        }
        float tilt=dirt?0:9;
        auto frame=[&](float x,float y,float dx,float dy){
            p.line(x,y,x+dx,y,theme,2);
            p.line(x,y,x-dy*tilt/65,y+dy,theme,2);
        };
        if(ev)glow(47,124,33,135,405,theme,2);
        else{
            frame(19,91,42,65);frame(82,91,-5,18);
            frame(82-tilt,156,-40,-14);frame(19-tilt,156,6,-14);
        }
        p.text(dirt?cond:race,gear.size()==1?52.f:36.f,46,123,gear,theme);
        p.text(dirt?cond:ev?bold:race,speed.size()>2?87.f:94.f,165,110,speed);
        p.text(bold,16,165,162,unit,white);
        p.text(dirt?cond:lcd,30,345,111,rpm,bright,1);
        p.text(bold,15,344,137,"RPM",white,1);
        p.line(8,177,345,177,white,1,.34f);
        if(opt.boostGauge&&!ev)meter(7,194,"BOOST",number(int(std::round(s.boost)))+" PSI",s.boost/20,theme);
        fuel(232,194);
        warnings(p,lights,135,ev?188:2,time);
        return;
    }
    if(mode==Tuner||mode==Muscle){
        bool neon=mode==Tuner;
        float cx=240,cy=112;
        float a=neon?132.f:148.f,b=540-a,span=b-a,tip=a+f*span;
        p.arc(cx,cy,98,a,b,ink,18,.53f);
        p.arc(cx,cy,102,a,b,white,1.4f,.58f);
        p.arc(cx,cy,90,a,b,theme,1.5f,.72f);
        p.arc(cx,cy,96,a+.88f*span,b,red,6,.7f);
        if(neon){
            glow(cx,cy,103,a,tip,theme,2);
            glow(cx,cy,89,a,tip,second,1.5f);
        }
        for(int i=0;i<68;i++){
            float t=(i+.5f)/68,angle=a+t*span;
            Color col=t>=.88f?red:neon?blend(second,theme,t):theme;
            p.ray(cx,cy,angle,neon?93.f:i%4?95.f:88.f,100,col,neon?4.f:1.7f,t<=f?1:.23f);
        }
        for(int n=0;n*1000<=limit;n+=limit>9500?2:1){
            float t=n*1000/limit,theta=(a+t*span)*rad;
            p.text(neon?race:cond,18,cx+74*cosf(theta),cy+74*sinf(theta),number(n),t>.88f?red:white);
        }
        if(s.rpm>=0)p.ray(cx,cy,tip,82,109,white,3);
        p.text(neon?race:cond,speed.size()>2?61.f:73.f,cx,cy-6,speed);
        p.text(bold,16,cx,cy+29,unit);
        p.text(neon?race:cond,39,cx,cy+63,gear,bright);
        p.text(lcd,19,cx,cy+96,rpm+" RPM",theme);
        if(opt.boostGauge){
            float value=std::clamp(s.boost/20,0.f,1.f),angle=138+value*264;
            p.arc(62,123,46,138,402,ink,9,.52f);
            p.arc(62,123,46,138,402,white,3,.39f);
            if(neon)glow(62,123,46,138,angle,second,4);
            else p.arc(62,123,46,138,angle,theme,4);
            for(int j=0;j<=20;j++)p.ray(62,123,138+13.2f*j,j%5?40.f:35.f,43,white,1.4f,.84f);
            p.text(neon?race:cond,34,62,116,number(int(std::round(s.boost))),neon?second:theme);
            p.text(bold,13,62,140,"PSI");
            p.text(bold,14,62,163,"BOOST");
        }
        fuel(7,192);
        warnings(p,lights,129,36,time);
        return;
    }
    if(opt.boostGauge)meter(7,140,"BOOST",number(int(std::round(s.boost)))+" PSI",s.boost/20,theme);
    fuel(7,188);
    warnings(p,lights,129,89,time);

    if(retro||truck){
        // Digital staircase and a short, squared truck scale.
        int bars=truck?24:48;
        float step=336.f/bars;
        for(int i=0;i<bars;i++){
            float x=8+step*i,h=truck?20.f:8.f+std::min(i,34)*.92f;
            Color col=(i+.5f)/bars>=.88f?red:theme;
            p.rect(x,64-h,step-2,h,ink,1,.64f);
            p.rect(x,62-h,step-2,h,col,1,(i+.5f)/bars<=f?1:.28f);
        }
        int every=limit>9500?2:1;
        for(int tick=0;tick*1000<=limit;tick+=every){
            float x=9+334*(tick*1000.f/limit);
            float y=truck?28.f:40.f-std::min(34.f,48*tick*1000/limit)*.92f;
            p.text(lcd,16,x,y,number(tick),tick*1000>=limit*.88f?red:white);
        }
        p.text(lcd,18,343,85,rpm+" RPM",bright,1);
        p.text(digits,retro?79.f:88.f,345,142,speed,retro?theme:white,1);
        p.text(bold,18,343,198,unit,white,1);
        p.text(lcd,gear.size()>1?31.f:42.f,165,151,gear,theme);
        for(float x:{140.f,190.f}){
            p.line(x,126,x,177,theme,2);
            for(float y:{126.f,177.f})p.line(x,y,x+(165-x)*.34f,y,theme,2);
        }
        return;
    }

    constexpr float cx=241,cy=114;
    float start=bike?132.f:142.f,sweep=540-2*start;
    const float pos=start+f*sweep;
    p.arc(cx,cy,99,start,start+sweep,ink,17,.56f);
    if(sport||bike){
        const int n=bike?78:54;
        for(int i=0;i<n;i++){
            float t=(i+.5f)/n;
            float angle=start+t*sweep;
            bool on=t<=f;
            Color tint=t>=.89f?red:on?theme:white;
            p.ray(cx,cy,angle,bike?95.f:91.f,bike?104.f:107.f,tint,bike?3.5f:5.6f,on?1.f:t>.89f?.66f:.32f);
        }
    }else{
        p.arc(cx,cy,99,start,start+sweep,white,vintage?2.f:9.f,.39f);
        p.arc(cx,cy,99,start+.89f*sweep,start+sweep,red,vintage?3.f:9.f,.8f);
        p.arc(cx,cy,99,start,pos,bright,vintage?4.f:9.f);
    }
    int stride=limit>18000?4:limit>9500?2:1;
    for(int i=0;i*200<=limit;i++){
        float t=i*200.f/limit,angle=start+sweep*t;
        bool major=i%(5*stride)==0;
        if(!major&&!vintage&&!bike)continue;
        p.ray(cx,cy,angle,major?81.f:86.f,90,major&&t>.89f?red:white,major?2.f:1.f,major?.95f:.48f);
        if(major){
            p.text(vintage?serif:bold,17,cx+71*cosf(angle*rad),cy+71*sinf(angle*rad),number(i/5),t>.89f?red:white);
        }
    }
    if(s.rpm>=0)p.ray(cx,cy,pos,79.f,109,vintage?red:white,3.1f);
    p.text(digits,speed.size()>2?(vintage?51.f:62.f):vintage?66.f:76.f,cx,cy-9,speed);
    p.text(bold,16,cx,cy+31,unit);
    p.text(digits,gear.size()>1?29.f:39.f,cx,cy+62,gear,theme);
    p.line(cx-43,cy+62,cx-24,cy+62,theme,2,.8f);
    p.line(cx+24,cy+62,cx+43,cy+62,theme,2,.8f);
    p.text(bold,18,cx,cy+94,rpm+" RPM",bright);
}
