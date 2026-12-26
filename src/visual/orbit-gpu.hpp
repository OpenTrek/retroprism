#pragma once
namespace retro::gl {
// Adapted from atmosphere/shaders/clouds.ts. Both generators sample the
// same tileable field. The compute tier resolves the fine erosion octave.
constexpr char noiseSource[]=R"(
vec3 jitter(vec3 p,float period,float seed){
    p=fract((mod(p,period)+seed)*vec3(.1031,.11369,.13787));
    p+=dot(p,p.yxz+19.19);
    return fract((p.xxy+p.yxx)*p.zyx);
}
float perlin(vec3 p,float period){
    vec3 q=p*period,i=floor(q),f=fract(q);
    vec3 u=f*f*f*(f*(f*6.-15.)+10.);
    float sum=0.;
    for(int j=0;j<8;j++){
        vec3 b=vec3(j&1,(j>>1)&1,j>>2);
        vec3 w=mix(1.-u,u,b);
        vec3 grad=jitter(i+b,period,11.)*2.-1.;
        sum+=dot(grad,f-b)*w.x*w.y*w.z;
    }
    return sum;
}
float worley(vec3 p,float period){
    vec3 q=p*period,i=floor(q),f=fract(q);
    float best=1.;
    for(int z=-1;z<=1;z++)for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
        vec3 b=vec3(x,y,z);
        vec3 d=b+jitter(i+b,period,31.)-f;
        best=min(best,dot(d,d));
    }
    return 1.-sqrt(best);
}
vec4 field(vec3 p){
    float pf=clamp(.5+.75*(perlin(p,3.)+.5*perlin(p,6.)+.25*perlin(p,12.)),0.,1.);
    float a=worley(p,3.),b=worley(p,6.),c=worley(p,12.);
    float wf=.625*a+.25*b+.125*c;
    float pw=(pf-(wf-1.))/(2.-wf);
    float erosion=(1.-(.6*b+.4*c))*.55;
    return vec4(max(0.,(pw-erosion)/(1.-erosion)),wf,pf,c);
}
)";
constexpr char generateVolume[]=R"(
layout(local_size_x=4,local_size_y=4,local_size_z=4) in;
layout(rgba8,binding=0) writeonly uniform image3D volume;
void main(){
    ivec3 id=ivec3(gl_GlobalInvocationID);
    vec3 p=(vec3(id)+.5)/vec3(imageSize(volume));
    vec4 f=field(p);
    f.a=.48*f.a+.52*worley(p,24.);
    imageStore(volume,id,f);
}
)";
constexpr char generateSlice[]=R"(
uniform float layer;
out vec4 value;
void main(){value=field(vec3(gl_FragCoord.xy,layer+.5)/48.);}
)";
constexpr char patchEval[]=R"(
layout(triangles,equal_spacing,ccw) in;
in vec2 vCoord[];
in vec4 vTint[];
in vec3 vNormal[];
out vec2 coord;
out vec3 globeNormal;
noperspective out vec2 projection;
noperspective out vec4 tint;
uniform vec2 extent,planetRadius;
uniform sampler2D image,hdSurface,hdColor;
uniform int hdMask,planetMask;
void main(){
    vec3 b=gl_TessCoord;
    coord=b.x*vCoord[0]+b.y*vCoord[1]+b.z*vCoord[2];
    tint=b.x*vTint[0]+b.y*vTint[1]+b.z*vTint[2];
    vec3 raw=b.x*vNormal[0]+b.y*vNormal[1]+b.z*vNormal[2];
    globeNormal=normalize(raw);
    vec4 clip=b.x*gl_in[0].gl_Position+b.y*gl_in[1].gl_Position+b.z*gl_in[2].gl_Position;
    float h=0.;
    if(planetMask!=128){
        vec3 rgb=(hdMask&1)!=0?textureLod(hdColor,coord,0.).rgb:textureLod(image,coord,0.).rgb;
        float height=(hdMask&32)!=0?textureLod(hdSurface,coord,0.).a:dot(rgb,vec3(.2126,.7152,.0722));
        h=(height-.36)*.021;
    }
    projection=clip.xy/clip.w+2.*planetRadius/extent*(globeNormal.xy*(1.+h)-raw.xy);
    gl_Position=vec4(projection*clip.w,clip.zw);
}
)";
}
