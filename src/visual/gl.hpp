#pragma once
#include <SDL.h>
#include <cstdint>
#include <string>

namespace retro::gl {
// Desktop OpenGL. The caller owns the window and the SDL video lifetime.
class Context {
    SDL_GLContext handle = nullptr;
    SDL_Window *window;
  public:
    int version = 0;
    std::string device;
    explicit Context(SDL_Window *win, int ceiling = 46);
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
    Mipmapped = 1u<<26, Cubic = 1u<<27
};
constexpr unsigned Material = Detail|Linear|Fill|Contrast|Saturation|Metal|Normal;
constexpr unsigned Post = FXAA|CAS|Bloom|HDR|Light|AO|Nebula|Shield|Sparks;
class Canvas {
    Context &ctx;
    unsigned vao = 0, buffer = 0, shader = 0;
    int textured, usage, effects, additive;
  public:
    explicit Canvas(Context &context);
    ~Canvas();
    Canvas(const Canvas &) = delete;
    Canvas &operator=(const Canvas &) = delete;
    // Upload once per frame. Draw ranges retain submission order.
    void begin(const Point *points, size_t count, int width, int height);
    void draw(unsigned first, unsigned count, unsigned texture, unsigned flags);
};
} // namespace retro::gl
