#include "app.hpp"

namespace hn {
void Job::run() {
    ok=false;
    if (single>=0) {
        task.index=single;
        ok=install(cfg,games[single],task,message);
    } else {
        ok=refresh(cfg,games,task,message);
        if (ok && cfg.automatic) {
            int installed=0;
            for (int i=0;i<int(games.size());++i) {
                if (!games[i].update()) continue;
                task.index=i;
                if (!install(cfg,games[i],task,message)) {ok=false;break;}
                installed++;
            }
            if (ok && installed) message=std::to_string(installed)+" game updates installed.";
        }
    }
    complete.store(true);
}
void App::load() {
    initPaths();
    cfg.load();
    if (!exists(home+"config.ini")) cfg.save();
    readLibrary(cfg,games);
    if (network && cfg.valid() && cfg.check) sync();
}
void App::reloadLocal() {
    string id=current()?current()->id:"";
    readLibrary(cfg,games);
    clearArt();
    index=0;
    for(int i=0;i<int(games.size());++i)if(games[i].id==id)index=i;
    focusLibrary=false;
    if(tab==Mapping)readProfiles();
    dirty=true;
}
void App::sync(int single) {
    if (mode==Busy) return;
    dirty=true;
    if (cfg.base.empty()) {
        mode=Browse;
        reloadLocal();
        status=games.empty()?"No games found in /switch/HouseNX/games/.":"Library reloaded.";
        return;
    }
    if(!cfg.valid()) {status="Invalid catalog address.";return;}
    if (!network) {
        reloadLocal();
        status="Network unavailable. Check Wi-Fi and restart.";
        return;
    }
    job.cfg=cfg;job.games=games;job.single=single;
    job.task.reset();job.complete=false;job.message.clear();
    if (!spawn(job)) {status="Cannot start the download task.";return;}
    mode=Busy;
    status.clear();
}
void App::poll() {
    if (mode!=Busy || !job.complete.load()) return;
    join();
    string before=current()?current()->id:"";
    games.swap(job.games);
    job.games.clear();
    index=0;
    for(int i=0;i<int(games.size());++i) if(games[i].id==before) index=i;
    if(!job.ok)reloadLocal();
    else if(job.single<0)clearArt();
    mode=Browse;
    online=job.ok;
    status=job.message;
    if (tab==Settings && job.ok) tab=Home;
    if (tab==Mapping)readProfiles();
    dirty=true;
}
void App::setTab(int t) {
    tab=Tab(t);
    if(tab==Mapping)readProfiles();
    focusLibrary=false;
    mode=Browse;setting=0;status.clear();dirty=true;
}
void App::action() {
    if (!current()) {sync();return;}
    auto &g=games[index];
    bool wasPresent=!g.installed.empty();
    g.inspect();
    GameAction selected=g.action(cfg,mode==Detail);
    mode=Browse;dirty=true;
    if(selected==GameAction::Removed || (wasPresent && g.installed.empty())) {
        // Never turn a Play press into an unexpected transfer if the SD changed.
        reloadLocal();
        status="Game removed.";
        return;
    }
    if(selected==GameAction::Conflict) {status="Conflicting NRO. Check the installation folder.";return;}
    if(selected==GameAction::Download || selected==GameAction::Update) {sync(index);return;}
    if (launch(g.path())) finished=true;
    else status="Cannot start game. Use Homebrew Menu with NRO loading.";
}
void App::edit() {
    if (setting==2) {sync();return;}
    Config next=cfg;
    if(setting==0)next.check=!next.check;
    if(setting==1)next.automatic=!next.automatic;
    if (!next.save()) {status="Cannot save config.ini. Check SD space and text.";return;}
    cfg=next;status="Settings saved.";
}
void App::press(Key k) {
    if(k==Idle) return;
    dirty=true;
    if (mode==Busy) {
        if(k==Back || k==Exit) job.task.cancel=true;
        return;
    }
    if(k==Exit) {finished=true;return;}
    status.clear();
    if(tab==Mapping && mode!=Browse) {mappingKey(k);return;}
    if(mode==Detail) {
        if (k==Back || k==Info) mode=Browse;
        else if(k==Select) action();
        return;
    }
    if (k==Configure) {
        if(cfg.base.empty())meter=!meter;
        else setTab(tab==Settings?Home:Settings);
        return;
    }
    if (k==Next || k==Prev) {setTab(tab==Settings?Home:(int(tab)+(k==Next?1:2))%3);return;}
    if (tab==Mapping) {mappingKey(k);return;}
    if (k==Refresh) {sync();return;}
    if (k==Back) {if (tab!=Home) setTab(Home);else finished=true;return;}
    int move=k==Left||k==Up?-1:k==Right||k==Down?1:0;
    if (tab==Settings) {
        if(k==Info) {meter=!meter;status=meter?"FPS meter enabled.":"FPS meter disabled.";}
        else if (k==Select) edit();
        else setting=std::clamp(setting+move,0,2);
    } else if (k==Select) {
        if (tab==Home && focusLibrary) setTab(Library);
        else action();
    } else if (k==Info && current() && !focusLibrary) mode=Detail;
    else if (move && current()) {
        if(tab==Home && (focusLibrary || (move==1 && index==int(games.size())-1))) {
            if (focusLibrary && move==1) index=0;
            focusLibrary=!focusLibrary;
        } else index=(index+int(games.size())+move)%int(games.size());
    }
}
void App::touch(int x,int y) {
    dirty=true;
    if (mode==Busy) {if (y>410 && y<500 && x>490 && x<790) press(Back);return;}
    if(tab==Mapping && (mode!=Browse || y>=96)) {mappingTouch(x,y);return;}
    if (mode==Detail) {
        if (y>=437 && y<522 && x>360 && x<720) press(Select);
        else if(y<155 || y>547 || x<320 || x>960 || (y<220 && x>868)) press(Back);
        return;
    }
    if (y<96) {
        if(x<375) setTab(Home);
        else if(x<510) setTab(Library);
        else if(x<636) setTab(Mapping);
        return;
    }
    if (y>=648) {
        if (x>1110) press(Back);
        else if(x>974) press(Select);
        else if (x>826) press(Info);
        else if(x>686) press(Refresh);
        return;
    }
    if(tab==Settings) {
        if(x>=438 && x<1217 && y>=155 && y<365 && (y-155)%70<60) {setting=(y-155)/70;press(Select);}
    } else if(!current()) press(Select);
    else if (tab==Library) {
        if (y>=167 && y<627) {
            int pos=listStart()+(y-167)/92;
            if (pos<int(games.size())) {
                index=pos;
                if (x>1010) action();else mode=Detail;
            }
        }
    } else if (y>=493 && y<=574) {
        if(x>53 && x<314) press(Select);
        else if(!focusLibrary && x>=314 && x<403) press(Info);
    } else if(y>=96 && y<231) {
        int n=std::min(10,int(games.size()));
        for(int i=0,pos=64;i<=n;++i) {
            int selected=focusLibrary?n:index-railStart();
            int side=selected==i?108:78;
            if(x>=pos-5 && x<pos+side+5 && y<=110+side+4) {
                if(i==n) setTab(Library);
                else {index=railStart()+i;focusLibrary=false;}
                return;
            }
            pos+=side+17;
        }
    }
}
}
