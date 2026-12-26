#include "combat.hpp"
#include "material.hpp"
#include "emitters.hpp"
#include <stdexcept>

static void check(bool ok){
    if(!ok)throw std::runtime_error("Combat damage regression");
}
int main(){
    static_assert(sizeof(Packet)==36&&sizeof(ImpactEvent)==16&&sizeof(ShipPose)==48);
    using namespace combat;
    Battle battle;
    auto &a=battle.get(1,15);
    auto &b=battle.get(2,15);
    ShipPose view{{{10,0,0,0},{0,10,0,0},{0,0,1,10}}};
    a.pose(view);b.pose(view);
    Packet packet{};
    packet.op=DRAW;packet.w=800;packet.h=446;packet.flags=retro::gl::Depth;
    check(!battle.owner(packet));
    packet.depth=1;check(battle.owner(packet)==&a);
    packet.depth=2;check(battle.owner(packet)==&b);
    packet.flags|=retro::gl::Add;check(!battle.owner(packet));
    auto v=a.local({401,221,0,.1f,0,0,0,0});
    check(std::abs(v.x-1)<1e-5&&std::abs(v.y-2)<1e-5);
    a.pose({});check(!a.visible);
    a.pose(view);
    std::vector<V3> panels{{-5,-5,1},{5,-5,1},{0,5,1},{-5,-5,-1},{5,-5,-1},{0,5,-1}};
    ImpactEvent event{{1,0,1.3f},1};
    a.pending.push_back(event);
    a.apply({},0);check(a.pending.size()==1);
    a.apply(panels,1);
    check(a.hits.scars.size()==1&&b.hits.scars.empty()&&a.pending.empty());
    check(a.hits.scars[0].normal.z>0&&std::abs(a.hits.scars[0].center.z-a.scale)<1e-6f);
    a.pending.push_back(event);a.apply(panels,2);
    check(a.hits.scars.size()==1&&a.hits.scars[0].strength==2);
    a.pending.push_back({{1,0,-1.2f},3});a.apply(panels,3);
    check(a.hits.scars.size()==2&&a.hits.scars.back().normal.z<0);
    for(int i=0;i<40;++i){
        a.pending.push_back({{(i%8-4)*.5f,(i/8-4)*.5f,1},1});
        a.apply(panels,4);
    }
    check(a.hits.scars.size()==damage::Impacts::limit);
    check(battle.get(1,16).hits.scars.empty());
    check(hd::primary(hd::DefiantA)==hd::Defiant&&hd::sheets(hd::Akira)==2);
    check(hd::primary(hd::HidekiPanels)==hd::Hideki&&hd::sheets(hd::Freighter)==1);
    for(int i=0;i<hd::Count;i++)check(hd::match(hd::keys[i])==i);
    std::vector<uint32_t> image(256*256,0xffffffffu);
    check(hd::emitters(34,1,15,150,image.data())==hd::Lamps{});
    image[200+10*256]=0xff0000ffu;
    check(hd::emitters(34,0,200,10,image.data())[0]==255);
    check(!hd::emitters(34,1,200,10,image.data())[0]);
}
