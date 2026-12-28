#include "overlay.hpp"
#include "i18n.hpp"
#include <cairo.h>
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <numeric>
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <unistd.h>
#include <stdexcept>

namespace retro {
namespace {
using i18n::text;
struct Module {unsigned bit;const char *key;i18n::Id name,hint;};
constexpr Module modulesList[]={
    {gl::Detail,"detail",i18n::Detail,i18n::DetailHint},
    {gl::Linear,"bilinear",i18n::Bilinear,i18n::BilinearHint},
    {gl::Fill,"fill",i18n::Fill,i18n::FillHint},
    {gl::Contrast,"contrast",i18n::Contrast,i18n::ContrastHint},
    {gl::Saturation,"saturation",i18n::Saturation,i18n::SaturationHint},
    {gl::Metal,"metal",i18n::Metal,i18n::MetalHint},
    {gl::Normal,"normal-map",i18n::Normal,i18n::NormalHint},
    {gl::FXAA,"fxaa",i18n::Fxaa,i18n::FxaaHint},
    {gl::CAS,"cas",i18n::Cas,i18n::CasHint},
    {gl::Bloom,"bloom",i18n::Bloom,i18n::BloomHint},
    {gl::HDR,"hdr",i18n::Hdr,i18n::HdrHint},
    {gl::Light,"dynamic-light",i18n::Light,i18n::LightHint},
    {gl::AO,"ssao",i18n::Ssao,i18n::SsaoHint},
    {gl::Nebula,"nebula",i18n::Nebula,i18n::NebulaHint},
    {gl::Shield,"shields",i18n::Shields,i18n::ShieldsHint},
    {gl::Sparks,"particles",i18n::Particles,i18n::ParticlesHint},
    {Overlay::ClassicHUD,"hud-hd-classic",i18n::Hud,i18n::HudHint}
};
constexpr unsigned page=8,graphics=gl::Material|gl::Post;
static_assert([]{
    unsigned bits=0;
    for(auto m:modulesList)bits|=m.bit;
    return bits==(graphics|Overlay::ClassicHUD);
}());
// Persist stable keys independently of the menu order, language and GL flags.
namespace fs=std::filesystem;
std::string configPath(const std::string &game){
    if(game.empty()||game.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_")!=std::string::npos)
        return {};
    fs::path base;
    if(auto xdg=getenv("XDG_CONFIG_HOME"))base=xdg;
    if(!base.is_absolute()){
        auto home=getenv("HOME");
        if(!home||!fs::path(home).is_absolute())return {};
        base=fs::path(home)/".config";
    }
    return base/"retroprism"/game/"modules.conf";
}
unsigned loadModules(const std::string &path){
    std::ifstream file(path);
    unsigned mask=0;
    std::string line;
    while(std::getline(file,line)){
        auto eq=line.find('=');
        if(eq==std::string::npos)continue;
        for(auto &m:modulesList){
            if(line.compare(0,eq,m.key)!=0)continue;
            if(line.substr(eq+1)=="1")mask|=m.bit;
            if(line.substr(eq+1)=="0")mask&=~m.bit;
            break;
        }
    }
    return file.bad()?0:mask;
}
bool saveModules(const std::string &path,unsigned mask){
    if(path.empty())return false;
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(),ec);
    if(ec)return false;
    std::string data;
    for(auto &m:modulesList){
        data+=m.key;
        data+=(mask&m.bit)?"=1\n":"=0\n";
    }
    // Replace the file only after the complete selection has been written.
    std::string temp=path+".XXXXXX";
    int fd=mkstemp(temp.data());
    if(fd<0)return false;
    bool ok=write(fd,data.data(),data.size())==ssize_t(data.size());
    if(close(fd)!=0)ok=false;
    if(ok&&std::rename(temp.c_str(),path.c_str())==0)return true;
    unlink(temp.c_str());
    return false;
}
constexpr unsigned white=0xf1f7fc,muted=0x9bb5ca,cyan=0x60e8eb,gold=0xffbf71;
double ms(std::chrono::steady_clock::duration d){
    return std::chrono::duration<double,std::milli>(d).count();
}
std::string number(double value,const char *format){
    if(value<0)return "—";
    char out[64];
    snprintf(out,sizeof out,format,value);
    return out;
}
std::string memory(double used,double total){
    if(used<0||total<=0)return "—";
    return number(used/1024,"%.1f")+" / "+number(total/1024,"%.1f GiB");
}
}
struct Overlay::Tile {
    int w,h;
    cairo_surface_t *surface;
    cairo_t *cr;
    GLuint texture=0;
    Tile(int width,int height):w(width),h(height){
        surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,w,h);
        cr=cairo_create(surface);
        glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_BGRA,GL_UNSIGNED_BYTE,nullptr);
    }
    ~Tile(){
        glDeleteTextures(1,&texture);
        cairo_destroy(cr);
        cairo_surface_destroy(surface);
    }
    void color(unsigned c,double a=1){
        cairo_set_source_rgba(cr,(c>>16)/255.,((c>>8)&255)/255.,(c&255)/255.,a);
    }
    void box(int x,int y,int width,int height,unsigned c,double a=1){
        color(c,a);
        cairo_rectangle(cr,x,y,width,height);
        cairo_fill(cr);
    }
    void clear(unsigned accent){
        cairo_set_operator(cr,CAIRO_OPERATOR_SOURCE);
        box(0,0,w,h,0x081322,.94);
        cairo_set_operator(cr,CAIRO_OPERATOR_OVER);
        box(0,0,w,3,accent);
        box(0,h-1,w,1,accent,.45);
    }
    void label(int x,int y,const std::string &str,int size,unsigned c,bool right=false){
        color(c);
        cairo_select_font_face(cr,"DejaVu Sans",CAIRO_FONT_SLANT_NORMAL,CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr,size);
        cairo_text_extents_t bounds;
        cairo_text_extents(cr,str.c_str(),&bounds);
        cairo_move_to(cr,right?x-bounds.x_advance:x,y);
        cairo_show_text(cr,str.c_str());
    }
    // Fixed texts carry their own font size, checked against the layout.
    void label(int x,int y,i18n::Id id,unsigned c,bool right=false){
        label(x,y,text(id),i18n::entries[id].size,c,right);
    }
    void label(int x,int y,i18n::Id id,const std::string &value,unsigned c,bool right=false){
        label(x,y,text(id,value),i18n::entries[id].size,c,right);
    }
    void upload(){
        if(cairo_status(cr)!=CAIRO_STATUS_SUCCESS)throw std::runtime_error(cairo_status_to_string(cairo_status(cr)));
        cairo_surface_flush(surface);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,cairo_image_surface_get_data(surface));
    }
    void show(gl::Canvas &canvas,int x,int y){
        static const gl::Point quad[]={
            {0,0,0,1,~0u,0,0,0},{1,0,0,1,~0u,0,1,0},{1,1,0,1,~0u,0,1,1},
            {0,0,0,1,~0u,0,0,0},{1,1,0,1,~0u,0,1,1},{0,1,0,1,~0u,0,0,1}};
        glDisable(GL_SCISSOR_TEST);
        glViewport(x,y,w,h);
        canvas.begin(quad,6,1,1);
        canvas.draw(0,6,texture,gl::Premultiplied|gl::ClampU|gl::ClampV);
    }
};

