#include "core.hpp"
#include <sys/stat.h>
#include <dirent.h>
#include <cerrno>
#include <cstdlib>
#include <sstream>
#include <curl/curl.h>
#include "picojson.h"
#ifdef __SWITCH__
#include <switch.h>
#else
extern "C" unsigned char *SHA256(const unsigned char*,size_t,unsigned char*);
#endif

namespace hn {
bool exists(const string &p) {
    struct stat st{};
    return stat(p.c_str(),&st)==0;
}
void recover(const string &p) {
    if (!exists(p) && exists(p+".bak")) std::rename((p+".bak").c_str(),p.c_str());
}
void initPaths() {
    mkdir(root.c_str(),0777);
    mkdir(home.c_str(),0777);
    mkdir(gamesDir.c_str(),0777);
    mkdir((home+"art").c_str(),0777);
    mkdir((home+"controls").c_str(),0777);
    recover(home+"config.ini");
    recover(home+"catalog.json");
}
Bytes readAll(const string &p,size_t limit) {
    FILE *f=fopen(p.c_str(),"rb");
    if (!f) return {};
    long n=fseek(f,0,SEEK_END)==0?ftell(f):-1;
    Bytes b;
    if (n>0 && size_t(n)<=limit && !fseek(f,0,SEEK_SET)) {
        b.resize(n);
        if (fread(b.data(),1,n,f)!=size_t(n)) b.clear();
    }
    fclose(f);
    return b;
}
string readText(const string &p) {
    auto b=readAll(p,256*1024);
    return string(b.begin(),b.end());
}
static bool commit(const string &temp,const string &dest) {
    string bak=dest+".bak";
    if (exists(bak) && std::remove(bak.c_str())) return false;
    bool old=exists(dest);
    if (old && std::rename(dest.c_str(),bak.c_str())) return false;
    if (std::rename(temp.c_str(),dest.c_str())) {
        if (old) std::rename(bak.c_str(),dest.c_str());
        return false;
    }
    if (old) std::remove(bak.c_str());
    return true;
}
bool replaceText(const string &dest,const string &content) {
    string tmp=dest+".tmp";
    FILE *f=fopen(tmp.c_str(),"wb");
    if (!f) return false;
    bool ok=fwrite(content.data(),1,content.size(),f)==content.size();
    return !fclose(f) && ok && commit(tmp,dest);
}
static bool clean(const string &s,size_t cap) {
    return s.size()<=cap && std::all_of(s.begin(),s.end(),[](unsigned char ch){return ch>=32 && ch<127;});
}
bool Config::valid() const {
    return base.size()>8 && base.compare(0,8,"https://")==0 && base[8]!='/' &&
           clean(base,220) && base.find_first_of(" @?#\\")==string::npos;
}
void Config::load() {
    *this=Config{};
    bool legacy=false;
    std::istringstream lines(readText(home+"config.ini"));
    string s;
    while (std::getline(lines,s)) {
        if (!s.empty() && s.back()=='\r') s.pop_back();
        if (s.compare(0,3,"\xef\xbb\xbf")==0)s.erase(0,3);
        auto pos=s.find('=');
        if (pos==string::npos)continue;
        auto k=s.substr(0,pos),v=s.substr(pos+1);
        if(k=="check_on_start")check=v=="1";
        if(k=="auto_update")automatic=v=="1";
        if(k=="server" || k=="user" || k=="password")legacy=true;
    }
    if(legacy)save();
}
bool Config::save() const {
    return replaceText(home+"config.ini",string("check_on_start=")+(check?"1":"0")+
        "\nauto_update="+(automatic?"1":"0")+"\n");
}
string formatBytes(uint64_t n) {
    char b[40];
    if (n<1024*1024) snprintf(b,sizeof(b),"%llu KB",(unsigned long long)((n+1023)/1024));
    else snprintf(b,sizeof(b),"%.1f MB",double(n)/1048576);
    return b;
}
static std::array<int,3> semver(const string &s) {
    std::array<int,3> parts{};
    size_t start=0;
    for(int i=0;i<3;++i) {
        size_t end=s.find('.',start);
        if ((i==2)!=(end==string::npos)) return {-1,0,0};
        string n=s.substr(start,end-start);
        if (n.empty() || n.size()>5 || n.find_first_not_of("0123456789")!=string::npos)
            return {-1,0,0};
        parts[i]=atoi(n.c_str());
        start=end+1;
    }
    return parts;
}
bool Game::update() const {
    return !installed.empty() && !conflict() && semver(installed)<semver(version);
}
GameAction Game::action(const Config &cfg,bool detail) const {
    if(conflict())return GameAction::Conflict;
    // Metadata can outlive a deleted NRO. Only a catalog with a download
    // source can offer an uninstalled game again.
    bool downloadable=!digest.empty() && cfg.valid();
    if(installed.empty())return downloadable?GameAction::Download:GameAction::Removed;
    if(detail && downloadable && update())return GameAction::Update;
    return GameAction::Play;
}
static bool validId(const string &id) {
    return !id.empty() && id!="housenx" && id.size()<=40 &&
           id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_")==string::npos;
}
// Only inspect the NRO asset header and NACP, never load a game into RAM to list it.
static string versionOf(const string &p,const string &title,Game *local=nullptr) {
    FILE *f=fopen(p.c_str(),"rb");
    if (!f) return {};
    auto get=[&](long offset,void *dst,size_t n) {
        return !fseek(f,offset,SEEK_SET) && fread(dst,1,n,f)==n;
    };
    char tag[4],name[513]{},version[17]{};
    uint32_t size=0;
    uint64_t off=0,len=0;
    long bytes=!fseek(f,0,SEEK_END)?ftell(f):-1;
    bool ok=bytes>=128 && bytes<=512*1024*1024 && get(16,tag,4) && !memcmp(tag,"NRO0",4) && get(24,&size,4) &&
        size>=128 && size<512*1024*1024 && get(size,tag,4) && !memcmp(tag,"ASET",4) &&
        get(size+24,&off,8) && off>=56 && off<16*1024*1024 && get(size+32,&len,8) &&
        len>=0x3070 && size+off<=uint64_t(bytes) && len<=uint64_t(bytes)-size-off &&
        get(size+off,name,512) && get(size+off+0x3060,version,16);
    fclose(f);
    if (!ok || !*name || !clean(name,60) || !strcmp(name,"HouseNX") ||
        (!title.empty() && title!=name) || strlen(version)>15 || semver(version)[0]<0) return "?";
    if(local) {
        local->installedBytes=size_t(bytes);
        if(title.empty()) {local->title=name;local->bytes=size_t(bytes);}
    }
    return version;
}
void Game::inspect() {
    recover(path());
    installedBytes=0;
    installed=versionOf(path(),title,this);
    if (installed.empty() && exists(path())) installed="?";
}
static bool isHash(const string &h) {
    return h.size()==64 && h.find_first_not_of("0123456789abcdef")==string::npos;
}
bool parseCatalog(const string &s,vector<Game> &out) {
    if (s.empty() || s.size()>256*1024) return false;
    // Bound JSON nesting on the Switch worker's fixed-size stack.
    int depth=0;
    bool quoted=false;
    for (size_t i=0;i<s.size();++i) {
        char ch=s[i];
        if (quoted && ch=='\\') {++i;continue;}
        if (ch=='"') quoted=!quoted;
        if (quoted) continue;
        if ((ch=='['||ch=='{') && ++depth>8) return false;
        if ((ch==']'||ch=='}') && --depth<0) return false;
    }
    picojson::value doc;
    try {if (!picojson::parse(doc,s).empty()) return false;} catch (...) {return false;}
    if (!doc.is<picojson::object>() ||
        !doc.get("schema").is<double>() || doc.get("schema").get<double>()!=1 ||
        !doc.get("games").is<picojson::array>()) return false;
    vector<Game> next;
    for (const auto &v:doc.get("games").get<picojson::array>()) {
        if (!v.is<picojson::object>() || next.size()>=100) return false;
        auto field=[&](const char *key){return v.get(key).is<string>()?v.get(key).get<string>():string();};
        Game g;
        g.id=field("id");g.title=field("title");g.year=field("year");
        g.genre=field("genre");g.description=field("description");g.version=field("version");
        g.digest=field("sha256");g.art=field("art");
        if (!v.get("bytes").is<double>()) return false;
        double n=v.get("bytes").get<double>();
        if (!(n>=128 && n<=512*1024*1024) || size_t(n)!=n) return false;
        g.bytes=size_t(n);
        if (!validId(g.id) ||
            g.title.empty() || !clean(g.title,60) || !clean(g.genre,28) || !clean(g.year,4) ||
            !clean(g.description,240) || semver(g.version)[0]<0 || !isHash(g.digest) ||
            (!g.art.empty() && !isHash(g.art))) return false;
        for(auto &entry:next) if(entry.id==g.id) return false;
        next.push_back(g);
    }
    if (next.empty()) return false;
    out.swap(next);
    return true;
}
static void scanGames(const Config &cfg,vector<Game> &games) {
    // Keep catalog order. Nested installs win over standalone files of the same ID.
    for(auto &g:games) {
        g.inspect();
        if(g.installed.empty() && exists(gamesDir+g.id+".nro")) {
            g.flat=true;
            g.inspect();
        }
    }
    games.erase(std::remove_if(games.begin(),games.end(),[&](const Game &g) {
        return g.action(cfg)==GameAction::Removed;
    }),games.end());
    auto dir=opendir(gamesDir.c_str());
    if(!dir)return;
    const size_t catalogCount=games.size();
    while(auto entry=readdir(dir)) {
        string name=entry->d_name;
        Game g;
        g.flat=name.size()>4 && name.compare(name.size()-4,4,".nro")==0;
        g.id=g.flat?name.substr(0,name.size()-4):name;
        if(!validId(g.id))continue;
        if(std::any_of(games.begin(),games.end(),[&](const Game &item){return item.id==g.id;}))continue;
        if(g.flat && exists(gamesDir+g.id+"/"+name))continue;
        if(!g.flat)recover(g.path());
        g.version=versionOf(g.path(),"",&g);
        if(g.version.empty() || g.version=="?")continue;
        g.installed=g.version;
        games.push_back(std::move(g));
        if(games.size()>=catalogCount+100)break;
    }
    closedir(dir);
    std::sort(games.begin()+catalogCount,games.end(),[](const Game &a,const Game &b){
        return a.title==b.title?a.id<b.id:a.title<b.title;
    });
}
void readLibrary(const Config &cfg,vector<Game> &games) {
    vector<Game> next;
    parseCatalog(readText(home+"catalog.json"),next);
    // Move only a recognized legacy NRO. Older builds still read their old saves.
    // Updated game runtimes import their own data, preserving the originals.
    for(const auto &g:next) {
        if(exists(g.directory()) || exists(gamesDir+g.id+".nro"))continue;
        string old=root+g.id+"/"+g.id+".nro";
        string ver=versionOf(old,g.title);
        if(ver.empty() || ver=="?")continue;
        string dest=gamesDir+g.id;
        if(mkdir(dest.c_str(),0777)==0 && std::rename(old.c_str(),g.path().c_str()))
            std::remove(dest.c_str());  // Only the empty directory we just created.
    }
    scanGames(cfg,next);
    games.swap(next);
}

static string hashFile(const string &p) {
    unsigned char hash[32]{};
#ifdef __SWITCH__
    FILE *f=fopen(p.c_str(),"rb");
    if (!f) return {};
    Sha256Context ctx;
    sha256ContextCreate(&ctx);
    Bytes buf(64*1024);
    size_t n;
    while ((n=fread(buf.data(),1,buf.size(),f))) sha256ContextUpdate(&ctx,buf.data(),n);
    bool ok=!ferror(f);
    fclose(f);
    if (!ok) return {};
    sha256ContextGetHash(&ctx,hash);
#else
    auto buf=readAll(p,512*1024*1024);
    if (buf.empty()) return {};
    SHA256(buf.data(),buf.size(),hash);
#endif
    string result;
    for (auto b:hash) {
        result+="0123456789abcdef"[b>>4];
        result+="0123456789abcdef"[b&15];
    }
    return result;
}
bool netStart() {return curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK;}
void netStop() {curl_global_cleanup();}
struct Sink {
    FILE *f;
    size_t offset,limit;
    Transfer &task;
};
static size_t receive(char *ptr,size_t unit,size_t count,void *opaque) {
    auto &s=*static_cast<Sink*>(opaque);
    size_t n=unit*count;
    if (s.task.cancel || n>s.limit-s.offset) return 0;
    auto wrote=fwrite(ptr,1,n,s.f);
    s.offset+=wrote;
    s.task.done=s.offset;
    return wrote;
}
static int progress(void *opaque,curl_off_t,curl_off_t,curl_off_t,curl_off_t) {
    return static_cast<Transfer*>(opaque)->cancel?1:0;
}
static bool fetch(const Config &cfg,const string &relative,const string &p,size_t cap,
                  bool resume,Transfer &task,string &err) {
    if (!cfg.valid()) {err="Invalid catalog address.";return false;}
    struct stat st{};
    size_t offset=resume && !stat(p.c_str(),&st) && st.st_size>0 && uint64_t(st.st_size)<cap?size_t(st.st_size):0;
    for (int attempt=0;attempt<2;++attempt) {
        if (task.cancel) {err="Download cancelled.";return false;}
        CURL *curl=curl_easy_init();
        if (!curl) {err="Network initialization failed.";return false;}
        FILE *f=fopen(p.c_str(),offset?"ab":"wb");
        if (!f) {curl_easy_cleanup(curl);err="Cannot write to the SD card.";return false;}
        Sink sink{f,offset,cap,task};
        task.done=offset;
        task.total=resume?cap:0;
        string url=cfg.base+"/"+relative;
        curl_easy_setopt(curl,CURLOPT_URL,url.c_str());
        curl_easy_setopt(curl,CURLOPT_PROTOCOLS,long(CURLPROTO_HTTPS));
        curl_easy_setopt(curl,CURLOPT_SSL_VERIFYPEER,1L);
        curl_easy_setopt(curl,CURLOPT_SSL_VERIFYHOST,2L);
        curl_easy_setopt(curl,CURLOPT_FOLLOWLOCATION,0L);
        curl_easy_setopt(curl,CURLOPT_USERAGENT,"HouseNX/1.1");
        curl_easy_setopt(curl,CURLOPT_CONNECTTIMEOUT,12L);
        curl_easy_setopt(curl,CURLOPT_TIMEOUT,resume?1800L:45L);
        curl_easy_setopt(curl,CURLOPT_LOW_SPEED_LIMIT,512L);
        curl_easy_setopt(curl,CURLOPT_LOW_SPEED_TIME,20L);
        curl_easy_setopt(curl,CURLOPT_NOSIGNAL,1L);
        curl_easy_setopt(curl,CURLOPT_FAILONERROR,1L);
#ifndef __SWITCH__
        if (const char *ca=getenv("HN_TEST_CA")) curl_easy_setopt(curl,CURLOPT_CAINFO,ca);
#endif
        if(offset) curl_easy_setopt(curl,CURLOPT_RESUME_FROM_LARGE,curl_off_t(offset));
        curl_easy_setopt(curl,CURLOPT_WRITEFUNCTION,receive);
        curl_easy_setopt(curl,CURLOPT_WRITEDATA,&sink);
        curl_easy_setopt(curl,CURLOPT_XFERINFOFUNCTION,progress);
        curl_easy_setopt(curl,CURLOPT_XFERINFODATA,&task);
        curl_easy_setopt(curl,CURLOPT_NOPROGRESS,0L);
        CURLcode res=curl_easy_perform(curl);
        long status=0;
        curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&status);
        curl_easy_cleanup(curl);
        bool ok=!fclose(f);
        if (task.cancel) {err="Download cancelled.";return false;}
        if (offset && (res==CURLE_RANGE_ERROR || status==416 || status==200)) {offset=0;continue;}
        if (!ok || res==CURLE_WRITE_ERROR) err="Check SD space and the size in the catalog.";
        else if(status==401 || status==403) err="Server blocked public downloads.";
        else if(status==404 && relative=="catalog.json") err="Catalog unavailable (404).";
        else if(status>=300) err="Server returned HTTP "+std::to_string(status)+".";
        else if(res!=CURLE_OK) err=string("Download failed. ")+curl_easy_strerror(res);
        else if(status!=(offset?206:200) || (resume && sink.offset!=cap)) err="Incomplete file. Try again.";
        else return true;
        return false;
    }
    err="Cannot resume this file.";
    return false;
}
bool refresh(const Config &cfg,vector<Game> &games,Transfer &task,string &message) {
    task.stage=1;
    string tmp=home+"catalog.json.part";
    if (!fetch(cfg,"catalog.json",tmp,256*1024,false,task,message)) return false;
    vector<Game> next;
    if (!parseCatalog(readText(tmp),next)) {message="Invalid catalog. Kept your previous library.";return false;}
    task.stage=2;
    bool missing=false;
    for(auto &g:next) {
        if (task.cancel) {message="Sync cancelled.";return false;}
        if (g.art.empty() || hashFile(g.cover())==g.art) continue;
        string tmpArt=g.cover()+".tmp";
        string reason;
        if (!fetch(cfg,"art/"+g.art+".png",tmpArt,6*1024*1024,false,task,reason) ||
            hashFile(tmpArt)!=g.art || !commit(tmpArt,g.cover())) missing=true;
    }
    if (task.cancel) {message="Sync cancelled.";return false;}
    if (!commit(tmp,home+"catalog.json")) {message="Could not save catalog.";return false;}
    scanGames(cfg,next);
    games.swap(next);
    message=missing?"Catalog synced. Some art is missing.":"Library synced.";
    return true;
}
bool install(const Config &cfg,Game &g,Transfer &task,string &message) {
    g.inspect();
    if (g.conflict()) {message="Another file uses this install path.";return false;}
    if (!g.installed.empty() && !g.update()) {message="Latest version already installed.";return true;}
    if(g.digest.empty()) {message="Copy the game back to the games folder.";return false;}
    mkdir(gamesDir.c_str(),0777);
    if(!g.flat)mkdir(g.directory().c_str(),0777);
    string part=g.path()+"."+g.digest.substr(0,16)+".part";
    task.stage=3;
    if (!fetch(cfg,g.remote(),part,g.bytes,true,task,message)) return false;
    task.stage=4;
    if (hashFile(part)!=g.digest || versionOf(part,g.title)!=g.version) {
        std::remove(part.c_str());
        message="Package check failed. Previous version kept.";
        return false;
    }
    if (task.cancel) {message="Download cancelled.";return false;}
    if (!commit(part,g.path())) {message="Cannot install. Check SD card.";return false;}
    g.inspect();
    message=g.title+" installed.";
    return g.installed==g.version;
}
}
