#include "app.hpp"
#include <dirent.h>
#include <set>

namespace hn {
namespace {
const char *profileHeader="# HouseNX controls v1\n";
string fileFor(const Game &g) {return home+"controls/"+g.id+".ini";}
}
int App::firstProfile() const {
    int row=sidebar<0?activeProfile:sidebar;
    return std::clamp(row-3,0,std::max(0,int(profiles.size())-5));
}
void App::readProfiles() {
    recover(home+"controls.ini");
    global.load((home+"controls.ini").c_str());
    profiles.clear();
    available.clear();
    // List the SD folder once. Do not stat every catalog entry as the user scrolls.
    std::set<string> names;
    DIR *dir=opendir((home+"controls").c_str());
    bool scanned=dir!=nullptr;
    if(dir) {
        while(auto *entry=readdir(dir))names.insert(entry->d_name);
        closedir(dir);
    }
    for(int i=0;i<int(games.size());++i) {
        auto filename=games[i].id+".ini";
        bool saved=names.count(filename)!=0;
        if(!scanned || (!saved && names.count(filename+".bak"))) {
            string path=fileFor(games[i]);
            recover(path);
            saved=exists(path);
        }
        (saved?profiles:available).push_back(i);
    }
    switchProfile(0);
    sidebar=0;
}
void App::switchProfile(int row) {
    activeProfile=row;
    sidebar=-1;
    slot=0;
    mode=Browse;
    status.clear();
    overrides=controls::Profile{};
    if(perGame())overrides.load(fileFor(profileGame(row)).c_str());
}
void App::openLibrary() {
    if(available.empty()) {
        status=games.empty()?"Library is empty.":"All games added.";
        return;
    }
    libraryRow=0;
    mode=AddGame;
}
void App::addProfile() {
    if(available.empty())return;
    int game=available[libraryRow];
    auto dest=fileFor(games[game]);
    recover(dest);
    // A header-only file is an explicit profile inheriting all global bindings.
    if(!exists(dest) && !replaceText(dest,profileHeader)) {
        mode=Browse;
        status="Could not add profile. Check SD space.";
        return;
    }
    auto it=profiles.insert(std::lower_bound(profiles.begin(),profiles.end(),game),game);
    available.erase(available.begin()+libraryRow);
    switchProfile(int(it-profiles.begin())+1);
}
void App::removeProfile() {
    int game=profiles[sidebar-1];
    auto path=fileFor(games[game]);
    mode=Browse;
    if((exists(path+".bak") && std::remove((path+".bak").c_str())) ||
       (exists(path) && std::remove(path.c_str()))) {
        status="Could not remove profile.";
        return;
    }
    profiles.erase(profiles.begin()+sidebar-1);
    available.insert(std::lower_bound(available.begin(),available.end(),game),game);
    switchProfile(0);
    sidebar=0;
}
void App::writeProfile(bool reset) {
    auto &active=perGame()?overrides:global;
    auto next=active;
    if(reset)next=controls::Profile{};
    else next.values[slot]=controls::option(slot,choice).value;
    string content=profileHeader;
    for(int i=0;i<controls::Count;++i)if(next.values[i]!=controls::Inherit) {
        content+=controls::buttons[i];
        content+="=";
        content+=controls::label(next.values[i]);
        content+="\n";
    }
    mode=Browse;
    auto path=perGame()?fileFor(profileGame(activeProfile)):home+"controls.ini";
    if(!replaceText(path,content)) {
        status="Could not save. Check SD space.";
        return;
    }
    active=next;
    status=reset?"Profile reset":"Saved";
}
void App::mappingKey(Key k) {
    if(mode==ConfirmReset || mode==ConfirmRemove) {
        if(k==Back)mode=Browse;
        if(k==Select) {
            if(mode==ConfirmRemove)removeProfile();
            else writeProfile(true);
        }
        return;
    }
    if(mode==AddGame) {
        int count=int(available.size());
        if(k==Back)mode=Browse;
        else if(k==Select)addProfile();
        else if(k==Up || k==Down)libraryRow=(libraryRow+count+(k==Up?-1:1))%count;
        else if(k==Left || k==Right)libraryRow=std::clamp(libraryRow+(k==Left?-5:5),0,count-1);
        return;
    }
    if(mode==Pick) {
        if(k==Back) {mode=Browse;return;}
        if(k==Select) {writeProfile(false);return;}
        int count=controls::size(slot),cols=columns();
        if(k==Left || k==Right)choice=(choice+count+(k==Left?-1:1))%count;
        if(k==Up || k==Down)choice=(choice+count+(k==Up?-cols:cols))%count;
        return;
    }
    if(k==Refresh) {openLibrary();return;}
    if(sidebar>=0) {
        if(k==Back)setTab(Home);
        else if(k==Up || k==Down) {
            int count=addRow()+int(!available.empty());
            sidebar=(sidebar+count+(k==Up?-1:1))%count;
        } else if(k==Right || k==Select) {
            if(sidebar==addRow())openLibrary();
            else if(sidebar==activeProfile)sidebar=-1;
            else switchProfile(sidebar);
        } else if(k==Info && sidebar>0 && sidebar<addRow())mode=ConfirmRemove;
        return;
    }
    if(k==Back || k==Left)sidebar=activeProfile;
    else if(k==Info)mode=ConfirmReset;
    else if(k==Select) {
        int val=(perGame()?overrides:global).values[slot];
        choice=0;
        for(int j=0;j<controls::size(slot);++j)if(controls::option(slot,j).value==val)choice=j;
        mode=Pick;
    } else if(k==Up || k==Down) {
        slot=(slot+controls::Count+(k==Up?-1:1))%controls::Count;
    }
}
void App::mappingTouch(int x,int y) {
    status.clear();
    if(mode==AddGame) {
        int top=pickerTop(),bottom=top+152+pickerRows()*74;
        if(y<top || y>=bottom || x<308 || x>=972)press(Back);
        else if(y>=top+80 && y<bottom-72) {
            libraryRow=pickerStart()+(y-top-80)/74;
            press(Select);
        } else if(y<top+80 && x>849 && available.size()>5)press(x<900?Up:Down);
        else if(y>=bottom-72 && x>=801)press(Back);
        else if(y>=bottom-72 && x>=674)press(Select);
        return;
    }
    if(mode==ConfirmReset || mode==ConfirmRemove) {
        if(y>=375 && y<435 && x>=397 && x<619)press(Select);
        else press(Back);
        return;
    }
    if(y>=648) {
        if(x>1110)press(Back);
        else if(x>974)press(Select);
        else if(mode==Browse && x>826)press(Info);
        else if(mode==Browse && x>686)press(Refresh);
        else if(mode==Browse && x<260)press(sidebar>=0?Right:Left);
        return;
    }
    if(mode==Pick) {
        if(x>=64 && x<1216 && y>=179 && y<629) {
            int col=(x-64)/(1152/columns());
            int i=col+columns()*((y-179)/50);
            if(col<columns() && i<controls::size(slot)) {choice=i;press(Select);}
        }
        return;
    }
    if(y>=101 && y<163) {
        if(x>=1140 && x<=1222) {sidebar=-1;press(x<1182?Up:Down);}
        else if(profiles.size()>5 && x>=326 && x<410) {
            if(sidebar<0)sidebar=activeProfile;
            press(x<368?Up:Down);
        }
        return;
    }
    if(y<168 || y>=630)return;
    int row=(y-168)/66;
    if(x>=437 && x<1217) {
        sidebar=-1;
        slot=firstSlot()+row;
        press(Select);
    } else if(x>=63 && x<403) {
        int shown=std::min(5,int(profiles.size()));
        if(row<=shown) {
            int target=row==0?0:firstProfile()+row;
            if(sidebar<0 && target==activeProfile)press(Back);
            else {sidebar=target;press(Select);}
        }
        else if(row==shown+1)openLibrary();
    }
}
}
