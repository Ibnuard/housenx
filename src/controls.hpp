#pragma once
// Shared by HouseNX and compatible Switch game runtimes. INI values are names,
// never array positions. Absent entries inherit from the preceding layer.
#include <cstdio>
#include <cstring>
namespace controls {
enum Slot {A,B,X,Y,ZL,ZR,L,R,L3,R3,Minus,Up,Left,Down,Right,LS,RS,Count};
enum Action {Inherit=-1,Off=0,Click=256,RightClick,Keyboard,Fps,Cursor,WASD,Arrows};
constexpr const char *buttons[]={"A","B","X","Y","ZL","ZR","L","R","L3","R3","Minus",
    "D-pad up","D-pad left","D-pad down","D-pad right","Left stick","Right stick"};
constexpr int defaults[]={Click,8,Keyboard,Off,RightClick,Click,Off,Off,Off,Fps,Off,
    Cursor,Cursor,Cursor,Cursor,Cursor,Off};
struct Option { int value; const char *label; };
// Codes 1..255 are Windows virtual keys.
constexpr Option options[]={
    {Inherit,"Default"},{Off,"Unbound"},{Click,"Left click"},{RightClick,"Right click"},
    {Keyboard,"Keyboard"},{Fps,"Show FPS"},{8,"Backspace"},{13,"Enter"},
    {32,"Space"},{27,"Escape"},{9,"Tab"},{16,"Shift"},{17,"Ctrl"},{18,"Alt"},{46,"Delete"},{45,"Insert"},
    {38,"Up"},{37,"Left"},{40,"Down"},{39,"Right"},{36,"Home"},{35,"End"},{33,"Page up"},{34,"Page down"},
    {65,"A"},{66,"B"},{67,"C"},{68,"D"},{69,"E"},{70,"F"},{71,"G"},{72,"H"},
    {73,"I"},{74,"J"},{75,"K"},{76,"L"},{77,"M"},{78,"N"},{79,"O"},{80,"P"},
    {81,"Q"},{82,"R"},{83,"S"},{84,"T"},{85,"U"},{86,"V"},{87,"W"},{88,"X"},
    {89,"Y"},{90,"Z"},{48,"0"},{49,"1"},{50,"2"},{51,"3"},{52,"4"},{53,"5"},
    {54,"6"},{55,"7"},{56,"8"},{57,"9"},{112,"F1"},{113,"F2"},{114,"F3"},{115,"F4"},
    {116,"F5"},{117,"F6"},{118,"F7"},{119,"F8"},{120,"F9"},{121,"F10"},{122,"F11"},{123,"F12"}
};
constexpr Option sticks[]={{Inherit,"Default"},{Off,"Unbound"},{Cursor,"Cursor"},{WASD,"WASD"},{Arrows,"Arrow keys"}};
constexpr int size(int slot) {return slot>=LS?int(sizeof(sticks)/sizeof(*sticks)):int(sizeof(options)/sizeof(*options));}
constexpr Option option(int slot,int index) {return slot>=LS?sticks[index]:options[index];}
inline const char *label(int value) {
    if(value==Cursor)return "Cursor";
    for(auto e:options)if(e.value==value)return e.label;
    for(auto e:sticks)if(e.value==value)return e.label;
    return "Unbound";
}
struct Profile {
    int values[Count];
    constexpr Profile():values{} {for(auto &v:values)v=Inherit;}
    int resolve(int slot,int fallback) const {return values[slot]==Inherit?fallback:values[slot];}
    void parse(char *line) {
        line[std::strcspn(line,"\r\n")]=0;
        char *value=std::strchr(line,'=');
        if(!value)return;
        *value++=0;
        for(int slot=0;slot<Count;++slot)if(!std::strcmp(line,buttons[slot])) {
            for(int i=0;i<size(slot);++i) {
                auto o=option(slot,i);
                if(!std::strcmp(value,o.label)){values[slot]=o.value;return;}
            }
            return;
        }
    }
    void load(const char *path) {
        *this=Profile{};
        auto f=std::fopen(path,"r");
        if(!f)return;
        char line[96];
        while(std::fgets(line,sizeof(line),f))parse(line);
        std::fclose(f);
    }
};
inline int resolve(const Profile &global,const Profile &game,int slot) {
    return game.resolve(slot,global.resolve(slot,defaults[slot]));
}
}
