#pragma once
#include <array>
#include <vector>

namespace retro::gl {
// Static model-space stream. Keep the 32-byte guest vertex ABI unchanged.
struct HullVertex {
    float position[3],uv[2],normal[3],flatNormal[3],original[3];
    float bounce[4],lamps[3];
};
struct HullPose {
    // Four affine rows: centered X/Wrecip, Y/Wrecip, depth, 1/Wrecip.
    float rows[4][4]{},center[2]{},tint[3]{};
    bool viewer=false;
};
class HullMesh {
    friend class Canvas;
    unsigned vao=0,buffer=0,count=0;
  public:
    HullMesh()=default;
    HullMesh(const HullMesh &)=delete;
    HullMesh &operator=(const HullMesh &)=delete;
    ~HullMesh();
    void upload(const std::vector<HullVertex> &vertices);
    unsigned triangles()const{return count/3;}
};
}
