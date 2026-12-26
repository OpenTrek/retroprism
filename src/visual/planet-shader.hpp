#pragma once
namespace retro::gl {
// View normals come from the original sphere before displacement. Use a
// periodic UV domain so moving clouds and surface noise follow the model.
constexpr char planetFragment[]=R"(
in vec3 globeNormal;
uniform int planetMask, planetKind;
uniform float sunAngle, planetTime;
float hash3(vec3 p){
    p=fract(p*vec3(.1031,.1099,.1371));
    p+=dot(p,p.zxy+31.17);
    return fract((p.x+p.y)*p.z);
}
float noise3(vec3 p){
    vec3 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    vec3 e=vec3(1,0,0);
    return mix(mix(mix(hash3(i),hash3(i+e),f.x),
                   mix(hash3(i+e.yxz),hash3(i+e+e.yxz),f.x),f.y),
               mix(mix(hash3(i+e.zyx),hash3(i+e+e.zyx),f.x),
                   mix(hash3(i+e.yxz+e.zyx),hash3(i+1.),f.x),f.y),f.z);
}
vec3 sphereUV(vec2 uv){
    float lon=6.283185*uv.x,lat=3.141593*(uv.y+.5);
    return vec3(cos(lon)*cos(lat),sin(lon)*cos(lat),sin(lat));
}
float vapor(vec3 p){
    float density=noise3(p)+.42*noise3(p*2.63)+.18*noise3(p*6.1);
    return smoothstep(.85,1.32,density);
}
// Adapt the ps2-native GGX visibility term to dielectric water.
float glint(vec3 n,vec3 sun){
    vec3 halfDir=normalize(sun+vec3(0,0,1));
    float nl=max(dot(n,sun),0.),nv=max(n.z,.001);
    float nh=max(dot(n,halfDir),0.);
    float a2=.012;
    float denom=nh*nh*(a2-1.)+1.;
    float distribution=a2/(3.14159*denom*denom);
    float visibility=.5/max(nl*sqrt(nv*nv*(1.-a2)+a2)+nv*sqrt(nl*nl*(1.-a2)+a2),.001);
    float fresnel=.02+.98*pow(1.-halfDir.z,5.);
    return min(.85,3.4*fresnel*distribution*visibility*nl);
}
vec3 shadeGlobe(vec3 color,vec3 texel){
    vec3 n=normalize(globeNormal);
    vec3 sun=normalize(vec3(cos(sunAngle),sin(sunAngle),.36));
    // ARM Engine planetShade uses incidence to soften the terminator.
    float mu=dot(n,sun),day=smoothstep(-.27,.48,mu);
    float rim=1.-clamp(n.z,0.,1.);
    vec3 air=planetKind==2?vec3(1.,.56,.28):planetKind==1?vec3(.16,.56,1.):vec3(.42,.66,1.);
    if((planetMask&128)!=0){
        // Only the far half of the shell belongs behind the solid surface.
        // The depth buffer masks the interior, even on a displaced mesh.
        if(n.z>0.)discard;
        float path=smoothstep(.0,.265,-n.z);
        return air*(.14+.86*day)*path*path*.45;
    }
    vec3 local=sphereUV(coord);
    if((planetMask&1)!=0){
        float key=.13+.61*day+.37*max(mu,0.);
        float bounce=max(0.,dot(n,vec3(.62,-.55,.18)));
        color=mix(color,texel,.45)*key+texel*vec3(.045,.09,.17)*bounce;
    }
    if((planetMask&32)!=0){
        float scale=length(fwidth(local));
        float grit=noise3(local*73.)-.5;
        float grain=noise3(local*210.)-.5;
        color*=1.+(.37*grit+.25*grain*(1.-smoothstep(.002,.012,scale)))*(1.-smoothstep(.009,.05,scale));
    }
    if((planetMask&16)!=0){
        float h=dot(texel,vec3(.2126,.7152,.0722));
        vec2 slope=vec2(dFdx(h),dFdy(h));
        color*=1.+clamp(dot(slope,sun.xy)*1.5,-.22,.22);
    }
    if((planetMask&8)!=0){
        float water=smoothstep(.015,.19,texel.b-texel.r)*(1.-smoothstep(.52,.88,texel.g));
        float highlight=glint(n,sun);
        color+=vec3(.83,.93,1.)*water*day*(highlight+.105*rim*rim);
    }
    if((planetMask&4)!=0){
        // Integrate a short column through a drifting density field. Sample
        // along the projected light direction for the shadow on the ground.
        vec3 p=local*5.8+vec3(planetTime*.075,0.,planetTime*.019);
        vec3 delta=normalize(local+vec3(.3,-.15,.1))*.09;
        float transmission=1.;
        float shadow=vapor(p+sun*.31);
        for(int i=0;i<6;i++){
            transmission*=exp(-vapor(p+delta*float(i))*.36);
        }
        color*=1.-.32*shadow;
        float cloudLight=(planetMask&1)!=0?.08+.92*day:.72+.28*day;
        color=mix(color,vec3(.86,.925,1.)*cloudLight*(1.-.2*shadow),1.-transmission);
    }
    if((planetMask&2)!=0){
        float twilight=exp(-abs(mu)*9.);
        float scatter=pow(rim,2.7);
        color=color*(1.-.32*scatter)+air*scatter*(.16+.78*day)
             +vec3(1.,.34,.09)*twilight*(.055+.22*rim);
    }
    return color;
}
)";
}
