#include "app.hpp"
#include <cmath>
#include <cctype>
#include <map>
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 512
#include "stb_image.h"
#ifndef __SWITCH__
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#endif
namespace hn {
namespace {
using Color=uint32_t;
constexpr Color rgb(unsigned x) {return 0xff000000u|(x&255)<<16|(x&0xff00)|(x>>16);}
constexpr Color fg=rgb(0xf7fafc), sub=rgb(0xb8c4d2),muted=rgb(0x94a3b7),mint=rgb(0x58f0cd),
    bg=rgb(0x090f1c), dark=rgb(0x09231f),tile=rgb(0x192333),lineC=rgb(0x2a3648);
Color *px;
float clamp(float v){return std::max(0.f,std::min(v,1.f));}
Color mix(Color a,Color b,int t) {
    uint32_t inv=256-t;
    return 0xff000000|((((a&0xff00ff)*inv+(b&0xff00ff)*t)>>8)&0xff00ff)|
        ((((a&0xff00)*inv+(b&0xff00)*t)>>8)&0xff00);
}
void dot(int x,int y,Color c,float alpha=1) {
    if(unsigned(x)>=W||unsigned(y)>=H||alpha<=0) return;
    auto &v=px[y*W+x];v=alpha>=1?c:mix(v,c,int(256*alpha));
}
void box(int x,int y,int w,int h,int r,Color c,float opacity=1) {
    if(x>=0 && y>=0 && x+w<=W && y+h<=H && h>=2*r && w>=2*r) {
        auto span=[&](int row,int start,int n) {
            Color *v=px+row*W+start;
            if(opacity>=1)std::fill_n(v,n,c);
            else for(int i=0;i<n;++i)v[i]=mix(v[i],c,int(256*opacity));
        };
        for(int j=0;j<h;++j) {
            if(j>=r && j<h-r) {span(y+j,x,w);continue;}
            span(y+j,x+r,w-2*r);
            float v=r-std::min(j,h-1-j)-.5f;
            for(int i=0;i<r;++i) {
                float u=r-i-.5f;
                float a=clamp(r+.5f-sqrtf(u*u+v*v))*opacity;
                dot(x+i,y+j,c,a);dot(x+w-1-i,y+j,c,a);
            }
        }
        return;
    }
    for(int j=0;j<h;++j) for(int i=0;i<w;++i) {
        float u=std::max(0.f,r-std::min(i,w-1-i)-0.5f);
        float v=std::max(0.f,r-std::min(j,h-1-j)-0.5f);
        float coverage=u*v>0?clamp(r+0.5f-sqrtf(u*u+v*v)):1;
        dot(x+i,y+j,c,coverage*opacity);
    }
}
void circle(int x,int y,int r,Color c) {box(x-r,y-r,2*r,2*r,r,c);}
void line(float ax,float ay,float bx,float by,float width,Color c) {
    float dx=bx-ax,dy=by-ay,scale=1/std::max(.01f,dx*dx+dy*dy);
    for(int y=int(std::min(ay,by)-width);y<=int(std::max(ay,by)+width);++y)
    for(int x=int(std::min(ax,bx)-width);x<=int(std::max(ax,bx)+width);++x) {
        float t=clamp(((x-ax)*dx+(y-ay)*dy)*scale);
        float u=x-ax-t*dx,v=y-ay-t*dy;
        dot(x,y,c,clamp(width/2+.5f-sqrtf(u*u+v*v)));
    }
}
struct Face {
    Bytes data;
    stbtt_fontinfo f{};
    bool load(const string &name) {
        data=readAll(assets+name+".ttf",1024*1024);
        return !data.empty() && stbtt_InitFont(&f,data.data(),0);
    }
};
Face normal,heavy;
struct Glyph {
    int w=0,h=0,x=0,y=0;
    Bytes alpha;
};
std::map<unsigned,Glyph> glyphs;
int text(int x,int baseline,int size,const string &s,Color c,bool bold=false,bool draw=true,float extra=0) {
    Face &font=bold?heavy:normal;
    if(font.data.empty()) return 0;
    auto *f=&font.f;
    float scale=stbtt_ScaleForMappingEmToPixels(f,size),at=x;
    for(size_t i=0;i<s.size();++i) {
        int ch=(unsigned char)s[i],adv,lsb;
        stbtt_GetCodepointHMetrics(f,ch,&adv,&lsb);
        if(draw && ch!=32) {
            // Restrict cached glyphs to the sizes actually used by the UI.
            unsigned id=unsigned(ch)|(unsigned(size)<<8)|(bold?1u<<21:0);
            if(glyphs.size()>=1800)glyphs.clear();
            auto &glyph=glyphs[id];
            if(glyph.alpha.empty()) {
                uint8_t *bitmap=stbtt_GetCodepointBitmap(f,scale,scale,ch,&glyph.w,&glyph.h,&glyph.x,&glyph.y);
                if(bitmap) {
                    glyph.alpha.assign(bitmap,bitmap+glyph.w*glyph.h);
                    stbtt_FreeBitmap(bitmap,nullptr);
                }
            }
            if(!glyph.alpha.empty()) {
                int left=int(at+.5f)+glyph.x;
                for(int j=0;j<glyph.h;++j)for(int k=0;k<glyph.w;++k) {
                    int a=glyph.alpha[j*glyph.w+k];
                    if(a)dot(left+k,baseline+glyph.y+j,c,a/255.f);
                }
            }
        }
        at+=adv*scale+extra;
        if(i+1<s.size())at+=scale*stbtt_GetCodepointKernAdvance(f,ch,(unsigned char)s[i+1]);
    }
    return int(at-x+.5f);
}
int width(int size,const string&s,bool b=false) {return text(0,0,size,s,fg,b,false);}
void center(int x,int y,int size,const string&s,Color c,bool b=false) {
    text(x-width(size,s,b)/2,y,size,s,c,b);
}
void right(int x,int y,int size,const string&s,Color c,bool b=false) {
    text(x-width(size,s,b),y,size,s,c,b);
}
string fit(const string &s,int w,int size,bool b=false) {
    if(width(size,s,b)<=w)return s;
    string t=s;
    while (!t.empty() && width(size,t+"...",b)>w)t.pop_back();
    return t+"...";
}
void paragraph(int x,int baseline,int w,int size,int spacing,int lines,string s,Color color) {
    for(int i=0;i<lines && !s.empty();++i) {
        if(i==lines-1) {text(x,baseline,size,fit(s,w,size),color);break;}
        size_t to=0,at=0;
        while(at<s.size()) {
            auto end=s.find(' ',at);
            if(end==string::npos) end=s.size();
            if(width(size,s.substr(0,end))>w) break;
            to=end;at=end+1;
        }
        if(!to) {text(x,baseline,size,fit(s,w,size),color);break;}
        text(x,baseline,size,s.substr(0,to),color);
        s=to<s.size()?s.substr(to+1):"";
        baseline+=spacing;
    }
}
void brand(int x,int y,int k) {
    // A console pad tucked inside a house.
    for(int j=0;j<18*k;++j) {
        int half=int((j+1)*1.12f);
        box(x+20*k-half,y+2*k+j,2*half+1,1,0,mint);
    }
    box(x+3*k,y+17*k,34*k,20*k,5*k,mint);
    line(x+k,y+18*k,x+20*k,y+2*k,4*k,mint);
    line(x+20*k,y+2*k,x+39*k,y+18*k,4*k,mint);
    box(x+7*k,y+18*k,26*k,14*k,6*k,dark);
    line(x+12*k,y+25*k,x+18*k,y+25*k,2*k,mint);
    line(x+15*k,y+22*k,x+15*k,y+28*k,2*k,mint);
    circle(x+24*k,y+27*k,2*k,mint);circle(x+28*k,y+23*k,2*k,mint);
}
void arrow(int x,int y,Color c) {
    line(x,y-10,x,y+3,2.4,c);line(x-6,y-2,x,y+4,2.4,c);line(x+6,y-2,x,y+4,2.4,c);
    line(x-10,y+5,x-10,y+9,2.4,c);line(x+10,y+5,x+10,y+9,2.4,c);
    line(x-10,y+9,x+10,y+9,2.4,c);
}
void play(int x,int y,Color c) {
    for(int i=0;i<=17;++i) line(x-6+i,y-(17-i)*.63f,x-6+i,y+(17-i)*.63f,1.6f,c);
}
void check(int x,int y,Color c) {
    line(x-6,y,x-2,y+4,2.5f,c);line(x-2,y+4,x+6,y-5,2.5f,c);
}
void grid(int x,int y,int side,Color c) {
    for(int i:{-1,1}) for(int j:{-1,1})
        box(x+i*(side+4)/2-side/2,y+j*(side+4)/2-side/2,side,side,3,c);
}
struct Art {
    int w=0,h=0;
    unsigned char *data=nullptr;
    ~Art(){stbi_image_free(data);}
};
std::map<string,Art> cache;
const Art &art(const Game&g) {
    auto it=cache.find(g.art);
    if(it!=cache.end())return it->second;
    if(cache.size()>=16)cache.clear();
    auto &a=cache[g.art];
    if(g.art.empty())return a;
    auto content=readAll(g.cover(),6*1024*1024);
    int channels;
    if(!content.empty() && stbi_info_from_memory(content.data(),int(content.size()),&a.w,&a.h,&channels)
        && a.w>0 && a.h>0 && a.w<=512 && a.h<=512)
        a.data=stbi_load_from_memory(content.data(),int(content.size()),&a.w,&a.h,&channels,4);
    return a;
}
void sprite(const Art &a,int x,int y,int size,int opacity=256,bool shadow=false) {
    if(!a.data)return;
    int h=size*a.h/std::max(a.w,a.h);
    int w=size*a.w/std::max(a.w,a.h);
    x+=(size-w)/2;y+=(size-h)/2;
    if(w<1 || h<1 || w>W || x<0 || y<0 || x+w>W || y+h>H)return;
    int columns[W];
    for(int i=0;i<w;++i)columns[i]=i*a.w/w*4;
    for(int j=0;j<h;++j) for(int i=0;i<w;++i) {
        auto p=a.data+(j*a.h/h*a.w)*4+columns[i];
        if(!p[3]) continue;
        auto &out=px[(y+j)*W+x+i];
        Color src=shadow?rgb(0x030910):0xff000000u|(p[2]<<16)|(p[1]<<8)|p[0];
        out=mix(out,src,(p[3]+1)*opacity/256);
    }
}
void thumb(const Game&g,int x,int y,int w,int h,int r) {
    auto &a=art(g);
    box(x,y,w,h,r,rgb(0x26363e));
    if(a.data)sprite(a,x+(w-h)/2+4,y+4,h-8);
    else center(x+w/2,y+h/2+h/6,h/2,g.title.substr(0,1),fg,true);
}
struct Wallpaper {
    string id;
    vector<Color> data;
};
Wallpaper wallpaper;
void wallpaperFor(const Art &a,const string &id) {
    if(wallpaper.id==id && wallpaper.data.size())return;
    wallpaper.id=id;
    wallpaper.data.resize(W*H);
    auto saved=px;
    px=wallpaper.data.data();
    int r=0,g=0,b=0,count=0;
    if(a.data) {
        int step=std::max(1,a.w*a.h/1000);
        for(int i=0;i<a.w*a.h;i+=step){
            const auto *c=a.data+4*i;
            if(c[3]<160 || c[0]+c[1]+c[2]<215)continue;
            r+=c[0];g+=c[1];b+=c[2];count++;
        }
    }
    Color tint=count?rgb((r/count<<16)|(g/count<<8)|b/count):mint;
    // Compute a low resolution light field once for each selection. The icon
    // stays at its original pixel boundaries while the light spreads behind it.
    constexpr int step=8,gw=W/step+1,gh=H/step+1;
    Color field[gh][gw];
    for(int j=0;j<gh;++j)for(int i=0;i<gw;++i) {
        float x=i*step/(float)W,y=j*step/(float)H;
        float dx=x-.753f,dy=y-.456f;
        float glow=std::max(0.f,1.f-2.55f*dx*dx-1.23f*dy*dy);
        float light=glow*glow;
        float beam=clamp(1.f-fabsf(y-.81f+.28f*x+.08f*sinf(x*5.f))*2.4f);
        Color v=mix(rgb(0x080e1b),rgb(0x103f4e),int(230*light));
        v=mix(v,rgb(0x13aa9c),int(62*beam*beam*light));
        v=mix(v,tint,int(91*light*light*light));
        v=mix(v,rgb(0x070b14),int(219*clamp((y-.64f)*2.9f)));
        field[j][i]=v;
    }
    for(int y=0;y<H;++y) {
        int j=y/step,fy=y%step*(256/step);
        Color scan[gw];
        for(int i=0;i<gw;++i)scan[i]=mix(field[j][i],field[j+1][i],fy);
        for (int x=0;x<W;++x) px[y*W+x]=mix(scan[x/step],scan[x/step+1],(x%step)*(256/step));
    }
    // Thin light trails around the original executable icon.
    for(int k=0;k<22;++k)for(int i=0;i<W;i+=2) {
        float x=float(i)/W;
        float y=585-270*x+72*sinf(5.7f*x-1.22f)+k*(1.5f+3.9f*sinf(x*5.16f));
        float alpha=.082f*x*(1-.028f*k);
        for(int t=0;t<2;++t) {
            dot(i+t,int(y),fg,alpha*(1-(y-int(y))));
            dot(i+t,int(y)+1,fg,alpha*(y-int(y)));
        }
    }
    uint32_t seed=92765;
    auto rnd=[&](){seed=seed*1664525u+1013904223u;return (seed>>8)/16777216.f;};
    for(int i=0;i<145;++i){
        int x=440+int(840*rnd()),y=90+int(510*rnd());
        float alpha=(x-440)/840.f*rnd()*.67f;
        dot(x,y,fg,alpha);dot(x+1,y,fg,alpha*.55f);dot(x,y+1,fg,alpha*.45f);
        if(i%8==0)box(x-2,y-2,5,5,2,tint,alpha*.24f);
    }
    if(a.data) {
        int size=a.w<=64 && a.w==a.h?(442/a.w)*a.w:432;
        sprite(a,946-size/2,367-size/2+11,size,85,true);
        sprite(a,946-size/2,367-size/2,size);
    }
    px=saved;
}
void background(const Game *g) {
    if(g) {
        wallpaperFor(art(*g),g->art);
        memcpy(px,wallpaper.data.data(),W*H*4);
    } else {
        for (int y=0;y<H;++y)std::fill_n(px+y*W,W,mix(bg,rgb(0x112638),int(150*(H-y)/H)));
    }
}
void keycap(int x,int y,const string &s) {
    circle(x,y,12,rgb(0xc6cedb));center(x,y+5,14,s,bg,true);
}
void header(const App &app) {
    brand(61,30,1);
    int end=115+text(115,60,30,"House",fg,true,true,-1);
    text(end+1,60,30,"NX",mint,true,true,-1);
    box(277,34,1,30,0,lineC);
    text(309,57,20,"Games",app.tab==Home?fg:muted,app.tab==Home);
    text(418,57,20,"Library",app.tab==Library?fg:muted,app.tab==Library);
    text(531,57,20,"Settings",app.tab==Mapping?fg:muted,app.tab==Mapping);
    if(app.tab!=Settings)box(app.tab==Home?325:app.tab==Library?435:554,71,32,3,1,mint);
    // Digital clock and local library indicator.
    right(1217,57,21,app.clockText,fg,true);
    if(!app.cfg.valid())return;
    // Cloud indicates server sync, independent of Wi-Fi signal strength.
    Color c=app.online?mint:fg;
    circle(1121,51,7,c);circle(1129,47,10,c);circle(1137,51,7,c);
    box(1121,51,16,7,0,c);
    if(app.online)check(1129,48,dark);
    else {line(1116,37,1140,60,4,dark);line(1116,36,1140,59,2,fg);}
}
void footer(const App &app) {
    box(62,648,1156,1,0,lineC);
    if(app.tab==Mapping) {
        if(app.mode==ConfirmRemove || app.mode==ConfirmReset || app.mode==AddGame)return;
        if(!app.status.empty())text(64,688,17,fit(app.status,530,17),sub);
        else if(app.mode==Browse) {
            int sign=app.sidebar<0?-1:1;
            circle(76,682,12,rgb(0xc6cedb));
            line(76-3*sign,677,76+2*sign,682,2,dark);
            line(76-3*sign,687,76+2*sign,682,2,dark);
            text(100,688,17,app.sidebar<0?"Profiles":app.sidebar==app.addRow()?"Library":"Controls",sub);
        }
        if(app.mode==Browse) {
            if(!app.available.empty()) {keycap(704,682,"X");text(726,688,17,"Add Game",fg);}
            if(app.sidebar<0 || (app.sidebar>0 && app.sidebar<app.addRow())) {
                keycap(851,682,"Y");text(873,688,17,app.sidebar<0?"Reset":"Remove",fg);
            }
        }
        keycap(995,682,"A");text(1017,688,17,app.mode==Pick?"Save":app.sidebar<0?"Assign":"Select",fg);
        keycap(1138,682,"B");text(1160,688,17,"Back",fg);
        return;
    }
    circle(69,682,5,app.online?mint:muted);
    string msg=app.status.empty()?(app.online?"Server connected":app.cfg.valid()?"Offline library":"Local library"):app.status;
    text(86,688,17,fit(msg,570,17),sub);
    const int xs[]={714,851,995,1138};
    const char *letters[]={"X","Y","A","B"};
    const char *labels[]={"Refresh",app.tab==Settings?"FPS":"Details",app.tab==Settings?(app.setting==2?"Sync":"Toggle"):"Select",app.tab==Home?"Exit":"Back"};
    for(int i=0;i<4;++i) {
        keycap(xs[i],682,letters[i]);text(xs[i]+22,688,17,labels[i],fg);
    }
}
string actionText(GameAction action) {
    switch(action) {
        case GameAction::Play:return "Play";
        case GameAction::Download:return "Download";
        case GameAction::Update:return "Update";
        case GameAction::Conflict:return "Conflict";
        default:return "Reload library";
    }
}
void primary(int x,int y,int w,const string &s) {
    box(x,y,w,55,28,fg);
    int offset=(w-width(20,s,true)-35)/2;
    if(s=="Open library" || s=="Reload library")grid(x+offset+9,y+27,8,dark);
    else if(s=="Play")play(x+offset+10,y+27,dark);
    else arrow(x+offset+11,y+27,dark);
    text(x+offset+36,y+35,20,s,dark,true);
}
void homePage(const App &app) {
    const Game &g=*app.current();
    const int n=std::min(10,int(app.games.size()));
    int pos=64;
    for(int i=0;i<=n;++i) {
        bool active=app.focusLibrary?i==n:i==app.index-app.railStart();
        int side=active?108:78;
        int x=pos,y=110;
        if(active) {
            box(x-5,y-5,side+10,side+10,21,fg);
            box(x-3,y-3,side+6,side+6,19,bg);
        }
        box(x,y,side,side,16,active?rgb(0x2c3942):rgb(0x21303e));
        box(x+1,y+1,side-2,side-2,15,active?rgb(0x182a32):rgb(0x172432));
        if(i<n) {
            const auto &entry=app.games[app.railStart()+i];
            auto &a=art(entry);
            if(a.data) sprite(a,x+side/12,y+side/12,side-2*(side/12));
            else center(x+side/2,y+side*2/3,side/2,entry.title.substr(0,1),fg,true);
            if(entry.action(app.cfg,true)==GameAction::Update)circle(x+side-10,y+9,6,mint);
        } else grid(x+side/2,y+side/2,active?16:13,active?mint:sub);
        if(active) text(x+side+22,217,17,fit(i==n?"Game library":g.title,1217-x-side-22,17),sub);
        pos+=side+17;
    }
    if (app.focusLibrary) {
        text(64,331,16,"COLLECTION",mint,true,true,2);
        text(61,416,61,"Game library",fg,true,true,-2);
        text(64,459,20,"Browse your catalog and installed games.",sub);
        primary(63,504,236,"Open library");
        return;
    }
    string kind=g.genre.empty()?"Game":g.genre;
    for(auto &ch:kind)ch=char(std::toupper((unsigned char)ch));
    int at=65+text(65,332,15,kind,mint,true,true,2);
    for (auto entry:{g.year,"v"+g.displayVersion(),formatBytes(g.displayBytes())}) {
        if(entry.empty())continue;
        circle(at+16,326,2,sub);
        at+=32+text(at+32,332,16,entry,sub);
    }
    int size=64;
    while(size>30 && width(size,g.title,true)>650)size-=2;
    text(61,410,size,fit(g.title,660,size,true),fg,true,true,-1.8f);
    paragraph(65,451,536,19,27,2,g.description,rgb(0xc6d2df));
    primary(63,505,235,actionText(g.action(app.cfg)));
    circle(351,532,29,fg);circle(351,532,28,rgb(0x293745));
    if(g.action(app.cfg,true)==GameAction::Update)arrow(351,532,mint);
    else for(int i:{-9,0,9})circle(351+i,532,3,fg);
}
void library(const App &app) {
    text(61,143,36,"Game library",fg,true);
    right(1217,141,18,std::to_string(app.index+1)+"  /  "+std::to_string(app.games.size()),sub);
    for(int i=0;i<5 && app.listStart()+i<int(app.games.size());++i) {
        int pos=app.listStart()+i,y=167+i*92;
        const auto &g=app.games[pos];
        bool focus=pos==app.index;
        box(62,y,1156,82,14,focus?mint:tile);
        box(64,y+2,1152,78,12,focus?rgb(0x133337):tile);
        thumb(g,76,y+9,114,64,8);
        text(211,y+35,22,fit(g.title,508,22,true),fg,true);
        text(211,y+60,16,g.genre+"    /    "+g.year,sub);
        string state=g.conflict()?"Path conflict":g.installed.empty()?"Not installed":g.action(app.cfg,true)==GameAction::Update?"Update available":"Installed";
        text(755,y+34,17,state,g.installed.empty()?sub:mint,true);
        text(755,y+59,15,"v"+g.displayVersion()+"    /    "+formatBytes(g.displayBytes()),muted);
        box(1032,y+18,161,46,23,focus?mint:lineC);
        center(1112,y+48,17,actionText(g.action(app.cfg)),focus?dark:fg,true);
    }
}
void settings(const App &app) {
    text(62,179,39,"Server",fg,true);
    text(64,224,18,string("HouseNX   /   v")+launcherVersion,muted,true);
    const char *titles[]={"Sync on launch","Auto-update installed games","Sync now"};
    string values[]={app.cfg.check?"On":"Off",app.cfg.automatic?"On":"Off",">"};
    for(int i=0;i<3;++i) {
        int y=155+70*i;
        bool focus=app.setting==i;
        box(438,y,779,60,12,focus?mint:tile);
        text(462,y+37,18,titles[i],focus?dark:fg,true);
        right(1191,y+37,17,fit(values[i],485,17),focus?dark:sub);
    }
}
void globe(int x,int y,Color c) {
    constexpr float pi=3.14159265f;
    for(int i=0;i<32;++i) {
        float a=i*pi/16,b=(i+1)*pi/16;
        for(float w:{11.f,5.f})line(x+w*cosf(a),y+11*sinf(a),x+w*cosf(b),y+11*sinf(b),1.8f,c);
    }
    line(x-11,y,x+11,y,1.8f,c);
}
void scrollButtons(int x,int y) {
    for(int s:{-1,1}) {
        int cx=x+s*20;
        circle(cx,y,16,tile);
        line(cx-5,y-2*s,cx,y+3*s,2,fg);
        line(cx+5,y-2*s,cx,y+3*s,2,fg);
    }
}
void gamePicker(const App &a) {
    int top=a.pickerTop(),bottom=top+152+a.pickerRows()*74;
    box(0,0,W,H,0,rgb(0x030711),.8f);
    box(308,top,664,bottom-top,23,lineC);
    box(309,top+1,662,bottom-top-2,22,rgb(0x132032));
    text(340,top+52,26,"Add from Library",fg,true);
    if(a.available.size()>5) {
        right(841,top+49,16,std::to_string(a.libraryRow+1)+" / "+std::to_string(a.available.size()),sub);
        scrollButtons(900,top+43);
    }
    for(int i=0;i<a.pickerRows();++i) {
        int pos=a.pickerStart()+i,y=top+80+74*i;
        const auto &game=a.games[a.available[pos]];
        bool focus=pos==a.libraryRow;
        box(334,y,612,66,13,focus?mint:tile);
        thumb(game,346,y+9,48,48,10);
        text(411,y+40,20,fit(game.title,472,20,true),focus?dark:fg,true);
        if(focus) {
            line(907,y+33,925,y+33,2.6f,dark);
            line(916,y+24,916,y+42,2.6f,dark);
        }
    }
    keycap(701,bottom-36,"A");text(724,bottom-30,17,"Add",fg);
    keycap(837,bottom-36,"B");text(860,bottom-30,17,"Cancel",fg);
}
void mappingList(const App &a) {
    using namespace controls;
    text(62,142,30,"Button mapping",fg,true);
    if(a.profiles.size()>5)scrollButtons(368,131);
    int shown=std::min(5,int(a.profiles.size()));
    for(int i=0;i<=shown;++i) {
        int row=i==0?0:a.firstProfile()+i;
        int y=168+66*i;
        bool focus=a.sidebar==row,active=a.activeProfile==row;
        Color c=focus?dark:active?mint:fg;
        box(63,y,340,58,14,focus?mint:active?rgb(0x14393e):tile);
        if(row==0)globe(96,y+29,c);
        else thumb(a.profileGame(row),77,y+10,38,38,9);
        string name=row==0?"Global":a.profileGame(row).title;
        text(126,y+36,18,fit(name,222,18,true),c,true);
        if(active)check(374,y+29,c);
    }
    int addY=168+66*(shown+1);
    bool adding=a.sidebar==a.addRow();
    Color plus=adding?dark:a.available.empty()?muted:mint;
    box(63,addY,340,58,14,adding?mint:lineC);
    if(!adding)box(64,addY+1,338,56,13,rgb(0x101e2d));
    line(87,addY+29,105,addY+29,2.3f,plus);
    line(96,addY+20,96,addY+38,2.3f,plus);
    text(126,addY+36,18,"Add Game",plus,true);

    right(1137,138,16,std::to_string(a.slot+1)+" / "+std::to_string(Count),sub);
    scrollButtons(1182,131);
    for(int i=0;i<7;++i) {
        int j=i+a.firstSlot(),y=168+i*66;
        bool focus=a.sidebar<0 && j==a.slot;
        Color c=focus?dark:fg;
        box(437,y,780,58,13,focus?mint:tile);
        int w=std::max(36,width(17,buttons[j],true)+24);
        box(454,y+11,w,36,12,focus?rgb(0x34cfb0):rgb(0x293c50));
        center(454+w/2,y+35,17,buttons[j],c,true);
        int value=a.mapped(j);
        bool custom=(a.perGame()?a.overrides:a.global).values[j]!=Inherit;
        Color action=focus?dark:custom?mint:value==Off?muted:fg;
        right(1189,y+36,19,label(value),action,true);
        if(custom && focus)circle(1173-width(19,label(value),true),y+29,4,dark);
    }
}
void mapping(const App &a) {
    using namespace controls;
    if(a.mode==Pick) {
        string target=a.perGame()?a.profileGame(a.activeProfile).title:"Global";
        text(63,143,29,string("Assign   /   ")+buttons[a.slot],fg,true);
        right(1215,142,18,fit(target,410,18),mint);
        int cols=a.columns(),w=1152/cols;
        for(int i=0;i<size(a.slot);++i) {
            int x=64+i%cols*w,y=179+i/cols*50;
            auto e=option(a.slot,i);
            bool selected=i==a.choice;
            string name=i==0 && a.perGame()?"Use global":e.label;
            box(x,y,w-7,43,10,selected?mint:tile);
            center(x+(w-7)/2,y+28,17,name,selected?dark:i<6||cols==5?mint:fg,true);
        }
        if(cols==5) {
            int value=option(a.slot,a.choice).value;
            if(value==Inherit)value=a.perGame()?a.inherited(a.slot):defaults[a.slot];
            string desc=value==Cursor?"Move the mouse pointer":value==WASD?"Move with W, A, S and D":
                value==Arrows?"Move with the arrow keys":"Ignore movement on this stick";
            bool keys=value==WASD || value==Arrows;
            if(keys)for(int k=0;k<4;++k) {
                const char *wasd[]={"W","A","S","D"};
                const char *dirs[]={"Up","Left","Down","Right"};
                int x=604+(k==0?0:k-2)*82,y=k==0?308:389;
                box(x,y,72,71,17,lineC);
                box(x+2,y+2,68,65,15,tile);
                center(x+36,y+42,value==WASD?24:16,value==WASD?wasd[k]:dirs[k],mint,true);
            }
            center(640,keys?516:381,24,desc,fg,true);
        }
        return;
    }
    mappingList(a);
    if(a.mode==AddGame)gamePicker(a);
    if(a.mode==ConfirmReset || a.mode==ConfirmRemove) {
        bool remove=a.mode==ConfirmRemove;
        box(0,0,W,H,0,rgb(0x030711),.75);
        box(316,226,648,261,22,tile);
        center(640,291,29,remove?"Remove profile?":a.perGame()?"Reset this game?":"Reset global controls?",fg,true);
        string detail=remove?a.profileGame(a.sidebar).title+" will use Global.":
            a.perGame()?"This game will use Global.":"Game profiles will stay in place.";
        center(640,338,18,fit(detail,565,18),sub);
        box(397,375,222,60,18,mint);center(508,412,18,remove?"A   Remove":"A   Reset",dark,true);
        box(658,375,222,60,18,lineC);center(769,412,18,"B   Cancel",fg,true);
    }
}
void overlay(const App &app) {
    box(0,0,W,H,0,rgb(0x030711),.76);
    box(310,153,660,395,24,lineC);
    box(311,154,658,393,23,rgb(0x152032));
    if(app.mode==Detail && app.current()) {
        auto &g=*app.current();
        text(361,211,15,"GAME DETAILS",mint,true,true,2);
        text(359,263,32,fit(g.title,550,32,true),fg,true);
        paragraph(360,303,559,18,24,3,g.description,sub);
        bool update=g.action(app.cfg,true)==GameAction::Update;
        string state=g.conflict()?"Path conflict":g.installed.empty()?"Not installed":
                     update?"Installed v"+g.installed:"Installed";
        text(360,393,17,"v"+(update?g.version:g.displayVersion())+"    /    "+
            formatBytes(update?g.bytes:g.displayBytes())+"    /    "+state,mint,true);
        primary(359,445,238,actionText(g.action(app.cfg,true)));
        keycap(811,472,"B");text(832,478,17,"Back",sub);
    } else {
        const auto &task=app.job.task;
        int stage=task.stage.load();
        string msg=stage==4?"Checking package":stage==3?"Downloading game":stage==2?"Fetching artwork":"Syncing library";
        if(task.cancel)msg="Cancelling";
        center(640,247,32,msg,fg,true);
        uint64_t done=task.done.load(),total=task.total.load();
        bool determinate=total && stage>=3;
        string value=determinate?formatBytes(done)+"  /  "+formatBytes(total):"HouseNX";
        center(640,298,19,value,sub);
        box(368,344,544,10,5,lineC);
        int n=determinate?int(std::min<uint64_t>(544,544*done/total)):0;
        if(n)box(368,344,n,10,std::min(5,n/2),mint);
        if(determinate) center(640,395,21,std::to_string(std::min<uint64_t>(100,100*done/total))+"%",mint,true);
        keycap(595,459,"B");text(619,465,18,"Cancel",fg,true);
    }
}
}
void clearArt(){cache.clear();wallpaper.data.clear();}
void render(const App &app,uint32_t *pixels) {
    px=pixels;
    static bool ready=normal.load("medium")&&heavy.load("heavy");
    if(!ready) {std::fill_n(px,W*H,bg);return;}
    background(app.tab==Home?app.current():nullptr);
    header(app);
    if(app.tab==Mapping)mapping(app);
    else if(app.tab==Settings)settings(app);
    else if(!app.current()) {
        grid(640,265,24,mint);center(640,355,35,"Your library is empty",fg,true);
        center(640,398,19,app.cfg.valid()?"Sync your catalog to get started.":"Add a GameHouse port to /switch/HouseNX/games/.",sub);
        primary(525,447,230,app.cfg.valid()?"Sync library":"Reload library");
    } else if(app.tab==Home)homePage(app);
    else library(app);
    footer(app);
    if(app.mode==Detail || app.mode==Busy)overlay(app);
}
void composeFrame(const App &app,uint32_t *pixels,const uint32_t *base,bool repaint,int focus,int fps,int cost) {
    px=pixels;
    int pos=app.focusLibrary?std::min(10,int(app.games.size())):app.index-app.railStart();
    int left=64+95*pos;
    bool rail=app.tab==Home && app.current() && app.mode==Browse;
    // libnx keeps the same linear shadow buffer between swaps. Restore just the
    // rectangles covered by the previous overlay when the base is unchanged.
    if(repaint)memcpy(px,base,W*H*4);
    else {
        auto restore=[&](int x,int y,int w,int h) {
            for(int row=y;row<y+h;++row)memcpy(px+row*W+x,base+row*W+x,w*4);
        };
        if(rail)restore(left-12,98,132,132);
        if(app.meter)restore(808,28,246,40);
    }
    if(focus>0 && rail) {
        // Only the focus outline changes between adjacent animation frames.
        for(int i=-12;i<120;++i)for(int j=-12;j<120;++j) {
            int dx=std::max(0,std::max(16-i,i-91));
            int dy=std::max(0,std::max(16-j,j-91));
            int square=dx*dx+dy*dy;
            if(square<21*21 || square>28*28)continue;
            dot(left+i,110+j,mint,focus*.05f*(28-sqrtf(float(square)))/7);
        }
    }
    if(app.meter) {
        char buf[64];
        if(fps<0)snprintf(buf,sizeof(buf),"FPS  --");
        else snprintf(buf,sizeof(buf),"%d FPS    %d.%d ms",fps,cost/10,cost%10);
        box(808,28,246,40,10,bg,.9f);
        center(931,54,17,buf,mint,true);
    }
}
#ifndef __SWITCH__
void makeIcon() {
    vector<Color> scratch(W*H,bg);px=scratch.data();
    brand(28,36,5);
    vector<Color> data(256*256);
    for(int i=0;i<256;++i)std::copy_n(px+i*W,256,data.data()+256*i);
    stbi_write_jpg("build/icon.jpg",256,256,4,data.data(),95);
}
void preview(const string&file,const App &app) {
    vector<Color> frame(W*H);render(app,frame.data());
    stbi_write_png(file.c_str(),W,H,4,frame.data(),W*4);
}
#endif
}
