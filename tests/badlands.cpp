#include "badlands.hpp"
#include <stdexcept>

static void check(bool value){
    if(!value)throw std::runtime_error("Badlands camera regression");
}

int main(){
    static_assert(sizeof(WorldCamera)==128);
    badlands::Camera camera;
    WorldCamera source{};
    camera.set(source);
    check(!camera.valid);
    source.projection[0][0]=2;
    source.projection[1][1]=3.5f;
    source.projection[2][2]=1.0001f;
    source.projection[2][3]=1;
    source.projection[3][2]=-150.015f;
    // Camera looking along +Z, with an off-axis point on the flight plane.
    for(int i=0;i<4;i++)source.view[i][i]=1;
    source.view[3][0]=-496000;
    source.view[3][1]=-500350;
    source.view[3][2]=-390000;
    camera.set(source);
    check(camera.valid&&camera.eye[0]==-4000&&camera.eye[1]==350&&camera.eye[2]==-110000);
    auto trace=[&](float x,float y,float z,int axis){
        return camera.eye[axis]+z*(camera.rays[axis]*x+camera.rays[3+axis]*y+camera.rays[6+axis]);
    };
    // Moving halfway towards a fixed column doubles its angular offset
    // in normalized screen coordinates. Both rays must hit the same point.
    for(float depth:{60000.f,30000.f}){
        source.view[3][2]=-(450000-depth);
        camera.set(source);
        float x=1.5f*10000/depth,y=-3.5f*350/depth;
        check(std::abs(trace(x,y,depth,0)-6000)<.01f);
        check(std::abs(trace(x,y,depth,1))<.01f);
        check(std::abs(trace(x,y,depth,2)+50000)<.01f);
        float z=camera.depth[0]+camera.depth[1]/depth;
        check(std::abs(camera.depth[1]/(z-camera.depth[0])-depth)<1.f);
    }
    // Rotate 90 degrees about Y without moving the eye.
    source.view[0][0]=source.view[2][2]=0;
    source.view[0][2]=1;
    source.view[2][0]=-1;
    source.view[3][0]=420000;
    source.view[3][2]=-496000;
    camera.set(source);
    check(camera.eye[0]==-4000&&camera.eye[2]==-80000);
    check(trace(0,0,10000,0)==6000&&trace(0,0,10000,2)==-80000);
    source.projection[0][0]=0;
    camera.set(source);
    check(!camera.valid);
}
