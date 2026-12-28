#pragma once

namespace retro::gl {
// Rebuild small additive sprites at output resolution. The source texture
// still decides the shape, color and timing of every animation frame.
constexpr auto spriteFragment=R"GLSL(
uniform int spriteMode;
uniform float spriteTime;
// Keyed texels can hold any color, so filter with alpha already applied.
vec3 spriteFilter(vec2 uv,bool sharp){
    vec2 size=vec2(textureSize(image,0)),p=uv*size-.5,f=fract(p),b=floor(p);
    vec2 f2=f*f,f3=f2*f;
    vec2 w[4];
    if(sharp){
        w[0]=-.5*f+f2-.5*f3;w[1]=1.-2.5*f2+1.5*f3;
        w[2]=.5*f+2.*f2-1.5*f3;w[3]=-.5*f2+.5*f3;
    }else{
        w[0]=(1.-3.*f+3.*f2-f3)/6.;w[1]=(4.-6.*f2+3.*f3)/6.;
        w[2]=(1.+3.*f+3.*f2-3.*f3)/6.;w[3]=f3/6.;
    }
    vec3 sum=vec3(0.);
    for(int j=0;j<4;++j)for(int i=0;i<4;++i){
        vec4 c=textureLod(image,(b+vec2(i,j)-.5)/size,0.);
        sum+=w[i].x*w[j].y*c.rgb*c.a;
    }
    return max(sum,vec3(0.));
}
float peak(vec3 c){return max(c.r,max(c.g,c.b));}
vec3 combatSprite(){
    vec2 size=vec2(textureSize(image,0)),p=coord*size;
    // Source texels per output pixel. Added detail fades out with distance.
    float footprint=max(length(dFdx(p)),length(dFdy(p)));
    float fine=1.-smoothstep(.22,.8,footprint);
    vec3 soft=spriteFilter(coord,false);
    if(spriteMode==1){ // Explosions: turbulent fire inside the filmed shape.
        float z=spriteTime*.5;
        vec2 warp=vec2(noise3(vec3(p*.42,z)),noise3(vec3(p*.42+31.,z)))-.5;
        warp+=.45*(vec2(noise3(vec3(p*1.05,z+9.)),noise3(vec3(p*1.05+57.,z)))-.5);
        vec2 uv=coord+warp*1.15*fine/size;
        vec3 c=mix(spriteFilter(uv,false),spriteFilter(uv,true),.75);
        c+=.45*fine*(c-soft);
        // Billows follow the warped flow, so they have no grid direction.
        vec2 q=p+warp*2.5;
        float detail=.5*noise3(vec3(q*.21,z+3.))+.3*noise3(vec3(q*.47,z*1.5+5.))
                    +.2*noise3(vec3(q*1.05,z*2.+8.))-.5;
        float level=peak(soft);
        float inside=smoothstep(.03,.3,level)*(1.-.5*smoothstep(.75,1.,level));
        return max(c*(1.+fine*inside*detail),0.);
    }
    if(spriteMode==2){ // Plasma leaks: wisps that drift with each particle.
        float z=spriteTime*.9+gl_FragCoord.x*.006+gl_FragCoord.y*.004;
        vec2 q=coord*3.4+vec2(noise3(vec3(coord*4.,z)),noise3(vec3(coord*4.+19.,z)))*1.1;
        float n=.6*noise3(vec3(q,z))+.4*(1.-abs(2.*noise3(vec3(q*2.3,z+7.))-1.));
        return soft*mix(1.,.35+1.25*n,fine);
    }
    if(spriteMode==6){ // Shockwaves: round sparks where each bright texel was.
        vec2 f=fract(p),b=floor(p);
        vec3 sparks=vec3(0.);
        for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i){
            vec2 cell=b+vec2(i,j);
            vec3 c=textureLod(image,(cell+.5)/size,0.).rgb;
            // Each spark sits off the grid and shimmers at its own pace.
            float seed=fract(sin(dot(mod(cell,size),vec2(12.99,78.23)))*43758.5);
            vec2 d=f-vec2(i,j)-.5-.34*(vec2(seed,fract(seed*17.3))-.5);
            float shimmer=.82+.36*sin(spriteTime*(5.+7.*seed)+seed*40.);
            sparks+=c*shimmer*exp(-dot(d,d)*(5.+9.*seed));
        }
        return mix(soft,sparks*1.75+soft*.2,fine);
    }
    vec3 crisp=spriteFilter(coord,true);
    if(spriteMode==4){ // Discharges: a thin bright arc over its halo.
        float core=smoothstep(.3,.85,peak(crisp));
        return mix(crisp,soft*.6+crisp*(.15+.75*core),fine);
    }
    if(spriteMode==5){ // Beams: energy running along a tiled strip.
        float flow=noise3(vec3(p.x*.55-spriteTime*9.,p.y*1.1,spriteTime*2.));
        float spark=noise3(vec3(p.x*1.4-spriteTime*15.,p.y*2.3,spriteTime*3.));
        return mix(soft,crisp,.45)*(1.+fine*(.5*(flow-.5)+.35*(spark-.5)));
    }
    return mix(soft,crisp,.55);
}
)GLSL";
}
