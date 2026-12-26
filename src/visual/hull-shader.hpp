#pragma once
namespace retro::gl {
constexpr char hullVertex[]=R"(
layout(location=4) in vec3 faceNormal;
layout(location=5) in vec4 transport;
layout(location=6) in vec3 lamps;
layout(location=7) in vec3 originalNormal;
uniform vec4 hullRows[4];
uniform vec2 hullCenter;
uniform vec3 hullTint;
uniform int hullMode;
uniform vec3 hullFactors;
out vec4 reflected;
out vec3 incident;
out float smoothing;

void placeHull(){
    float w=dot(hullRows[3],p);
    vec2 screen=hullCenter+vec2(dot(hullRows[0],p),-dot(hullRows[1],p))/w;
    projection=screen/extent*vec2(2.,-2.)+vec2(-1.,1.);
    float depth=dot(hullRows[2],p);
    if(hullMode==1)depth*=w;
    gl_Position=vec4(projection*w,2.*depth-w,w);
    coord=uv;
    mat3 view=transpose(mat3(normalize(hullRows[0].xyz),normalize(hullRows[1].xyz),
                             -normalize(hullRows[3].xyz)));
    vec3 key=normalize(vec3(-.54,.54,.65));
    float baked=hullMode==1?.44+.56*max(0.,dot(view*originalNormal,key)):1.;
    tint=vec4(hullTint*baked,1.);
    vec3 original=hullMode==1?originalNormal:faceNormal;
    globeNormal=view*mix(original,packedNormal,clamp(hullFactors.x,0.,1.));
    smoothing=dot(view*faceNormal,key);
    reflected=vec4(view*transport.xyz,transport.w);
    incident=lamps;
}
)";
constexpr char hullFragment[]=R"(
uniform vec3 hullTint;
uniform int hullMode;
uniform vec3 hullFactors;
in vec4 reflected;
in vec3 incident;
in float smoothing;
void shadeHull(vec3 albedo){
    vec3 n=safeUnit(globeNormal);
    vec3 key=normalize(vec3(-.54,.54,.65));
    float nl=dot(n,key);
    float curve=clamp(nl-smoothing,-.42,.42);
    float edge=pow(1.-clamp(abs(n.z),0.,1.),3.);
    vec3 base=max(result.rgb-emission.rgb,vec3(0));
    // Keep the ship's mission tint and let smooth normals modulate the key.
    base*=clamp(1.+hullFactors.x*(.26*curve+.43*nl-.38),.28,1.22);
    base+=hullFactors.x*(.032*edge+.10*pow(max(dot(n,normalize(key+vec3(0,0,1))),0.),32.))
        *vec3(.68,.83,1.);
    float cover=reflected.a;
    float secondary=max(0.,dot(reflected.xyz,key));
    vec3 sky=mix(vec3(.17,.24,.42),vec3(.54,.73,.94),.5+.5*n.y);
    vec3 fill=(.085+.185*max(-nl,0.))*sky*(1.-cover);
    vec3 scatter=(.43*secondary+.08*cover)*mix(vec3(1.),hullTint,.54);
    base*=1.-min(.74,hullFactors.y*cover*1.36);
    base+=hullFactors.y*(fill+scatter)*albedo;
    // Low spill from the stock luminous paint remains when the dedicated
    // emitters are off. Enabled emitters follow their individual intensities.
    vec3 power=mix(vec3(.42,.52,.48),shipLights.xyz,greaterThan(shipLights.xyz,vec3(0)));
    vec3 flux=power*(1.-exp(-incident*vec3(2.55,1.95,3.65)));
    vec3 spill=flux.x*vec3(.55,.035,.06)+flux.y*vec3(.018,.24,.53)
              +flux.z*vec3(.29,.235,.16);
    base+=hullFactors.z*spill*(.21+.78*albedo)*(1.-.55*cover);
    result.rgb=base+emission.rgb;
}
)";
}
