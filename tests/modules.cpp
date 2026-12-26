#include "visual/overlay.hpp"
#include "visual/post.hpp"
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#include <algorithm>
#include <vector>
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <cstdio>
#include <stdexcept>

using namespace retro::gl;
static void check(bool ok,const char *why){
    if(!ok)throw std::runtime_error(why);
}
static void press(retro::Overlay &menu,SDL_Keycode k){
    SDL_Event e{};
    e.key.keysym.sym=k;
    e.key.keysym.scancode=SDL_GetScancodeFromKey(k);
    e.type=SDL_KEYDOWN;
    check(menu.handle(e),"key down leaked");
    e.type=SDL_KEYUP;
    check(menu.handle(e),"key up leaked");
}
static void testSettings(Context &ctx){
    namespace fs=std::filesystem;
    char folder[]="/tmp/retroprism-test-XXXXXX";
    check(mkdtemp(folder)!=nullptr,"temporary settings");
    check(setenv("XDG_CONFIG_HOME",folder,1)==0,"config root");
    auto path=fs::path(folder)/"retroprism"/"first"/"modules.conf";
    auto mask=[](retro::Overlay &o){return o.modules(Depth,1)|o.post();};
    auto reload=[&](const char *id){
        retro::Overlay instance(ctx,0,nullptr,id);
        return mask(instance);
    };
    retro::Overlay first(ctx,0,nullptr,"first");
    check(mask(first)==0,"new game defaults");
    press(first,SDLK_F1);
    press(first,SDLK_F2);
    press(first,SDLK_F3);
    press(first,SDLK_DOWN);
    check(!fs::exists(path),"unrelated keys saved settings");
    press(first,SDLK_RETURN);
    press(first,SDLK_RIGHT);
    press(first,SDLK_KP_ENTER);
    check(reload("first")==(Linear|Bloom),"immediate save across pages");
    check(reload("second")==0,"game isolation");
    retro::Overlay second(ctx,0,nullptr,"second");
    press(second,SDLK_F1);
    press(second,SDLK_t);
    check(reload("second")== (Material|Post),"persist all enabled");
    press(second,SDLK_t);
    check(reload("second")==0,"persist all disabled");
    check(reload("first")==(Linear|Bloom),"other game overwritten");
    retro::Overlay overrideMenu(ctx,Detail,nullptr,"first");
    check(mask(overrideMenu)==(Linear|Bloom|Detail),"startup override");
    check(reload("first")==(Linear|Bloom),"override wrote to disk");
    std::ofstream(path)<<"invalid\nfxaa=1\nunknown=1\nhdr=bad\n";
    check(reload("first")==FXAA,"invalid entries");
    std::ofstream(path)<<"nebula=1\nshields=0\n";
    retro::Overlay effects(ctx,0,nullptr,"first",true);
    check(mask(effects)==Nebula,"legacy nebula preference");
    press(effects,SDLK_F1);
    press(effects,SDLK_RIGHT);
    for(int i=0;i<6;i++)press(effects,SDLK_DOWN);
    press(effects,SDLK_RETURN);
    press(effects,SDLK_p);
    check(effects.previewHit()&&reload("first")== (Nebula|Shield),"shield preview and save");
    press(effects,SDLK_UP);
    press(effects,SDLK_RETURN);
    press(effects,SDLK_F1);
    check(!effects.previewHit()&&reload("first")==Shield,"independent shield persistence");
    std::ofstream(path.parent_path().parent_path()/"blocked")<<"not a directory";
    retro::Overlay blocked(ctx,0,nullptr,"blocked");
    press(blocked,SDLK_F1);
    press(blocked,SDLK_RETURN);
    check(mask(blocked)==Detail,"save error should keep the live change");
    retro::Overlay hud(ctx,0,nullptr,"classic",true);
    press(hud,SDLK_F1);
    press(hud,SDLK_LEFT);
    press(hud,SDLK_RETURN);
    check(hud.classicHUD()&&mask(hud)==0,"HUD leaked into scene flags");
    retro::Overlay restored(ctx,0,nullptr,"classic",true);
    check(restored.classicHUD(),"HUD setting not restored");
    retro::Overlay legacy(ctx,0,nullptr,"classic");
    check(!legacy.classicHUD(),"HUD not supported by adapter");
    press(legacy,SDLK_F1);
    press(legacy,SDLK_t);
    retro::Overlay both(ctx,0,nullptr,"classic",true);
    check(both.classicHUD()&&mask(both)==(Material|Post),"hidden HUD setting lost");
    press(hud,SDLK_RIGHT);
    press(hud,SDLK_RETURN);
    check(mask(hud)==Detail,"HUD page did not wrap");
    press(hud,SDLK_t);
    check(hud.classicHUD()&&mask(hud)==(Material|Post),"enable all including HUD");
    press(hud,SDLK_t);
    check(!hud.classicHUD()&&!mask(hud),"disable all including HUD");
    fs::remove_all(folder);
}
static void test(SDL_Window *win,int version){
    Context ctx(win,version);
    check(ctx.version==version,"requested GL version unavailable");
    testSettings(ctx);
    Canvas canvas(ctx);
    retro::Overlay menu(ctx,0,nullptr);
    constexpr int w=1920,h=1080;
    PostProcess post(ctx,w,h,803);
    GLuint texture;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    std::vector<unsigned> pixels(64*64);
    for(unsigned i=0;i<pixels.size();i++)
        pixels[i]=0xff000000u|((i%64/3+i/128)%2?0x928c76u:0x557899u);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,64,64,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    constexpr unsigned tint=0xffaabbcc;
    Point v[]={
        {200,370,.88f,.001f,tint,0,0,1},{600,370,.88f,.001f,tint,0,1,1},
        {400,50,.88f,.001f,tint,0,.5f,0},
        {400,310,.875f,.001f,tint,0,0,1},{450,310,.875f,.001f,tint,0,1,1},
        {410,270,.875f,.001f,tint,0,.5f,0},
        {310,300,.86f,.001f,0xff4090ff,0,0,1},{324,300,.86f,.001f,0xff4090ff,0,1,1},
        {317,278,.86f,.001f,0xff4090ff,0,.5f,0}};
    const unsigned solid=Depth|WriteDepth;
    auto frame=[&]{
        glDisable(GL_SCISSOR_TEST);
        glViewport(0,0,w,h);
        glDepthMask(GL_TRUE);
        glClearColor(0,0,0,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        canvas.begin(v,9,800,600);
        menu.begin();
        unsigned mask=menu.post();
        if(mask)post.begin();
        glScissor(0,277,w,803);
        canvas.draw(0,6,texture,solid|menu.modules(solid,texture));
        canvas.draw(6,3,0,Depth|Add);
        if(mask){
            post.flare(960,540,.875f);
            check(post.finish(mask,false,true)==mask,"unexpected idle switch");
        }
        std::vector<unsigned> result(w*h);
        ctx.readBGRA(reinterpret_cast<unsigned char*>(result.data()),w,h);
        check(!glGetError(),"GL error");
        return result;
    };
    auto baseline=frame();
    press(menu,SDLK_F1);
    for(unsigned bit=Detail;bit<=Sparks;bit*=2){
        press(menu,SDLK_RETURN);
        check((menu.modules(solid,texture)|menu.post())==bit,"wrong individual toggle");
        auto out=frame();
        int changed=0;
        for(size_t i=0;i<out.size();i++){
            if((out[i]^baseline[i])&0xffffff){
                check(i/w<803,"outside world");
                ++changed;
            }
        }
        printf("GL %d  bit %u  %d changed pixels\n",version,bit,changed);
        check(changed>30,"no visible change");
        press(menu,SDLK_RETURN);
        check(frame()==baseline,"effect not reversible");
        press(menu,SDLK_DOWN);
    }
    press(menu,SDLK_RIGHT);
    press(menu,SDLK_RETURN);
    check(menu.post()==CAS,"second page");
    press(menu,SDLK_RETURN);
    press(menu,SDLK_LEFT);
    press(menu,SDLK_t);
    press(menu,SDLK_p);
    check(menu.previewHit(),"preview");
    check((menu.modules(solid,texture)|menu.post())==(Material|Post),"all on");
    check(frame()!=baseline,"all on image");
    press(menu,SDLK_t);
    check(!menu.previewHit(),"preview left running");
    check(frame()==baseline,"all off image");
    press(menu,SDLK_ESCAPE);
    SDL_Event escape{};
    escape.key.keysym.sym=SDLK_ESCAPE;
    escape.key.keysym.scancode=SDL_SCANCODE_ESCAPE;
    escape.type=SDL_KEYDOWN;
    check(!menu.handle(escape),"mission Escape down swallowed after closing F1");
    escape.type=SDL_KEYUP;
    check(!menu.handle(escape),"mission Escape up swallowed after closing F1");
    // A red collector and a separate additive marker share the same frame.
    // Only the selected emitter should contribute to the ship halo.
    for(int i=3;i<6;i++){
        v[i].u=13.f/256;v[i].v=237.f/256;
    }
    unsigned red=0xff0000ff;
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,&red);
    auto lightingFrame=[&](bool enabled){
        canvas.begin(v,9,800,600);
        post.begin(enabled);
        glScissor(0,277,w,803);
        canvas.shipLights({1,0,0,enabled?1.f:0.f},.3f);
        canvas.draw(3,3,texture,solid);
        canvas.shipLights({},0);
        canvas.draw(6,3,0,Depth|Add);
        post.finish(0,false,true);
        std::vector<unsigned> out(w*h);
        ctx.readBGRA(reinterpret_cast<unsigned char*>(out.data()),w,h);
        check(!glGetError(),"ship bloom GL error");
        return out;
    };
    auto plain=lightingFrame(false),lit=lightingFrame(true);
    int halo=0;
    for(int y=450;y<615;y++)for(int x=665;x<1170;x++){
        size_t i=y*w+x;
        if(lit[i]!=plain[i]){
            check(x>840,"unselected marker caused ship bloom");
            if(!(plain[i]&0xffffff))halo++;
        }
    }
    check(halo>100,"no collector bloom outside the mesh");
    check(plain==lightingFrame(false),"selection leaked into the next frame");
    glDeleteTextures(1,&texture);
}
int main(int argc,char **argv){
    if(SDL_Init(SDL_INIT_VIDEO))return 1;
    auto win=SDL_CreateWindow("RetroPrism test",0,0,1920,1080,SDL_WINDOW_HIDDEN|SDL_WINDOW_OPENGL);
    try{
        test(win,argc==2?atoi(argv[1]):33);
    }catch(const std::exception &e){
        fprintf(stderr,"%s\n",e.what());
        return 1;
    }
    SDL_DestroyWindow(win);
    SDL_Quit();
}
