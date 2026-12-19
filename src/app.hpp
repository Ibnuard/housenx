#pragma once
#include "core.hpp"
#include "controls.hpp"
namespace hn {
constexpr int W=1280,H=720;
enum Tab {Home,Library,Mapping,Settings};
enum Mode {Browse,Detail,Busy,Pick,AddGame,ConfirmReset,ConfirmRemove};
enum Key {Idle,Left,Right,Up,Down,Prev,Next,Select,Back,Refresh,Info,Configure,Exit};
struct Job {
    Config cfg;
    vector<Game> games;
    Transfer task;
    int single=-1;
    bool ok=false;
    string message;
    std::atomic<bool> complete{false};
    void run();
};
struct App {
    Config cfg;
    vector<Game> games;
    int index=0,setting=0,slot=0,choice=0;
    controls::Profile global,overrides;
    // Profile indices are independent of the game highlighted in Games or Library.
    vector<int> profiles,available;
    int activeProfile=0,sidebar=-1,libraryRow=0;
    bool perGame() const {return activeProfile>0;}
    int addRow() const {return int(profiles.size())+1;}
    int firstProfile() const;
    int pickerRows() const {return std::min(5,int(available.size()));}
    int pickerStart() const {return std::clamp(libraryRow-2,0,int(available.size())-pickerRows());}
    int pickerTop() const {return (H-152-74*pickerRows())/2;}
    const Game &profileGame(int row) const {return games[profiles[row-1]];}
    void readProfiles();
    void switchProfile(int row);
    void openLibrary();
    void addProfile();
    void removeProfile();
    void mappingTouch(int x,int y);
    void writeProfile(bool reset);
    void mappingKey(Key k);
    int firstSlot() const {return std::clamp(slot-3,0,int(controls::Count)-7);}
    int inherited(int i) const {return global.resolve(i,controls::defaults[i]);}
    int mapped(int i) const {return perGame()?overrides.resolve(i,inherited(i)):inherited(i);}
    int columns() const {return slot>=controls::LS?5:8;}
    Tab tab=Home;
    Mode mode=Browse;
    bool focusLibrary=false, meter=false;
    bool online=false,dirty=true,finished=false,network=true;
    string status,clockText;
    Job job;
    const Game *current() const {return games.empty()?nullptr:&games[index];}
    int listStart() const {return std::max(0,std::min(index-2,int(games.size())-5));}
    int railStart() const {return std::max(0,std::min(index-2,int(games.size())-10));}
    void load();
    void reloadLocal();
    void sync(int single=-1);
    void poll();
    void action();
    void press(Key key);
    void touch(int x,int y);
    void setTab(int t);
    void edit();
};
bool spawn(Job &job);
void join();
bool launch(const string &path);
void render(const App &app,uint32_t *pixels);
void composeFrame(const App &app,uint32_t *pixels,const uint32_t *base,bool repaint,int focus,int fps,int cost);
void makeIcon();
void clearArt();
}
