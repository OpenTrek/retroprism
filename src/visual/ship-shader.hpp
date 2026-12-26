#pragma once
namespace retro::gl {
// The Sabre atlas repeats across mirrored parts. Classify the original color
// even when hdColor supplies a different diffuse map. No extra texture pack.
constexpr char shipFragment[]=R"(
uniform int shipStyle;
uniform sampler2D shipLamps;
uniform float shipTime;
layout(location=2) out vec4 selectedLight;

void lightShip(){
    vec2 uv=fract(coord)*256.;
    vec3 src=texture(image,coord).rgb;
    float red=smoothstep(.12,.53,src.r-max(src.g,src.b))*
        float(uv.x<30.&&uv.y>224.);
    float blue=smoothstep(.10,.46,src.b-src.r)*
        float(uv.x>51.&&uv.x<172.&&uv.y>213.&&uv.y<227.);
    float gold=smoothstep(.49,.78,dot(src,vec3(.2126,.7152,.0722)))*
        smoothstep(.02,.12,src.r-src.b)*float(uv.y<204.);
    // Preserve sub-texel windows in the HD material at grazing angles.
    if((hdMask&64)!=0&&uv.y<204.)
        gold=max(gold,min(emission.g*1.4,emission.b*2.5));
    if(shipStyle!=55){
        vec3 mask=texture(shipLamps,coord).rgb;
        red=mask.r;blue=mask.g;gold=mask.b;
    }
    vec3 weights=vec3(red,blue,gold);
    vec3 activeLights=sign(shipLights.xyz);
    vec3 enabled=weights*activeLights;
    vec3 energy=weights*shipLights.xyz;
    vec3 base=result.rgb;
    // Re-shade only the emitters, including their old baked-in highlights.
    // The remaining hull still gets its usual normal, metal and AO response.
    vec3 radiance=vec3(0);
    if(red>0.){
        // Elliptical plasma core along the slanted collector UV island.
        vec2 d=uv-vec2(13.,237.);
        vec2 p=vec2(dot(d,vec2(.78,.626)),dot(d,vec2(-.626,.78)))/vec2(13.,5.2);
        float r2=dot(p,p);
        float swirl=sin(12.*r2-shipTime*2.1+3.*sin(p.y*4.+p.x*2.+shipTime*.8));
        float core=exp(-1.65*r2)*(.91+.09*swirl);
        float lens=exp(-28.*dot(p-vec2(-.28,.31),p-vec2(-.28,.31)));
        vec3 color=vec3(.32,.002,.022)+vec3(.73,.054,.12)*exp(-.68*r2)
                  +vec3(.46,.42,.28)*core+vec3(.72,.86,.92)*lens;
        if(shipStyle!=55){
            float flare=.91+.09*sin(shipTime*2.4+uv.x*.42+sin(uv.y*.93));
            color=mix(vec3(1.16,.07,.045),vec3(1.55,.65,.24),src.g)*flare;
        }
        radiance+=color*energy.r;
    }
    float footprint=fwidth(coord.x)*256.;
    if(blue>0.){
        float t=(uv.x-54.)/114.;
        float center=218.6+1.65*smoothstep(70.,82.,uv.x)-1.45*smoothstep(118.,157.,uv.x);
        float y=(uv.y-center)/3.1;
        float wave=.9+.1*sin(t*32.-shipTime*3.4+sin(t*11.+shipTime));
        float core=exp(-2.5*y*y)*wave;
        float grid=.87+.13*cos(uv.x*2.8)*(1.-smoothstep(.15,1.,footprint));
        vec3 color=vec3(.018,.17,.61)+vec3(.06,.57,.56)*exp(-.56*y*y)
                  +vec3(.48,.37,.28)*core;
        if(shipStyle!=55){
            float axis=shipStyle==34?uv.y:uv.x;
            float pulse=.89+.11*sin(axis*.31-shipTime*3.4);
            color=vec3(.14,.78,1.4);
            if(shipStyle==39||shipStyle==40)color=vec3(1.38,.83,.17);
            if(shipStyle==44||shipStyle==45||shipStyle==49)color=vec3(1.11,.48,1.52);
            color*=pulse;
        }
        radiance+=energy.g*color*grid;
    }
    if(gold>0.){
        // Fixed temperature per group of windows. Avoid temporal sparkle.
        float zone=hash3(vec3(floor(uv/vec2(10.,8.)),4.));
        vec3 lamp=mix(vec3(1.,.80,.52),vec3(.62,.85,1.),smoothstep(.38,.74,zone));
        radiance+=energy.b*lamp*(.88+.46*zone);
    }
    float coverage=min(1.,enabled.r+enabled.g+enabled.b);
    result.rgb=base*(1.-coverage)+radiance;
    emission.rgb*=1.-coverage;
    if(shipLights.a>0.){
        // Bloom on its own uses the stock colors. Otherwise only the enabled
        // emitter classes feed the dedicated floating point attachment.
        vec3 halo=radiance;
        if(!any(greaterThan(activeLights,vec3(0))))
            halo=red*vec3(1.,.045,.08)+blue*vec3(.06,.64,1.)+gold*vec3(1.,.84,.60);
        selectedLight=vec4(halo*shipLights.a,1.);
    }else emission.rgb+=radiance;
}
)";
}
