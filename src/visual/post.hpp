#pragma once
#include "gl.hpp"

namespace retro::gl {
// Scope a floating-point pass around the world only. The adapter supplies
// screen-space flare candidates and a separate, explicitly requested preview.
class PostProcess {
    int width,height,bottom;
    unsigned scene=0,intermediate=0,textures[4]{};
    unsigned lighting=0,resolve=0,particles=0;
    unsigned selected=0;
    bool selective=false;
    int previous=0;
    float hitX=0,hitY=0,hitDepth=0,age=2;
    Uint64 last=0;
public:
    PostProcess(const Context &ctx,int w,int h,int worldHeight);
    PostProcess(const PostProcess &)=delete;
    PostProcess &operator=(const PostProcess &)=delete;
    ~PostProcess();
    void begin(bool selectiveBloom=false,bool copyBackground=false);
    // An adapter can resolve its own emitter attachment before finish().
    template<class Filter> void filterSelection(Filter &&filter){
        if(!selective)return;
        filter(textures[0],selected,width,height,bottom);
        selective=false;
    }
    unsigned sceneDepth()const{return textures[1];}
    void clearSelection();
    void flare(float x,float y,float depth);
    unsigned finish(unsigned mask,bool preview,bool emitted,int left=0);
};
}
