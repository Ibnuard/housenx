#include "app.hpp"
#include <ctime>
#include <cstdlib>
#ifdef __SWITCH__
#include <switch.h>
namespace hn {
static Thread thread;
static void worker(void *arg) {static_cast<Job*>(arg)->run();}
bool spawn(Job &job) {
    if(R_FAILED(threadCreate(&thread,worker,&job,nullptr,1024*1024,0x2c,-2)))return false;
    if(R_SUCCEEDED(threadStart(&thread)))return true;
    threadClose(&thread);return false;
}
void join() {threadWaitForExit(&thread);threadClose(&thread);}
bool launch(const string &path) {
    return envHasNextLoad() && R_SUCCEEDED(envSetNextLoad(path.c_str(),path.c_str()));
}
Key lookup(u64 buttons) {

    if(buttons&HidNpadButton_B)return Back;
    if(buttons&HidNpadButton_X)return Refresh;
    if(buttons&HidNpadButton_Y)return Info;
    if(buttons&HidNpadButton_A)return Select;
    if(buttons&HidNpadButton_L)return Prev;
    if(buttons&HidNpadButton_R)return Next;
    if(buttons&HidNpadButton_AnyLeft)return Left;
    if(buttons&HidNpadButton_AnyRight)return Right;
    if(buttons&HidNpadButton_AnyUp)return Up;
    if(buttons&HidNpadButton_AnyDown)return Down;
    return Idle;
}
}
int main() {
    using namespace hn;
    if(R_FAILED(romfsInit()))return 1;
    padConfigureInput(1,HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    hidInitializeTouchScreen();
    Framebuffer display{};
    if(R_FAILED(framebufferCreate(&display,nwindowGetDefault(),W,H,PIXEL_FORMAT_RGBA_8888,2)))return 1;
    if(R_FAILED(framebufferMakeLinear(&display)))return 1;
    App app;
    bool sockets=serverBase[0] && R_SUCCEEDED(socketInitializeDefault());
    app.network=sockets && netStart();
    app.load();
    // A or a touch selecting Back to Launcher may still be down on the first frame.
    bool touching=false,waitForConfirmRelease=true;
    uint64_t lastPaint=0,repeat=0,pulseEnd=0,measureStart=0,nextClock=0;
    unsigned presented=0;
    int rate=-1,interval=0;
    vector<uint32_t> screen(W*H),padded;
    uint32_t *previous=nullptr;

    while(!app.finished && appletMainLoop()) {
        app.poll();
        padUpdate(&pad);
        u64 down=padGetButtonsDown(&pad);
        constexpr u64 secret=HidNpadButton_Plus|HidNpadButton_Minus;
        uint64_t ms=armTicksToNs(armGetSystemTick())/1000000;
        Key key=((down&secret) && (padGetButtons(&pad)&secret)==secret)?Configure:lookup(down);
        Key held=lookup(padGetButtons(&pad));
        if (key!=Idle)repeat=ms+365;
        if (key==Idle && held>=Left && held<=Down && ms>=repeat) {key=held;repeat=ms+125;}
        HidTouchScreenState touch{};
        bool hit=hidGetTouchScreenStates(&touch,1) && touch.count;
        if(waitForConfirmRelease) {
            waitForConfirmRelease=hit || (padGetButtons(&pad)&HidNpadButton_A);
            if(key==Select)key=Idle;
            if(hit)touching=true;
        }
        if(hit&&!touching)app.touch(touch.touches[0].x,touch.touches[0].y);
        else app.press(key);
        if(app.tab!=Home || app.mode!=Browse) pulseEnd=0;
        else if((key>=Left && key<=Down) || key==Next || key==Prev || (hit&&!touching))
            pulseEnd=ms+200;
        touching=hit;
        if(ms>=nextClock) {
            time_t now=time(nullptr); char clock[12]{};
            if(auto t=localtime(&now))strftime(clock,sizeof(clock),"%H:%M",t);
            if (app.clockText!=clock) {app.clockText=clock;app.dirty=true;}
            nextClock=ms+1000;
        }
        bool repaint=app.dirty || (app.mode==Busy && ms-lastPaint>=100);
        if(repaint) {
            render(app,screen.data());
            app.dirty=false;
            lastPaint=ms;
        }
        // Keep the last submitted surface while idle. Only the small focus glow
        // and optional meter change at display cadence between UI events.
        if(repaint || pulseEnd || app.meter) {
            int glow=ms<pulseEnd?int((pulseEnd-ms)*12+199)/200:0;
            if(!glow)pulseEnd=0;
            u32 stride;
            auto dst=static_cast<uint8_t*>(framebufferBegin(&display,&stride));
            uint32_t *frame=reinterpret_cast<uint32_t*>(dst);
            if(stride!=W*4) {padded.resize(W*H);frame=padded.data();}
            composeFrame(app,frame,screen.data(),repaint || frame!=previous,glow,rate,interval);
            previous=frame;
            if(stride!=W*4)for(int y=0;y<H;++y)memcpy(dst+y*stride,frame+y*W,W*4);
            framebufferEnd(&display);
            if(app.meter) {
                uint64_t now=armTicksToNs(armGetSystemTick());
                if(!measureStart) measureStart=now;
                else ++presented;
                uint64_t elapsed=now-measureStart;
                if(elapsed>=1000000000ULL && presented) {
                    rate=int((presented*1000000000ULL+elapsed/2)/elapsed);
                    interval=int((elapsed+50000ULL*presented)/(100000ULL*presented));
                    presented=0;measureStart=now;
                }
            } else {measureStart=0;presented=0;rate=-1;}
        } else svcSleepThread(8000000);
    }
    if(app.mode==Busy) {app.job.task.cancel=true;join();}
    if(app.network)netStop();
    if(sockets)socketExit();
    framebufferClose(&display);romfsExit();
    return 0;
}
#else
#include <iostream>
#include <chrono>
namespace hn {
void preview(const string&,const App&);
bool spawn(Job &job){job.run();return true;}
void join(){}
bool launch(const string &p) {std::cout<<"LAUNCH "<<p<<"\n";return true;}
}
int main(int argc,char**argv) {
    using namespace hn;
    if(argc<2)return 1;
    string cmd=argv[1];
    if(cmd=="icon"){makeIcon();return 0;}
    if(!netStart())return 2;
    App app;app.clockText="18:42";
    initPaths();
    app.cfg.load();
    // Desktop-only commands exercise the download UI against a loopback fixture.
    if(cmd=="sync" || cmd=="install" || cmd=="download" || cmd=="download-detail") {
        if(const char *test=getenv("HN_TEST_BASE"))app.cfg.base=test;
    }
    readLibrary(app.cfg,app.games);
    int status=0;
    if(cmd=="endpoint") {
        std::cout<<app.cfg.base<<"/catalog.json"<<std::endl;
    } else if(cmd=="sync" || cmd=="install") {
        if(cmd=="install" && !app.current())return 3;
        app.sync(cmd=="install"?0:-1);
        app.poll();
        if(!app.job.ok)status=4;
    } else if(cmd=="download" || cmd=="download-detail") {
        if(!app.current() || app.current()->action(app.cfg)!=GameAction::Download)return 7;
        if(cmd=="download-detail")app.press(Info);
        app.press(Select);
        if(app.mode!=Busy || app.finished || app.job.single!=0)return 8;
        app.poll();
        if(!app.job.ok || !app.current() || app.current()->action(app.cfg)!=GameAction::Play)status=4;
    } else if(cmd=="preview") {
        if(argc<3)return 3;
        string dest=argv[2];
        preview(dest+"home.png",app);
        app.press(Info);preview(dest+"details.png",app);app.press(Back);
        app.setTab(Library);preview(dest+"library.png",app);
        app.setTab(Settings);preview(dest+"settings.png",app);
        app.setTab(Mapping);preview(dest+"mapping.png",app);
        app.press(Select);preview(dest+"mapping-inputs.png",app);
        app.press(Back);
        if(!app.available.empty()) {
            app.press(Refresh);preview(dest+"add-game.png",app);app.press(Back);
            // Preview an added profile in memory without changing any SD files.
            app.profiles.push_back(app.available[0]);
            app.available.erase(app.available.begin());
        }
        if(!app.profiles.empty())app.switchProfile(1);
        else app.press(Select);
        preview(dest+"game-profile.png",app);
        app.press(Back);preview(dest+"profile-back.png",app);app.press(Select);
        app.press(Select);preview(dest+"keys.png",app);
        app.press(Back);app.slot=controls::LS;app.press(Select);app.choice=3;
        preview(dest+"wasd.png",app);
    } else if(cmd=="play"){
        app.press(Select);
        if(!app.finished)status=5;
    } else if(cmd=="bench") {
        if(!app.current())return 6;
        using Clock=std::chrono::steady_clock;
        vector<uint32_t> frame(W*H),out(W*H);
        render(app,frame.data());
        app.meter=true;
        vector<uint32_t> reference(W*H);
        for(int i=12;i>=0;--i) {
            composeFrame(app,out.data(),frame.data(),i==12,i,60-i,166+i);
            composeFrame(app,reference.data(),frame.data(),true,i,60-i,166+i);
            if(reference!=out)return 15;
        }
        for(bool navigate:{false,true}) {
            vector<double> times;
            for(int i=0;i<240;++i) {
                auto begin=Clock::now();
                if(navigate) {app.press(Right);render(app,frame.data());}
                composeFrame(app,out.data(),frame.data(),navigate || i==0,12-i%12,60,167);
                times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-begin).count());
            }
            std::sort(times.begin(),times.end());
            std::cout<<"Host CPU "<<(navigate?"navigation":"focus")<<" median "<<times[120]
                     <<" ms, p95 "<<times[227]<<" ms (excludes Switch presentation)\n";
        }
    } else if(cmd=="bindings") {
        if(!app.current())return 20;
        app.touch(565,45);
        if(app.tab!=Mapping || app.sidebar!=0 || app.mapped(controls::A)!=controls::Click)return 21;
        app.press(Select);app.press(Down);app.press(Select);
        if(app.mode!=Pick || app.slot!=controls::B)return 57;
        app.press(Back);
        if(app.mode!=Browse || app.sidebar>=0 || app.slot!=controls::B)return 58;
        app.press(Back);
        if(app.tab!=Mapping || app.sidebar!=0)return 59;
        app.touch(123,681);
        if(app.tab!=Mapping || app.sidebar>=0 || app.slot!=controls::B)return 60;
        app.touch(1167,681);
        if(app.tab!=Mapping || app.sidebar!=0)return 61;
        app.touch(610,176);app.touch(520,197);
        if(app.mapped(controls::A)!=controls::RightClick)return 22;
        app.press(Up);app.press(Up);
        if(app.slot!=controls::LS)return 23;
        app.press(Select);for(int i=0;i<3;++i)app.press(Right);app.press(Select);
        app.press(Refresh);
        if(app.mode!=AddGame || app.profiles.size()!=0)return 33;
        app.press(Back);
        if(app.mode!=Browse || app.perGame())return 34;
        app.touch(201,260);
        if(app.mode!=AddGame)return 35;
        app.touch(525,app.pickerTop()+109);
        if(!app.perGame() || app.mapped(controls::LS)!=controls::WASD)return 24;
        app.press(Up);app.press(Up);
        app.press(Select);app.press(Right);app.press(Select);
        if(app.mapped(controls::LS)!=controls::Off)return 25;
        app.press(Info);app.press(Back);if(app.mapped(controls::LS)!=controls::Off)return 26;
        app.press(Info);app.press(Select);if(app.mapped(controls::LS)!=controls::WASD)return 27;
        app.press(Down);app.press(Down);app.press(Select);
        app.press(Up);app.press(Up);app.press(Up);app.press(Left);app.press(Left);app.press(Select);
        if(app.mapped(controls::A)!='W')return 28;
        app.touch(550,370);app.touch(705,196);
        if(app.mapped(controls::Y)!=controls::Keyboard)return 29;
        app.press(Back);
        if(app.tab!=Mapping || app.sidebar!=1 || app.activeProfile!=1)return 62;
        app.press(Right);
        if(app.sidebar>=0 || app.slot!=controls::Y)return 63;
        app.press(Back);app.press(Back);
        if(app.tab!=Home)return 64;
        app.setTab(Mapping);
        if(app.sidebar!=0 || app.mapped(controls::A)!=controls::RightClick)return 30;
        app.press(Down);app.press(Select);
        if(app.mapped(controls::A)!='W' || app.mapped(controls::Y)!=controls::Keyboard)return 31;
        app.press(Select);app.press(Back);if(app.mapped(controls::A)!='W')return 32;
        app.press(Back);
    } else if(cmd=="profile-flow") {
        // Run only in a disposable SD fixture supplied by tools/test.py.
        if(!app.games.empty())return 41;
        app.setTab(Mapping);
        app.press(Refresh);
        if(app.mode!=Browse || app.perGame() || !app.available.empty())return 42;
        for(int n=0;n<12;++n) {
            Game g;g.id="test"+std::to_string(n);g.title=g.id;app.games.push_back(g);
        }
        app.index=2;
        app.setTab(Mapping);
        if(!app.profiles.empty() || app.available.size()!=12)return 43;
        app.press(Refresh);
        app.press(Right);app.press(Down);
        if(app.mode!=AddGame || app.libraryRow!=6)return 44;
        app.press(Select);
        if(app.index!=2 || !app.perGame() || app.profileGame(app.activeProfile).id!="test6")return 45;
        app.press(Select);app.press(Right);app.press(Select);
        if(app.mapped(controls::A)!=controls::Off)return 46;
        app.setTab(Home);app.setTab(Mapping);
        if(app.perGame() || app.profiles.size()!=1 || app.available.size()!=11)return 47;
        app.press(Refresh);
        if(app.available[6]!=7)return 48;
        app.press(Back);
        app.touch(150,260);
        if(!app.perGame() || app.mapped(controls::A)!=controls::Off)return 49;
        for(int i=0;i<11;++i) {app.press(Refresh);app.press(Select);}
        app.press(Refresh);
        if(app.mode!=Browse || app.profiles.size()!=12 || app.index!=2 || !app.available.empty())return 50;
        app.press(Left);app.press(Info);app.press(Back);
        if(app.profiles.size()!=12)return 51;
        app.press(Info);app.press(Select);
        if(app.profiles.size()!=11 || app.available.size()!=1 || app.available.front()!=11)return 52;
        app.setTab(Mapping);
        if(app.profiles.size()!=11 || app.perGame())return 53;
        app.press(Left);app.press(Up);app.press(Select);
        if(app.mode!=AddGame)return 54;
        app.press(Select);
        if(!app.perGame() || app.firstProfile()!=7 || app.profileGame(app.activeProfile).id!="test11")return 55;
        app.press(Back);
        if(app.tab!=Mapping || app.sidebar!=app.activeProfile || app.sidebar!=12)return 65;
        app.press(Back);
        if(app.tab!=Home || app.index!=2)return 56;
    } else if(cmd=="controls") {
        if (!app.current())return 6;
        app.press(Next);if(app.tab!=Library)return 7;
        app.press(Info);if(app.mode!=Detail)return 7;
        app.press(Back);app.press(Next);if(app.tab!=Mapping)return 8;
        app.press(Next);if(app.tab!=Home)return 8;
        if(app.cfg.base.empty()) {
            app.press(Configure);if(!app.meter || app.tab!=Home)return 70;
            app.press(Configure);if(app.meter)return 71;
            app.cfg.base="https://127.0.0.1";
        }
        app.press(Configure);if(app.tab!=Settings)return 8;
        bool check=app.cfg.check,automatic=app.cfg.automatic;
        app.press(Select);
        if(app.cfg.check==check || app.cfg.automatic!=automatic)return 66;
        app.touch(710,175);app.touch(710,255);
        if(app.cfg.check!=check || app.cfg.automatic==automatic)return 67;
        app.press(Select);app.press(Down);app.press(Down);
        if(app.setting!=2 || app.cfg.automatic!=automatic)return 68;
        app.network=false;app.press(Select);
        if(app.status.find("Network unavailable")==string::npos)return 69;
        app.press(Info);if(!app.meter)return 13;
        app.press(Info);if(app.meter)return 14;
        app.press(Back);app.touch(352,535);if(app.mode!=Detail)return 9;
        app.press(Back);app.touch(435,45);if(app.tab!=Library)return 10;
        app.touch(780,45);if(app.tab==Settings)return 11;
    } else return 12;
    std::cout<<app.status<<"\n";
    for(auto &g:app.games) std::cout<<g.id<<" installed="<<g.installed<<" update="<<g.update()<<" shown="<<g.displayVersion()<<"\n";
    netStop();
    return status;
}
#endif
