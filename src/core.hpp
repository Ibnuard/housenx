#pragma once
#include "hn_server.hpp"
#include <stdint.h>
#include <cstdio>
#include <string>
#include <vector>
#include <array>
#include <algorithm>
#include <atomic>
#include <utility>
#include <cstring>

namespace hn {
using std::string;
using std::vector;
using Bytes=vector<unsigned char>;
#ifdef __SWITCH__
const string root="sdmc:/switch/";
const string assets="romfs:/";
#else
const string root="switch/";
const string assets="assets/";
#endif
const string home=root+"HouseNX/";
const string gamesDir=home+"games/";
struct Config {
    string base=serverBase;
    bool check=true, automatic=false;
    bool valid() const;
    bool save() const;
    void load();
};
enum class GameAction { Play, Download, Update, Conflict, Removed };
struct Game {
    string id,title,genre,description,year,version,digest,art,installed;
    size_t bytes=0,installedBytes=0;
    bool flat=false;
    string directory() const {return flat?gamesDir:gamesDir+id+"/";}
    string path() const {return directory()+id+".nro";}
    string cover() const {return home+"art/"+art+".png";}
    string remote() const {return "games/"+id+"/"+version+".nro";}
    bool update() const;
    GameAction action(const Config &cfg,bool detail=false) const;
    bool conflict() const {return installed=="?";}
    const string &displayVersion() const {return installedBytes?installed:version;}
    size_t displayBytes() const {return installedBytes?installedBytes:bytes;}
    void inspect();
};
struct Transfer {
    std::atomic<bool> cancel{false};
    std::atomic<uint64_t> done{0},total{0};
    std::atomic<int> index{-1};
    std::atomic<int> stage{0}; // 1 catalog, 2 art, 3 package, 4 verification
    void reset() {cancel=false;done=0;total=0;index=-1;stage=0;}
};
void initPaths();
bool exists(const string &path);
void recover(const string &path);
bool replaceText(const string &dest,const string &content);
Bytes readAll(const string &path,size_t limit);
string readText(const string &path);
string formatBytes(uint64_t n);
bool parseCatalog(const string &s,vector<Game> &out);
void readLibrary(const Config &cfg,vector<Game> &games);
bool refresh(const Config &cfg,vector<Game> &games,Transfer &task,string &message);
bool install(const Config &cfg,Game &g,Transfer &task,string &message);
bool netStart();
void netStop();
}
