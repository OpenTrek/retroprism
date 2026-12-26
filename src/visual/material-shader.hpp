#pragma once
namespace retro::gl {
constexpr char materialFragment[]=R"(
uniform sampler2D hdColor,hdNormal,hdSurface,hdEmission;
uniform int hdMask;
uniform vec4 shipLights;
vec3 safeUnit(vec3 a){return a*inversesqrt(max(dot(a,a),1e-20));}

// umk3-3d skinshader: derive tangent and bitangent from UV and position
// gradients. PNG rows grow down. A degenerate UV keeps the geometric normal.
vec3 mapNormal(vec3 n,vec3 dx,vec3 dy,vec3 sampleN){
    vec2 a=dFdx(coord),b=dFdy(coord);
    float det=a.x*b.y-a.y*b.x;
    vec3 t=dx*b.y-dy*a.y;
    vec3 bt=dy*a.x-dx*b.x;
    if(abs(det)<1e-12||dot(t,t)<1e-20||dot(bt,bt)<1e-20)return n;
    mat3 frame=mat3(sign(det)*safeUnit(t),-sign(det)*safeUnit(bt),n);
    return safeUnit(frame*sampleN);
}
vec3 materialLight(vec3 color,vec3 albedo){
    bool painted=(hdMask&512)!=0;
    bool world=(hdMask&128)!=0;
    bool moon=world&&planetKind==3;
    bool earth=world&&planetKind==1;
    vec3 pos=vec3(projection*vec2(1.,.5625)-vec2(0.,.145),-1.)/max(gl_FragCoord.w,1e-8);
    vec3 dx=dFdx(pos),dy=dFdy(pos);
    vec3 v=world?vec3(0,0,1):safeUnit(-pos);
    vec3 n=(hdMask&384)!=0?safeUnit(globeNormal):safeUnit(cross(dx,dy));
    if(!world&&dot(n,v)<0.)n=-n;
    vec3 base=n;
    vec3 sun=world?normalize(vec3(cos(sunAngle),sin(sunAngle),.36)):normalize(vec3(-.55,.7,.75));
    vec4 surface=texture(hdSurface,coord);
    if((hdMask&2)!=0){
        vec3 mapped=texture(hdNormal,coord).xyz*2.-1.;
        mapped.xy*=painted?.64:1.35;
        n=mapNormal(n,dx,dy,mapped);
    }
    if((hdMask&32)!=0){
        // ARM Engine mesh.frag surface gradient, scaled to the projected UV.
        vec3 r1=cross(dy,n),r2=cross(n,dx);
        float det=dot(dx,r1);
        vec3 g=sign(det)*(dFdx(surface.a)*r1+dFdy(surface.a)*r2);
        float scale=(painted?.85:1.9)*min(length(dx),length(dy));
        if(abs(det)>1e-18)n=safeUnit(abs(det)*n-g*scale);
    }
    float area=(hdMask&8)!=0?surface.g:0.;
    if(earth&&area>0.){
        // ps2-native water_uv phases perturb only the normal, keeping coasts fixed.
        vec2 phase=coord*6.2831853*vec2(46.,73.);
        vec2 wave=sin(phase+planetTime*vec2(1.3,-.9));
        n=safeUnit(n+vec3(wave,0.)*.027*area);
    }
    float day=world?smoothstep(-.27,.48,dot(base,sun)):1.;
    float nl=max(dot(n,sun),0.),nv=max(dot(n,v),.001);
    color*=clamp(1.+1.24*(nl-max(dot(base,sun),0.)),.52,1.48);
    if((hdMask&12)!=0){
        // ps2-native GGX visibility with a per-pixel roughness map.
        vec3 h=safeUnit(v+sun);
        float rough=(hdMask&4)!=0?clamp(surface.r,.21,.96):.47;
        if(painted){
            area*=.42;
            rough=max(.51,rough);
        }
        float a2=rough*rough*rough*rough,nh=clamp(dot(n,h),0.,1.);
        float denom=nh*nh*(a2-1.)+1.;
        float dist=a2/(3.141593*denom*denom);
        float vis=.5/max(nl*sqrt(nv*nv*(1.-a2)+a2)+nv*sqrt(nl*nl*(1.-a2)+a2),.001);
        vec3 f0=earth?vec3(.025):mix(vec3(.04),albedo*.76,area);
        vec3 fresnel=f0+(1.-f0)*pow(clamp(1.-dot(h,v),0.,1.),5.);
        color+=min(vec3(.62),fresnel*dist*vis*nl*(earth?.24+area:.56));
        vec3 reflected=reflect(-v,n);
        float band=pow(max(0.,1.-abs(reflected.y-.13)),5.);
        vec3 sky=mix(vec3(.08,.11,.22),vec3(.41,.64,.93),band);
        if(moon)sky=mix(vec3(.24,.09,.045),vec3(.93,.61,.33),band);
        float rim=pow(clamp(1.-nv,0.,1.),3.);
        color+=sky*area*(.15+.69*rim)*(1.-rough)*day;
    }
    if((hdMask&16)!=0)color*=surface.b;
    if((hdMask&64)!=0){
        // ARM planetShade night lights use a UV-anchored emission map.
        vec3 glow;
        if((hdMask&1024)!=0){
            // The dedicated lighting pass replaces only enabled channels.
            // Never add their static glow again under the animated light.
            vec3 lamps=texture(hdEmission,coord,.5).rgb*(1.-sign(shipLights.xyz));
            vec3 drive=vec3(.055,.37,.78);
            if((hdMask&2048)!=0)drive=vec3(.78,.46,.09);
            if((hdMask&4096)!=0)drive=vec3(.59,.24,.80);
            glow=lamps.r*vec3(.74,.05,.025)+lamps.g*drive+lamps.b*vec3(.40,.34,.23);
        }else glow=texture(hdEmission,coord).rgb*(earth?2.8*(1.-day):moon?1.6-1.32*day:.87);
        emission=vec4(glow,1.);
        color+=glow;
    }
    return color;
}
)";
}
