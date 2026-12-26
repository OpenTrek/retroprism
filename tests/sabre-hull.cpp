#include "sabre-hull.hpp"
#include <filesystem>
#include <stdexcept>
static void check(bool ok,const char *what){
    if(!ok)throw std::runtime_error(what);
}
int main(){
    namespace fs=std::filesystem;
    auto cwd=fs::current_path();
    char dir[]="/tmp/retroprism-hull-XXXXXX";
    check(mkdtemp(dir),"temp directory");
    fs::current_path(dir);
    hull::Profile p;
    check(!p.preview.mask&&!fs::exists(hull::file),"defaults");
    p.preview.adjust(0,1);
    p.preview.adjust(3,-1);
    check(p.preview.level()==3&&p.preview.mask==9&&p.apply(false),"save");
    hull::Profile reopened;
    check(reopened.saved==p.preview&&reopened.saved.amount[3]==90,"persistence");
    check(reopened.apply(true)&&hull::Profile{}.saved==hull::Settings{},"reset");
    std::ofstream(hull::file)<<"subdivision 1 99\nnormals 1 -3\nspill 1 105\n";
    check(hull::Profile{}.saved.mask==8,"invalid entries");
    check(!fs::exists("lighting-sabre.conf")&&!fs::exists("material-sabre.conf"),"independent profiles");
    hull::Profile other("akira");
    other.preview.mask=15;
    check(other.apply(false)&&hull::Profile("akira").saved.mask==15,"Akira persistence");
    check(hull::Profile("defiant").saved.mask==0&&hull::Profile{}.saved.mask==8,"distinct hull profiles");
    fs::remove(other.path);
    fs::remove(hull::file);
    fs::current_path(cwd);

    // Two sections meeting at a UV seam, with non-coplanar corners.
    using V=catalog::Vertex;
    V a{0,0,0,0,0,1,0,0},b{0,1,0,0,0,1,0,1},c{1,0,0,0,0,1,1,0},d{1,1,-.2f,0,0,1,2,1};
    catalog::Model model;
    model.images.push_back({256,256,std::vector<uint32_t>(65536,0xff333333)});
    model.parts.push_back({0,{a,b,c}});
    b.u=1;c.u=2;
    model.parts.push_back({0,{c,b,d}});
    for(int level=0;level<=3;level++){
        auto mesh=hull::build(model,level);
        check(mesh.size()==size_t(6<<(level*2)),"triangle count");
        for(auto &v:mesh)check(std::isfinite(v.position[0]+v.normal[1]+v.bounce[3]+v.lamps[2]),"finite transport");
        if(level==1){
            auto &m1=mesh[4],&m2=mesh[12+1];
            for(int k=0;k<3;k++)check(m1.position[k]==m2.position[k],"watertight edge");
            check(m1.uv[0]!=m2.uv[0],"preserve UV seam");
        }
    }
    hull::Alignment alignment(model);
    std::vector<retro::gl::Point> points;
    for(int i:{1,0})for(auto &v:model.parts[i].triangles){
        float q=1/(4-v.z);
        points.push_back({400+600*v.x*q,223-780*v.y*q,1-.2f*q,q,0xffffffff,0,v.u,v.v});
    }
    retro::gl::HullPose pose;
    auto fit=[&]{return alignment.fit(points.data(),points.size(),400,223,false,pose);};
    check(fit()&&std::abs(pose.rows[0][0]-600)<.001f,"permuted projection");
    points.front().x+=5;
    check(!fit(),"deformed geometry");
    points.front().x-=5;
    points.front().q=0;
    check(!fit(),"invalid reciprocal depth");
    points.pop_back();
    check(!fit(),"clipped geometry");
}
