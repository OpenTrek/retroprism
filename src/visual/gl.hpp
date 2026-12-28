#pragma once
#include <SDL.h>
#include <cstdint>
#include <string>
#include <memory>
#include <array>
#include "hull.hpp"

namespace retro::gl {
// Desktop OpenGL. The caller owns the window and the SDL video lifetime.
class Context {
    SDL_GLContext handle = nullptr;
    SDL_Window *window;
  public:
    int version = 0;
    std::string device;
    explicit Context(SDL_Window *win, int ceiling = 46, bool compatibility = false);
    ~Context();
    Context(const Context &) = delete;
    Context &operator=(const Context &) = delete;
    void activate();
    void restore() noexcept { SDL_GL_MakeCurrent(window,handle); }
    unsigned program(const char *vertex, const char *fragment) const;
    void upload(unsigned buffer, const void *data, size_t bytes) const;
    void readBGRA(unsigned char *out, int w, int h) const;
};

// Pretransformed vertices: top-left origin, z in [0,1], reciprocal w and packed ARGB.
struct Point {
    float x, y, z, q;
    uint32_t color, spare;
    float u, v;
};
enum Flags : unsigned {
    Lines = 1, Depth = 2, WriteDepth = 4, Add = 8, AlphaAdd = 16,
    CullCW = 32, CullCCW = 64, ClampU = 128, ClampV = 256, Premultiplied = 512, Detail = 1024,
    Linear = 2048, Fill = 4096, Contrast = 8192, Saturation = 16384,
    Metal = 1u<<15, Normal = 1u<<16, FXAA = 1u<<17, CAS = 1u<<18,
    Bloom = 1u<<19, HDR = 1u<<20, Light = 1u<<21, AO = 1u<<22,
    Nebula = 1u<<23, Shield = 1u<<24, Sparks = 1u<<25,
    Mipmapped = 1u<<26, Cubic = 1u<<27, Interface = 1u<<28, SmoothLines = 1u<<29
};
constexpr unsigned Material = Detail|Linear|Fill|Contrast|Saturation|Metal|Normal;
constexpr unsigned Post = FXAA|CAS|Bloom|HDR|Light|AO|Nebula|Shield|Sparks;
struct Maps {unsigned texture[4]{};};
struct Planet {
    unsigned first=0,count=0,mask=0;
    int kind=0;
    float radiusX=0,radiusY=0,angle=0;
    unsigned orbit=0;
    int subdivision()const{return radiusY>340?6:radiusY>85?4:2;}
    unsigned triangles()const{
        int n=subdivision();
        return count/3*((orbit&512)?3*n*n/2:1);
    }
};
// Treatments for small additive sprites, in shader order.
enum class SpriteKind {None,Explosion,Plasma,Glow,Discharge,Beam,Shockwave};
class Canvas {
    Context &ctx;
    unsigned vao = 0, buffer = 0, shader = 0;
    bool patches;
    std::unique_ptr<Canvas> tess;
    unsigned weather[2]{};
    int orbitMask,weatherUnit;
    int frameWidth=0,frameHeight=0;
    int materialFlags=0;
    int textured, usage, effects, additive;
    int meshLines;
    int hullMode,hullRows,hullCenter,hullTint,hullFactors;
    int impactCount,impactFrame,impactBasis,impactData,impactFx,combatScale;
    int damageMask,damageField,damageTime;
    int hdMask,hdUnits[4],shipLevels,shipTime,shipStyle,shipLamps;
    int gasMode,gasTime,spriteMode,spriteTime;
    int planetMask,planetKind,planetRadius,sunAngle,planetTime;
  public:
    enum class Mode { Scene, Viewer, Patches };
    explicit Canvas(Context &context,Mode mode=Mode::Scene);
    ~Canvas();
    Canvas(const Canvas &) = delete;
    Canvas &operator=(const Canvas &) = delete;
    // Upload once per frame. Draw ranges retain submission order.
    void begin(const Point *points, size_t count, int width, int height);
    void draw(unsigned first, unsigned count, unsigned texture, unsigned flags);
    void material(const Maps &maps,unsigned mask,bool world,bool viewNormals=false);
    void endMaterial();
    void meshOverlay(bool enabled);
    void hull(const HullMesh &mesh,const HullPose &pose,const std::array<float,3> &factors,
              unsigned texture,unsigned flags,unsigned first=0,unsigned count=0);
    void impacts(unsigned count,const float *records,const float *basis,float cx,float cy,float radius,unsigned mask,float scale=0);
    void clearImpacts();
    void damage(unsigned field,unsigned mask,float seconds);
    void gasLayer(int layer,float seconds);
    void sprite(SpriteKind kind,float seconds);
    void shipLights(const std::array<float,4> &levels,float seconds,int group=55,unsigned lamps=0);
    const Context &context()const{return ctx;}
    void globe(const Planet &planet,unsigned texture,unsigned flags,float seconds);
};
} // namespace retro::gl