Overlay::Overlay(const gl::Context &ctx,unsigned initial,const char *statsMode,const char *gameId,bool offerHUD)
    :enabled(initial),device(ctx.device),version(ctx.version),
     rows(std::size(modulesList)-(offerHUD?0:1)),all(graphics|(offerHUD?ClassicHUD:0u)){
    if(gameId){
        settingsPath=configPath(gameId);
        if(settingsPath.empty())saveState=Failed;
        else enabled|=loadModules(settingsPath);
    }
    if(statsMode && !strcmp(statsMode,"full"))mode=Full;
    if(statsMode && !strcmp(statsMode,"fps"))mode=Fps;
    glGenQueries(4,queries);
}
Overlay::~Overlay(){glDeleteQueries(4,queries);}
bool Overlay::handle(const SDL_Event &e){
    // Match releases to their original recipient, even across a menu toggle.
    if(e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP){
        if(e.button.button!=SDL_BUTTON_LEFT && e.button.button!=SDL_BUTTON_RIGHT)return false;
        unsigned bit=SDL_BUTTON(e.button.button);
        if(e.type==SDL_MOUSEBUTTONDOWN){
            if(opened)capturedButtons|=bit;
            return opened;
        }
        bool consumed=capturedButtons&bit;
        capturedButtons&=~bit;
        return consumed;
    }
    if(e.type!=SDL_KEYDOWN && e.type!=SDL_KEYUP)return opened && e.type==SDL_MOUSEMOTION;
    auto key=e.key.keysym.sym;
    bool shortcut=key==SDLK_F1||key==SDLK_F2||key==SDLK_F3;
    auto &consumed=captured[e.key.keysym.scancode];
    if(e.type==SDL_KEYUP){
        bool wasCaptured=consumed;
        consumed=false;
        return shortcut||wasCaptured;
    }
    if(key==SDLK_F12)return false;
    if(!e.key.repeat)consumed=shortcut||opened;
    if(!shortcut&&!opened)return consumed;
    if(!consumed)return true;
    if(e.key.repeat && key!=SDLK_DOWN && key!=SDLK_UP)return true;
    unsigned before=enabled;
    if(key==SDLK_F1||key==SDLK_ESCAPE){opened=!opened;preview=false;}
    else if(key==SDLK_F2||key==SDLK_F3){
        Mode target=key==SDLK_F2?Full:Fps;
        mode=mode==target?Hidden:target;
        refresh=sample={};
        fprintf(stderr,"telemetry=%s\n",mode==Full?"full":mode==Fps?"fps":"off");
    }else if(key==SDLK_DOWN)selected=(selected+1)%rows;
    else if(key==SDLK_UP)selected=(selected+rows-1)%rows;
    else if(key==SDLK_LEFT||key==SDLK_RIGHT){
        unsigned pages=(rows+page-1)/page;
        unsigned nextPage=(selected/page+(key==SDLK_RIGHT?1:pages-1))%pages;
        selected=std::min(rows-1,nextPage*page+selected%page);
    }
    else if(key==SDLK_t){
        enabled=(enabled&~all)|((enabled&all)==all?0:all);
        fprintf(stderr,"modules=%s\n",(enabled&all)?"all":"none");
    }else if(key==SDLK_p)preview=!preview;
    else if(key==SDLK_RETURN||key==SDLK_KP_ENTER){
        auto &m=modulesList[selected];
        enabled^=m.bit;
        fprintf(stderr,"%s=%d\n",m.key,enabled&m.bit?1:0);
    }
    if(before!=enabled&&!settingsPath.empty()){
        saveState=saveModules(settingsPath,enabled)?Saved:Failed;
        if(saveState==Failed)fprintf(stderr,"Cannot save graphics settings to %s\n",settingsPath.c_str());
    }
    if(!(enabled&(gl::Light|gl::Shield|gl::Sparks)))preview=false;
    dirty=true;
    return true;
}
void Overlay::begin(){
    start=Clock::now();
    applied=0;
    if(mode!=Full)return;
    if(pending[slot]){
        GLint ready=0;
        glGetQueryObjectiv(queries[slot],GL_QUERY_RESULT_AVAILABLE,&ready);
        if(!ready)return;
        GLuint64 ns;
        glGetQueryObjectui64v(queries[slot],GL_QUERY_RESULT,&ns);
        gpuMs=ns/1e6;
        pending[slot]=false;
    }
    glBeginQuery(GL_TIME_ELAPSED,queries[slot]);
    timing=true;
}
unsigned Overlay::modules(unsigned flags,unsigned texture){
    if(!(flags&gl::Depth)||(flags&(gl::Lines|gl::Add|gl::AlphaAdd)))return 0;
    unsigned mask=enabled&gl::Material;
    if(!texture)mask&=~(gl::Linear|gl::Detail|gl::Normal);
    applied|=mask;
    return mask;
}
void Overlay::drawMenu(){
    if(!menu)menu=std::make_unique<Tile>(474,678);
    auto &t=*menu;
    t.clear(gold);
    t.label(24,34,i18n::GraphicsHeader,gold);
    t.label(450,34,"F1",15,gold,true);
    t.label(24,77,modulesList[selected].bit==ClassicHUD?i18n::InterfacePage:i18n::ModulesPage,white);
    unsigned first=selected/page*page;
    t.label(450,74,"0"+std::to_string(first/page+1)+" / 0"+std::to_string((rows+page-1)/page),17,muted,true);
    for(unsigned i=first;i<std::min(rows,first+page);++i){
        auto &m=modulesList[i];
        int y=101+50*(i-first);
        bool on=enabled&m.bit;
        unsigned shade=on?(applied&m.bit?cyan:gold):muted;
        t.box(16,y,442,46,selected==i?0x24435b:0x102338);
        if(selected==i)t.box(16,y,4,46,gold);
        t.label(32,y+30,m.name,white);
        t.label(386,y+29,on?(applied&m.bit?i18n::Applied:i18n::Waiting):i18n::Off,shade,true);
        t.box(400,y+14,42,18,shade,.32);
        t.box(on?425:403,y+17,14,12,shade);
    }
    if(modulesList[selected].bit==ClassicHUD){
        t.label(32,194,i18n::HudLayout,white);
        t.label(32,228,i18n::HudToggle,muted);
    }
    t.label(24,532,modulesList[selected].hint,gold);
    t.box(24,550,426,1,muted,.35);
    t.label(24,582,i18n::MenuKeys,white);
    t.label(24,617,(enabled&all)==all?i18n::AllOff:i18n::AllOn,cyan);
    if(enabled&(gl::Light|gl::Shield|gl::Sparks))
        t.label(450,617,preview?i18n::PreviewStop:i18n::PreviewHit,preview?gold:cyan,true);
    t.label(24,651,i18n::MenuClose,muted);
    if(saveState!=Idle)
        t.label(184,651,saveState==Saved?i18n::Saved:i18n::Unsaved,saveState==Saved?cyan:gold);
    t.label(450,651,i18n::ActiveCount,
            std::to_string(__builtin_popcount(enabled&all))+" / "+std::to_string(rows),muted,true);
    t.upload();
}
void Overlay::drawStats(double submit,unsigned calls,unsigned triangles,int width,int height){
    bool full=mode==Full;
    int w=full?412:154;
    if(!stats||stats->w!=w)stats=std::make_unique<Tile>(w,full?522:60);
    auto &t=*stats;
    t.clear(cyan);
    auto sorted=history;
    std::sort(sorted.begin(),sorted.begin()+count);
    double total=std::accumulate(sorted.begin(),sorted.begin()+count,0.);
    auto fps=number(total>0?1000.*count/total:-1,"%.1f");
    if(!full){
        t.label(89,40,fps,26,white,true);
        t.label(99,40,"FPS",17,cyan);
        t.upload();
        return;
    }
    t.label(22,34,i18n::StatsHeader,cyan);
    t.label(w-22,34,"F2",15,cyan,true);
    t.label(20,86,fps,39,white);
    t.label(135,85,"FPS",18,cyan);
    t.label(w-22,83,number(count?total/count:-1,"%.2f ms"),22,white,true);
    t.box(22,103,368,69,0x122a40);
    t.box(22,143,368,1,muted,.65);
    for(size_t i=0;i<count;++i){
        double dt=history[(next+history.size()-1-i)%history.size()];
        int bar=std::clamp(int(dt*1.74),1,69);
        t.box(386-3*i,172-bar,2,bar,dt>22?gold:cyan);
    }
    t.label(22,196,i18n::LastFrames,std::to_string(count),muted);
    t.label(w-22,196,"P95   "+number(count?sorted[(95*count-1)/100]:-1,"%.2f ms"),14,white,true);
    auto row=[&](int y,const char *title,const std::string &value){
        t.label(22,y,title,16,muted);
        t.label(w-22,y,value,16,white,true);
    };
    t.label(22,234,device.substr(0,34),17,cyan);
    row(264,text(i18n::GpuUse),number(machine.gpu,"%.0f %%"));
    row(293,"VRAM",memory(machine.vram,machine.vramTotal));
    row(322,text(i18n::CpuUse),number(machine.cpu,"%.1f %%"));
    row(351,"RAM",memory(machine.ram,machine.ramTotal));
    t.box(22,371,368,1,muted,.35);
    t.label(22,401,"OpenGL "+number(version/10.,"%.1f"),17,cyan);
    t.label(w-22,401,std::to_string(width)+" × "+std::to_string(height),17,cyan,true);
    row(431,text(i18n::CpuSubmit),number(gpuMs,"%.2f")+"  /  "+number(submit,"%.2f ms"));
    row(460,text(i18n::Present),number(swapMs,"%.2f ms"));
    row(489,text(i18n::Draws),std::to_string(calls)+"  /  "+std::to_string(triangles));
    t.upload();
}
void Overlay::finish(gl::Canvas &canvas,int width,int height,unsigned calls,unsigned triangles){
    if(timing){
        glEndQuery(GL_TIME_ELAPSED);
        pending[slot]=true;
        slot=(slot+1)%4;
        timing=false;
    }
    auto now=Clock::now();
    if(opened){
        if(dirty||applied!=lastApplied)drawMenu();
        lastApplied=applied;
        dirty=false;
        menu->show(canvas,24,height-menu->h-24);
    }
    if(mode==Hidden)return;
    if(mode==Full && (sample==Clock::time_point{}||ms(now-sample)>=500)){
        machine.sample();
        sample=now;
    }
    if(refresh==Clock::time_point{}||ms(now-refresh)>=100){
        drawStats(ms(now-start),calls,triangles,width,height);
        refresh=now;
    }
    stats->show(canvas,width-stats->w-24,height-stats->h-24);
}
void Overlay::present(SDL_Window *window){
    auto then=Clock::now();
    SDL_GL_SwapWindow(window);
    auto presented=Clock::now();
    swapMs=ms(presented-then);
    if(previous!=Clock::time_point{}){
        history[next]=ms(presented-previous);
        next=(next+1)%history.size();
        count=std::min(count+1,history.size());
    }
    previous=presented;
}
}
