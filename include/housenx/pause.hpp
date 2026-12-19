#pragma once
// Optional in-game overlay. Include this in the Switch port, not in the launcher.
// Generate pause_text.inc with tools/pause_text.py before compiling.
#include <switch.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace housenx {
constexpr const char *launcher="sdmc:/switch/HouseNX/HouseNX.nro";
constexpr u64 chord=HidNpadButton_Plus|HidNpadButton_Minus;
// Keep Quit for source compatibility with ports built against the first header.
// Physical shortcuts only return Play or Pause. The menu owns the exit decision.
enum class Command { Play, Pause, Quit };

// Treat an isolated + release as Pause too. The two buttons may arrive
// on different polls without ever overlapping.
// Hold mapped - briefly for the other order. Replay a short solo tap once.
struct Shortcut {
    bool plus=false,minus=false;
    u32 since=0;
    Command read(u64 &down,u64 &held,u32 ms) {
        if(down&HidNpadButton_Plus)plus=true;
        if((held&chord)==chord || (plus && !(held&HidNpadButton_Plus))) {
            plus=minus=false;
            return Command::Pause;
        }
        if(down&HidNpadButton_Minus) {minus=true;since=ms;}
        if(minus) {
            if((held&HidNpadButton_Minus) && ms-since<150) {
                down&=~u64(HidNpadButton_Minus);
                held&=~u64(HidNpadButton_Minus);
            } else {
                minus=false;
                down|=HidNpadButton_Minus;
                held|=HidNpadButton_Minus;
            }
        }
        return Command::Play;
    }
};

inline bool returnToLauncher() {
    if(!envHasNextLoad())return false;
    auto f=std::fopen(launcher,"rb");
    if(!f)return false;
    char header[20];
    bool valid=std::fread(header,1,sizeof(header),f)==sizeof(header) &&
               !std::memcmp(header+16,"NRO0",4);
    std::fclose(f);
    return valid && R_SUCCEEDED(envSetNextLoad(launcher,launcher));
}

namespace overlay {
struct Label {int w,h;const unsigned char *data;};
#include "pause_text.inc"
constexpr u16 rgb(int r,int g,int b) {return ((r>>3)<<11)|((g>>2)<<5)|(b>>3);}
constexpr u16 ink=rgb(8,27,37), light=rgb(245,249,255), mint=rgb(85,239,207);
constexpr int rowY(int index) {return 302+index*84;}
struct Canvas {
    u16 *pixels;
    int stride;
    void box(int x,int y,int w,int h,int radius,u16 color) {
        for(int i=0;i<h;++i) {
            int j=std::max(0,radius-1-std::min(i,h-1-i)),inset=0;
            while((radius-inset)*(radius-inset)+j*j>radius*radius)++inset;
            std::fill_n(pixels+(y+i)*stride+x+inset,w-2*inset,color);
        }
    }
    void label(const Label &l,int x,int cy,u16 color) {
        auto p=l.data;
        int left=0,opacity=0;
        for(int y=0;y<l.h;++y) {
            auto dst=pixels+(cy-l.h/2+y)*stride+x;
            for(int col=0;col<l.w;++col) {
                if(!left) {opacity=*p>>4;left=(*p++&15)+1;}
                --left;
                if(opacity==0)continue;
                u16 bg=dst[col];
                auto blend=[&](int mask) {
                    return ((int(bg&mask)*(15-opacity)+int(color&mask)*opacity)/15)&mask;
                };
                dst[col]=blend(0xf800)|blend(0x07e0)|blend(31);
            }
        }
    }
};
}

// Draw over a freshly restored, frozen 1280x720 RGB565 frame. Stride is in pixels.
struct PauseMenu {
    int choice=0;
    bool failed=false;
    void draw(u16 *pixels,int stride) const {
        using namespace overlay;
        for(int y=0;y<720;++y)for(int x=0;x<1280;++x) {
            u16 &p=pixels[y*stride+x];
            p=((p>>2)&0x39e7)+rgb(4,8,12);
        }
        Canvas c{pixels,stride};
        c.box(387,201,506,334,28,rgb(35,56,71));
        c.box(389,203,502,330,26,rgb(13,26,41));
        c.box(426,240,9,30,4,mint);
        c.box(441,240,9,30,4,mint);
        c.label(title,469,254,light);
        for(int i=0;i<2;++i) {
            int y=rowY(i);
            const bool active=choice==i;
            u16 fg=active?ink:light;
            c.box(420,y,440,70,14,active?mint:rgb(30,45,63));
            if(!i) {
                for(int k=-11;k<=11;++k)
                    std::fill_n(pixels+(y+35+k)*stride+449,20-std::abs(k)*5/3,fg);
            } else {
                for(int k=0;k<=10;++k)
                    std::fill_n(pixels+(y+24+k)*stride+458-k,1+2*k,fg);
                c.box(451,y+34,15,11,1,fg);
                c.box(456,y+39,5,6,0,active?mint:rgb(30,45,63));
            }
            c.label(i?leave:resume,491,y+35,fg);
        }
        u16 muted=rgb(187,204,220);
        if(failed)c.label(unavailable,640-unavailable.w/2,493,muted);
        else {
            c.box(524,481,24,24,12,muted);
            c.label(a,536-a.w/2,493,ink);
            c.label(hint,556,493,muted);
            c.box(644,481,24,24,12,muted);
            c.label(b,656-b.w/2,493,ink);
            c.label(back,676,493,muted);
        }
    }

    // Call from the game's main thread with simulation and audio suspended.
    // A true result requests the game's normal save and shutdown path.
    template<class Present>
    bool run(PadState &pad,Present present) {
        bool armed=false,redraw=true;
        while(appletMainLoop()) {
            if(redraw) {present(*this);redraw=false;}
            svcSleepThread(16000000);
            padUpdate(&pad);
            const auto held=padGetButtons(&pad), down=padGetButtonsDown(&pad);
            HidTouchScreenState t{};
            bool touch=hidGetTouchScreenStates(&t,1) && t.count;
            if(!armed) {
                if(!(held&(chord|HidNpadButton_A|HidNpadButton_B)) && !touch)armed=true;
                continue;
            }
            if((down&HidNpadButton_B) || ((held&chord)==chord && (down&chord)))return false;
            if(down&(HidNpadButton_AnyUp|HidNpadButton_AnyDown)) {
                choice^=1;
                redraw=true;
                failed=false;
            }
            bool confirm=down&HidNpadButton_A;
            if(touch) {
                int x=t.touches[0].x,y=t.touches[0].y;
                for(int i=0;i<2;++i)
                    if(x>=420 && x<860 && y>=overlay::rowY(i) && y<overlay::rowY(i)+70) {
                        choice=i;
                        confirm=true;
                    }
            }
            if(!confirm)continue;
            if(choice==0)return false;
            if(returnToLauncher())return true;
            failed=redraw=true;
            armed=false;
            choice=0;
        }
        return true;
    }
};
} // namespace housenx
