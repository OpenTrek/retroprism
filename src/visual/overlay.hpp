#pragma once
#include "gl.hpp"
#include "sensors.hpp"
#include <array>
#include <memory>
#include <chrono>

namespace retro {
class Overlay {
    using Clock=std::chrono::steady_clock;
    struct Tile;
    std::unique_ptr<Tile> menu,stats;
    enum Mode {Hidden,Full,Fps} mode=Hidden;
    bool preview=false,opened=false,dirty=true,timing=false;
    std::array<bool,SDL_NUM_SCANCODES> captured{};
    unsigned capturedButtons=0;
    unsigned selected=0,enabled=0,applied=0,lastApplied=0;
    std::string settingsPath;
    enum SaveState {Idle,Saved,Failed} saveState=Idle;
    unsigned queries[4]{},slot=0;
    bool pending[4]{};
    Clock::time_point previous{},start{},refresh{},sample{};
    std::array<double,120> history{};
    size_t next=0,count=0;
    double gpuMs=-1,swapMs=-1;
    Sensors machine;
    std::string device;
    int version;
    unsigned rows,all;
    void drawMenu();
    void drawStats(double submit,unsigned calls,unsigned triangles,int width,int height);
public:
    // Optional adapter module. Never forward this bit to a shader.
    static constexpr unsigned ClassicHUD=1u<<31;
    bool classicHUD()const{return enabled&all&ClassicHUD;}
    void appliedHUD(){applied|=enabled&all&ClassicHUD;}
    explicit Overlay(const gl::Context &ctx,unsigned initial,const char *statsMode,const char *gameId=nullptr,bool offerHUD=false);
    ~Overlay();
    bool handle(const SDL_Event &event);
    unsigned post() const {return enabled & gl::Post;}
    void appliedPost(unsigned mask){applied|=mask;}
    bool previewHit() const {return opened && preview;}
    void begin();
    unsigned modules(unsigned flags,unsigned texture);
    void finish(gl::Canvas &canvas,int width,int height,unsigned calls,unsigned triangles);
    void present(SDL_Window *window);
};
}
