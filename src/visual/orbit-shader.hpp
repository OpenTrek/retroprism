#pragma once
namespace retro::gl {
// GLSL adaptations from fable-space-program/src/render. Radii and optical
// depths are in globe units because Dominion Wars submits projected meshes.
constexpr char orbitFragment[]=R"(
uniform int orbitMask;
uniform sampler3D weather;
uniform vec2 planetRadius;
const vec3 lumaWeights=vec3(.2126,.7152,.0722);

// terrain/shaders/lighting.ts: Hapke single and multiple scattering.
vec3 regolith(vec3 albedo,float mu0,float mu,float phase){
    float B=1.1/(1.+tan(phase*.5)/.095);
    float c=cos(phase);
    float P=1.+.36*c+.18*(1.5*c*c-.5);
    vec3 w=clamp(albedo*.85,.001,.95),gam=sqrt(1.-w);
    vec3 H0=(1.+2.*mu0)/(1.+2.*mu0*gam),H=(1.+2.*mu)/(1.+2.*mu*gam);
    return w/(4.*3.141593)*(mu0/(mu0+mu))*((1.+B)*P+H0*H-1.);
}
// ocean/shaders/waterBrdf.ts: Cox-Munk slope variance and dielectric Fresnel.
float seaRadiance(vec3 n,vec3 sun){
    vec3 h=normalize(sun+vec3(0,0,1));
    float m2=.003+.00512*6.;
    float nh=max(dot(n,h),.01),cos2=nh*nh;
    float d=exp((cos2-1.)/(cos2*m2))/(3.141593*m2*cos2*cos2);
    float f=.02+.98*pow(1.-h.z,5.);
    return min(.95,7.*f*d/(4.*max(n.z,.08)))*smoothstep(0.,.13,dot(n,sun));
}
// atmosphere/shaders/model.ts: Rayleigh, Cornette-Shanks, triangular ozone
// and Hillaire's segment integral. Integrate from the shell toward the surface.
vec3 scatterAir(vec3 base,vec3 n,vec3 sun,bool moon,float light){
    float c=sun.z,g=moon?.53:.76,g2=g*g;
    float pr=.0596831037*(1.+c*c);
    float pm=.1193662073*(1.-g2)*(1.+c*c)/((2.+g2)*pow(max(1.+g2-2.*g*c,.0001),1.5));
    float z=max(n.z,0.),dt=(sqrt(z*z+.11725)-z)/6.;
    vec3 trans=vec3(1),radiance=vec3(0);
    for(int i=0;i<6;i++){
        vec3 p=n+vec3(0,0,(5.5-float(i))*dt);
        float h=max(0.,length(p)-1.);
        vec3 r=(moon?vec3(6.,2.8,1.3):vec3(3.,7.,16.))*exp(-h/.013);
        float m=(moon?8.:4.)*exp(-h/.005);
        float ozone=moon?0.:max(0.,1.-abs(h-.025)/.015);
        vec3 ext=r+1.2*m+ozone*vec3(.65,1.6,.1);
        vec3 x=ext*dt,t=exp(-x);
        vec3 segment=mix((1.-t)/max(ext,vec3(1e-10)),dt*(1.-.5*x+x*x/6.),lessThan(x,vec3(.01)));
        float mu=dot(normalize(p),sun);
        vec3 illum=mix(vec3(1.,.39,.15),vec3(1.),smoothstep(-.12,.18,mu))*smoothstep(-.28,.15,mu);
        radiance+=trans*segment*(r*pr+m*pm)*illum;
        trans*=t;
    }
    return base*trans+light*12.*radiance;
}
// core/post/tonemap.ts: minimal AgX fit with Fable's punchy look.
vec3 agx(vec3 rgb){
    mat3 inset=mat3(.842479,.042328,.042376,.078434,.878469,.078434,.079224,.079166,.879143);
    mat3 outset=mat3(1.196879,-.052897,-.052972,-.098021,1.151903,-.098043,-.099030,-.098961,1.151074);
    vec3 x=clamp((log2(max(inset*rgb,vec3(1e-10)))+12.47393)/16.5,0.,1.);
    vec3 x2=x*x,x4=x2*x2;
    vec3 v=15.5*x4*x2-40.14*x4*x+31.96*x4-6.868*x2*x+.4298*x2+.1191*x-.00232;
    v=pow(max(v,vec3(0)),vec3(1.12));
    v=mix(vec3(dot(v,lumaWeights)),v,1.15);
    return pow(max(outset*pow(max(v,vec3(0)),vec3(2.2)),vec3(0)),vec3(1./2.2));
}
float heightAt(vec2 uv){
    if((hdMask&32)!=0)return textureLod(hdSurface,uv,0.).a;
    if((hdMask&1)!=0)return dot(textureLod(hdColor,uv,0.).rgb,lumaWeights);
    return dot(textureLod(image,uv,0.).rgb,lumaWeights);
}
float cloudDensity(vec3 p,float lod){
    vec4 field=textureLod(weather,p,lod);
    return smoothstep(.49,.79,field.r+.18*(field.b-.5));
}
vec3 orbitalLight(vec3 color,vec3 albedo){
    if(planetMask==128&&(orbitMask&2)==0)return color;
    bool moon=planetKind==3;
    vec3 n=safeUnit(globeNormal);
    vec3 sun=normalize(vec3(cos(sunAngle),sin(sunAngle),.36));
    float mu=dot(n,sun),day=smoothstep(-.16,.32,mu);
    vec3 warm=moon?vec3(1.,.57,.32):vec3(.55,.78,1.);
    float visibility=1.;
    if((orbitMask&64)!=0){
        // A moving synthetic occluder, projected perpendicular to sunlight.
        vec3 axis=vec3(-sun.y,sun.x,0.);
        vec3 delta=n-vec3(-.24,.24,.81)-axis*(1.45*sin(planetTime*.19));
        float distanceToAxis=length(delta-sun*dot(delta,sun));
        visibility=.30+.70*smoothstep(.12,.29,distanceToAxis);
    }
    if(planetMask==128)return warm*(.08+.92*day)*visibility*.37*pow(smoothstep(0.,.29,-n.z),2.);
    vec3 glow=emission.rgb;
    color=max(color-glow,vec3(0));
    if((orbitMask&1)!=0){
        if(moon){
            vec3 direct=regolith(albedo,max(0.,mu),max(.001,n.z),acos(sun.z));
            color=.32*color+direct*6.8;
        }else{
            float water=(hdMask&8)!=0?texture(hdSurface,coord).g:
                smoothstep(.015,.16,albedo.b-albedo.r)*(1.-smoothstep(.53,.88,albedo.g));
            color+=water*vec3(.92,.965,1.)*(seaRadiance(n,sun)+.14*day*pow(max(1.-n.z,0.),3.));
        }
    }
    if((orbitMask&8)!=0){
        // Short horizon trace in the original UV chart toward the projected sun.
        vec2 stepUV=(dFdx(coord)*sun.x+dFdy(coord)*sun.y)*max(1.,planetRadius.y*.006);
        float height=heightAt(coord),obstruction=0.;
        for(int i=1;i<=7;i++){
            float slope=(heightAt(coord+float(i)*stepUV)-height)/float(i);
            obstruction=max(obstruction,slope);
        }
        color*=1.-.62*day*smoothstep(.002,.095,obstruction-.035*max(mu,0.));
    }
    vec3 local=sphereUV(coord);
    vec3 drift=vec3(.008,0,.002)*planetTime;
    vec3 p=local*1.2+drift;
    float lod=max(0.,log2(max(.001,length(fwidth(p))*float(textureSize(weather,0).x)*.5)));
    vec3 dx=dFdx(local),dy=dFdy(local);
    vec3 towardSun=safeUnit(dx*sun.x+dy*sun.y);
    vec3 towardEye=safeUnit(-dx*n.x-dy*n.y+local*max(.0001,length(dx)*n.z));
    if((orbitMask&16)!=0)color*=1.-.42*day*cloudDensity(p+towardSun*.049,lod);
    color*=visibility;
    if((orbitMask&32)!=0){
        float fill=max(0.,dot(n,normalize(vec3(-sun.xy,.4))));
        color+=warm*(.08+albedo*.32)*fill;
    }
    if((orbitMask&4)!=0){
        float trans=1.,scatter=0.;
        for(int i=0;i<8;i++){
            vec3 pos=p+towardEye*(.08-.01*float(i));
            float opacity=1.-exp(-(moon?.064:.14)*cloudDensity(pos,lod));
            float light=exp(-.87*cloudDensity(pos+towardSun*.033,lod));
            scatter+=trans*opacity*light;
            trans*=1.-opacity;
        }
        color=color*trans+(moon?warm:vec3(.97,.99,1.))*scatter*(.15+day*visibility);
        glow*=trans;
    }
    if((orbitMask&256)!=0){
        vec4 wisps=textureLod(weather,local*vec3(1.1,2.8,1.1)-drift*1.8,lod);
        float opacity=(moon?.12:.25)*smoothstep(.48,.78,wisps.g+.34*(wisps.a-.5));
        color=mix(color,(moon?warm:vec3(.9,.96,1.))*(.12+.85*visibility*day),opacity);
        glow*=1.-opacity;
    }
    color+=glow;
    if((orbitMask&2)!=0)color=scatterAir(color,n,sun,moon,visibility);
    if((orbitMask&128)!=0){
        // Meter the albedo at a fixed footprint, independent of screen coverage.
        vec3 avg=vec3(0.);
        if((hdMask&1)!=0)avg=textureLod(hdColor,vec2(.5),14.).rgb;
        else{
            // Base textures can be nearest-only and have no mip chain.
            for(int i=0;i<4;i++)for(int j=0;j<4;j++)
                avg+=textureLod(image,(vec2(i,j)+.5)*.25,0.).rgb/16.;
        }
        float exposure=clamp(.18/max(dot(avg*avg,lumaWeights),.02),.65,3.);
        color=agx(color*color*exposure);
    }
    return color;
}
)";
}
