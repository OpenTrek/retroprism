#include "gl.hpp"
#include "orbit-shader.hpp"
#include "orbit-gpu.hpp"
#include <initializer_list>
#include <utility>
#include "planet-shader.hpp"
#include "material-shader.hpp"
#include "ship-shader.hpp"
#include "damage-shader.hpp"
#include "hull-shader.hpp"
#include "sprite-shader.hpp"
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#include <stdexcept>
#include <algorithm>
#include <vector>

namespace retro::gl {
Context::Context(SDL_Window *win, int ceiling, bool compatibility) : window(win) {
    if (!win) throw std::runtime_error(SDL_GetError());
    int major = 2, minor = 1, profile = 0;
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &major);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &minor);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &profile);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, compatibility ? SDL_GL_CONTEXT_PROFILE_COMPATIBILITY : SDL_GL_CONTEXT_PROFILE_CORE);
    for (int v : {46, 45, 43, 41, 33}) {
        if (v > ceiling) continue;
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, v / 10);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, v % 10);
        handle = SDL_GL_CreateContext(win);
        if (handle) {
            int a = 0, b = 0;
            glGetIntegerv(GL_MAJOR_VERSION, &a);
            glGetIntegerv(GL_MINOR_VERSION, &b);
            version = std::min(ceiling, a * 10 + b);
            if (version >= 33) break;
            SDL_GL_DeleteContext(handle);
            handle = nullptr;
        }
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, major);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, profile);
    if (!handle) throw std::runtime_error(std::string("OpenGL 3.3+: ") + SDL_GetError());
    device = reinterpret_cast<const char *>(glGetString(GL_RENDERER));
}
Context::~Context() { SDL_GL_DeleteContext(handle); }
void Context::activate() {
    if (SDL_GL_MakeCurrent(window, handle)) throw std::runtime_error(SDL_GetError());
}
static GLuint linkStages(int version,std::initializer_list<std::pair<GLenum,const char*>> stages){
    const char *prefix = version >= 46 ? "#version 460 core\n" : "#version 330 core\n";
    GLuint p = glCreateProgram();
    char log[2048]{};
    GLint ok;
    for (auto [type,source] : stages) {
        GLuint shader = glCreateShader(type);
        const char *src[] = {prefix, source};
        glShaderSource(shader, 2, src, nullptr);
        glCompileShader(shader);
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        glAttachShader(p, shader);
        glDeleteShader(shader);
        if (!ok) { glDeleteProgram(p); throw std::runtime_error(log); }
    }
    glLinkProgram(p);
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        glDeleteProgram(p);
        throw std::runtime_error(log);
    }
    return p;
}
unsigned Context::program(const char *vert,const char *frag) const {
    return linkStages(version,{{GL_VERTEX_SHADER,vert},{GL_FRAGMENT_SHADER,frag}});
}
// This pass runs once per volume, with the canvas VAO already bound.
static void fillWeather(int version,bool compute,unsigned texture){
    const int size=compute?96:48;
    glBindTexture(GL_TEXTURE_3D,texture);
    if(compute)glTexStorage3D(GL_TEXTURE_3D,7,GL_RGBA8,size,size,size);
    else glTexImage3D(GL_TEXTURE_3D,0,GL_RGBA8,size,size,size,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    GLint oldProgram;
    glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);
    std::string source=std::string(noiseSource)+(compute?generateVolume:generateSlice);
    if(compute){
        GLuint program=linkStages(version,{{GL_COMPUTE_SHADER,source.c_str()}});
        glUseProgram(program);
        glBindImageTexture(0,texture,0,GL_TRUE,0,GL_WRITE_ONLY,GL_RGBA8);
        glDispatchCompute(size/4,size/4,size/4);
        glMemoryBarrier(GL_TEXTURE_UPDATE_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT);
        glBindImageTexture(0,0,0,GL_TRUE,0,GL_WRITE_ONLY,GL_RGBA8);
        glDeleteProgram(program);
    }else{
        const char *triangle=R"(
            void main(){
                vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
                gl_Position=vec4(p*2.-1.,0.,1.);
            })";
        GLuint program=linkStages(version,{{GL_VERTEX_SHADER,triangle},{GL_FRAGMENT_SHADER,source.c_str()}});
        GLint previous,viewport[4],polygon[2];
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&previous);
        glGetIntegerv(GL_VIEWPORT,viewport);
        glGetIntegerv(GL_POLYGON_MODE,polygon);
        bool scissor=glIsEnabled(GL_SCISSOR_TEST),blend=glIsEnabled(GL_BLEND);
        bool depth=glIsEnabled(GL_DEPTH_TEST),cull=glIsEnabled(GL_CULL_FACE);
        glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        GLuint fbo;
        glGenFramebuffers(1,&fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,fbo);
        glViewport(0,0,size,size);
        glUseProgram(program);
        int layer=glGetUniformLocation(program,"layer");
        for(int z=0;z<size;z++){
            glFramebufferTextureLayer(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,texture,0,z);
            glUniform1f(layer,z);
            glDrawArrays(GL_TRIANGLES,0,3);
        }
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,previous);
        glDeleteFramebuffers(1,&fbo);
        glDeleteProgram(program);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        glPolygonMode(GL_FRONT_AND_BACK,polygon[0]);
        if(scissor)glEnable(GL_SCISSOR_TEST);
        if(blend)glEnable(GL_BLEND);
        if(depth)glEnable(GL_DEPTH_TEST);
        if(cull)glEnable(GL_CULL_FACE);
    }
    glUseProgram(oldProgram);
    glGenerateMipmap(GL_TEXTURE_3D);
}
void Context::upload(unsigned buffer, const void *data, size_t bytes) const {
    if (version >= 45) glNamedBufferData(buffer, bytes, data, GL_STREAM_DRAW);
    else {
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glBufferData(GL_ARRAY_BUFFER, bytes, data, GL_STREAM_DRAW);
    }
}
void Context::readBGRA(unsigned char *out, int w, int h) const {
    glReadPixels(0, 0, w, h, GL_BGRA, GL_UNSIGNED_BYTE, out);
    size_t stride = size_t(w) * 4;
    for (int i = 0; i < h / 2; ++i)
        std::swap_ranges(out + i*stride, out + (i+1)*stride, out + (h-i-1)*stride);
}
Canvas::Canvas(Context &context,Mode mode) : ctx(context),patches(mode==Mode::Patches) {
    std::string vertex=std::string(R"(
layout(location=0) in vec4 p;
layout(location=1) in vec4 color;
layout(location=2) in vec2 uv;
layout(location=3) in vec3 packedNormal;
uniform int planetMask;
uniform sampler2D image;
uniform vec2 planetRadius;
out vec3 globeNormal;
uniform vec2 extent;
out vec2 coord;
noperspective out vec2 projection;
noperspective out vec4 tint;
#ifdef MESH_VIEW
noperspective out vec3 barycentric;
#endif
#ifdef DAMAGE_PREVIEW
uniform int impactCount;
uniform vec3 impactFrame;
uniform float combatScale;
uniform mat3 impactBasis;
out vec3 localImpact;
#endif
)")+ (patches?"":hullVertex) + R"(
void main(){
#ifdef MESH_VIEW
    // Both archive parts and refined ranges are unindexed triangle lists.
    barycentric=vec3(0.);
    barycentric[gl_VertexID%3]=1.;
#endif
#ifndef PATCHES
    if(hullMode!=0){placeHull();localImpact=p.xyz*combatScale;return;}
#endif
#ifdef DAMAGE_PREVIEW
    if(impactCount>0&&combatScale>0.){
        vec3 camera=vec3(p.x-400.,223.-p.y,1.)/p.w;
        localImpact=impactBasis*(camera-impactFrame)*combatScale;
    }else if(impactCount>0){
        vec2 delta=(p.xy-impactFrame.xy)*vec2(1.,-1.)/(impactFrame.z*p.w);
        localImpact=vec3(delta,(.5-p.z)*2.5)*impactBasis;
    }
#endif
    vec2 xy = p.xy / extent * vec2(2,-2) + vec2(-1,1);
    globeNormal=(packedNormal*255.-128.)/127.;
    if((planetMask&144)!=0){
        float expansion=.057;
        if((planetMask&128)==0){
            float height=dot(textureLod(image,uv,0.).rgb,vec3(.2126,.7152,.0722));
            expansion=(height-.33)*.030;
        }
        xy+=2.*globeNormal.xy*planetRadius*expansion/extent;
    }
    gl_Position = vec4(xy, 2*p.z-1, 1) / (p.w==0 ? 1 : p.w);
    projection = xy;
    coord = uv;
    tint = color.bgra;
})";
    std::string fragment=std::string(R"(
in vec2 coord;
noperspective in vec2 projection;
noperspective in vec4 tint;
#ifdef MESH_VIEW
noperspective in vec3 barycentric;
uniform bool meshLines;
#endif
uniform sampler2D image;
uniform bool textured;
uniform int effects;
uniform bool additive;
layout(location=0) out vec4 result;
layout(location=1) out vec4 emission;

)")+planetFragment+materialFragment+orbitFragment+shipFragment+(!patches?damageFragment:"")+(patches?"":hullFragment)+spriteFragment+R"(
// Reconstruct view-space triangles from reciprocal W. The old protocol has
// no tangent frame, so derive one per fragment from position and UV gradients.
vec3 surface(vec3 rgb,vec3 albedo){
    vec3 pos=vec3(projection*vec2(1.,.5625)-vec2(0.,.145),-1.)/max(gl_FragCoord.w,1e-8);
    vec3 dx=dFdx(pos),dy=dFdy(pos);
    vec3 n=cross(dx,dy);
    float len=length(n);
    if(!(len>1e-12))return rgb;
    n/=len;
    vec3 v=normalize(-pos);
    if(dot(v,n)<0.)n=-n;
    vec3 l=normalize(vec3(-.55,.7,.75));
    if((effects & 64)!=0){
        vec2 a=dFdx(coord),b=dFdy(coord);
        vec3 u=dy*a.y-dx*b.y,w=dx*b.x-dy*a.x;
        float det=a.y*b.x-a.x*b.y;
        vec2 stepUV=1./vec2(textureSize(image,0));
        vec2 h=vec2(0);
        const vec3 gray=vec3(.2126,.7152,.0722);
        h.x=dot(gray,texture(image,coord+vec2(stepUV.x,0)).rgb-texture(image,coord-vec2(stepUV.x,0)).rgb);
        h.y=dot(gray,texture(image,coord+vec2(0,stepUV.y)).rgb-texture(image,coord-vec2(0,stepUV.y)).rgb);
        if(abs(det)>1e-14 && length(u)>0. && length(w)>0.){
            vec3 bump=normalize(n-.75*sign(det)*(h.x*normalize(u)+h.y*normalize(w)));
            rgb*=1.+.75*(dot(bump,l)-dot(n,l));
            n=bump;
        }
    }
    if((effects & 32)!=0){
        vec3 h=normalize(v+l);
        float nl=max(dot(n,l),0.),nv=max(dot(n,v),.001),nh=max(dot(n,h),0.);
        float rough=.46, a2=pow(rough,4.);
        float d=a2/(3.141593*pow(nh*nh*(a2-1.)+1.,2.));
        float k=pow(rough+1.,2.)/8.;
        float g=nl/(nl*(1.-k)+k)*nv/(nv*(1.-k)+k);
        vec3 f0=mix(vec3(.04),albedo,.64);
        vec3 f=f0+(1.-f0)*pow(clamp(1.-dot(v,h),0.,1.),5.);
        rgb=rgb*(1.-.14*f)+.4*d*g*f/(4.*nv)+.09*f*vec3(.55,.8,1.);
    }
    return rgb;
}
// Catmull-Rom reconstruction for magnification. Blend back to hardware
// trilinear filtering near one texel per pixel to avoid distant shimmer.
vec4 weights(float t){
    return vec4(-.5*t+t*t-.5*t*t*t,1.-2.5*t*t+1.5*t*t*t,
                .5*t+2.*t*t-1.5*t*t*t,-.5*t*t+.5*t*t*t);
}
// Reconstruct keyed sprites in premultiplied space. A transparent
// texel can contain a bright color key, so remove it before interpolation.
vec4 uiTexel(vec2 uv){
    vec4 c=textureLod(image,uv,0.);
    return vec4(c.rgb*c.a,c.a);
}
vec4 uiSample(){
    vec2 size=vec2(textureSize(image,0));
    vec2 p=coord*size-.5, uv=(floor(p)+.5)/size, stepUV=1./size;
    vec4 a=uiTexel(uv), b=uiTexel(uv+vec2(stepUV.x,0));
    vec4 c=uiTexel(uv+vec2(0,stepUV.y)), d=uiTexel(uv+stepUV);
    vec2 f=fract(p);
    // Coverage of an original pixel under the output pixel footprint.
    // Keep one-pixel stems and counters intact at non-integer menu scales.
    // For minified 3x sprites retain the existing edge filter.
    vec2 footprint=fwidth(p);
    vec2 coverage=clamp((f-.5)/max(footprint,vec2(.001))+.5,0.,1.);
    vec2 filtered=mix(f,smoothstep(vec2(.07),vec2(.93),f),.68);
    f=mix(coverage,filtered,smoothstep(vec2(.8),vec2(1.),footprint));
    // Follow the more continuous diagonal on moving slashes and bevels.
    // Keep premultiplied channels together. Flat ramps and checkerboards
    // have equal diagonal contrast, so they retain the four-tap result.
    vec4 ad=a-d, bc=b-c;
    float da=dot(ad,ad),db=dot(bc,bc);
    float bias=(db-da)/(da+db+.016);
    float split=bias>0.?min(f.x,f.y):max(0.,f.x+f.y-1.);
    float k=mix(f.x*f.y,split,.84*abs(bias));
    return a*(1.-f.x-f.y+k)+b*(f.x-k)+c*(f.y-k)+d*k;
}
vec4 sampleColor(){
    if((effects&256)!=0)return uiSample();
    vec4 base=texture(image,coord);
    if((effects&128)==0)return base;
    vec2 size=vec2(textureSize(image,0));
    vec2 p=coord*size-.5;
    float footprint=max(length(dFdx(p)),length(dFdy(p)));
    if(footprint>=1.)return base;
    vec4 x=weights(fract(p.x)),y=weights(fract(p.y)),sum=vec4(0);
    for(int j=0;j<4;++j)for(int i=0;i<4;++i){
        vec2 uv=(floor(p)+vec2(i,j)-.5)/size;
        sum+=x[i]*y[j]*textureLod(image,uv,0.);
    }
    return mix(clamp(sum,0.,1.),base,smoothstep(.5,1.,footprint));
}
uniform int gasMode;
uniform float gasTime;
// The adapter supplies the original gas density as a material. Evaluate
// short, anisotropic noise layers in texture space to preserve parallax.
vec3 shadeGas(vec3 base){
    if(gasMode==5)return base*.25; // foreground wisps over the plasma pass
    vec2 p=coord*vec2(8.,17.);
    float time=gasTime*.055;
    float seed=float(gasMode)*5.;
    float flow=noise3(vec3(p*.68+vec2(time,0.),seed+time*.4));
    vec2 q=p+vec2(.8,-1.35)*(flow-.5);
    float density=0.,transmission=1.;
    float footprint=max(length(dFdx(p)),length(dFdy(p)));
    float fine=1.-smoothstep(.04,.19,footprint);
    for(int i=0;i<4;i++){
        float z=float(i)*.18;
        vec3 pos=vec3(q+vec2(time+z,z*.38),seed+z+time*.31);
        float detail=noise3(pos*2.1);
        float filament=1.-abs(2.*noise3(pos*5.2)-1.);
        float mass=smoothstep(.24,.87,.54*detail+.34*flow+.25*mix(.5,filament,fine));
        float a=mass*.34;
        density+=transmission*a;
        transmission*=1.-a;
    }
    float edge=fine*(1.-smoothstep(.02,.19,abs(flow-.53)));
    float luminous=smoothstep(.15,.92,base.r);
    vec3 color=base*(.54+.93*density+.13*edge);
    vec3 plasma=vec3(1.,.49,.12)*luminous*density*density;
    return color+plasma*(gasMode==3?.67:.35);
}
void main(){
    vec4 t = textured ? sampleColor() : vec4(1);
    if((hdMask&1)!=0&&planetMask!=128)t.rgb=texture(hdColor,coord).rgb;
    if(gasMode!=0)t.rgb=shadeGas(t.rgb);
    if(spriteMode!=0)t=vec4(combatSprite(),1.);
    if(t.a == 0) discard;
    if ((effects & 2) != 0 && t.a < .5) discard;
    if ((effects & 1) != 0 && textured) {
        vec2 d = 1.0 / vec2(textureSize(image,0));
        vec2 x = vec2(d.x,0), y = vec2(0,d.y);
        vec4 avg = 0.25*(texture(image,coord+x)+texture(image,coord-x)
                       +texture(image,coord+y)+texture(image,coord-y));
        if (avg.a > .99) t.rgb=clamp(t.rgb+clamp((t.rgb-avg.rgb)*.45,-.06,.06),0.,1.);
    }
    result = tint * t;
    emission = additive && planetMask==0 ? vec4(result.rgb*smoothstep(.18,.62,max(result.r,max(result.g,result.b))),result.a) : vec4(0.);
    // Fade material lighting before the distant sky geometry.
    if((effects & 96)!=0){
        float farField=smoothstep(.995,.999,gl_FragCoord.z);
        result.rgb=mix(surface(result.rgb,t.rgb),result.rgb,farField);
    }
    if ((effects & 4) != 0) result.rgb += .18 * t.rgb * (1. - tint.rgb);
    if ((effects & 8) != 0) result.rgb = (result.rgb - .35) * 1.16 + .35;
    if ((effects & 16) != 0) {
        float luma = dot(result.rgb,vec3(.2126,.7152,.0722));
        result.rgb = mix(vec3(luma),result.rgb,1.3);
    }
    if(planetMask!=0)result.rgb=shadeGlobe(result.rgb,t.rgb);
    if(hdMask!=0&&planetMask!=128)result.rgb=materialLight(result.rgb,t.rgb);
    if(orbitMask!=0)result.rgb=orbitalLight(result.rgb,t.rgb);
#ifndef PATCHES
    if(hullMode!=0)shadeHull(t.rgb);
#endif
    selectedLight=vec4(0);
    if(any(greaterThan(shipLights,vec4(0))))lightShip();
#ifdef DAMAGE_PREVIEW
    if(damageMask!=0)shadeDamage();
    if(impactCount>0)shadeImpacts();
#endif
#ifdef MESH_VIEW
    if(meshLines){
        // Edge distance in pixels. Filled triangles retain depth occlusion.
        vec3 px=barycentric/max(fwidth(barycentric),vec3(.000001));
        float line=1.-smoothstep(.10,.78,min(px.x,min(px.y,px.z)));
        vec3 ink=hullMode!=0?vec3(.36,.97,.94):vec3(1.,.70,.34);
        result.rgb=mix(result.rgb*.45,ink,.82*line);
    }
#endif
})";
    if(mode==Mode::Viewer){
        vertex="#define MESH_VIEW\n"+vertex;
        fragment="#define MESH_VIEW\n"+fragment;
    }
    if(!patches){
        vertex="#define DAMAGE_PREVIEW\n"+vertex;
        fragment="#define DAMAGE_PREVIEW\n"+fragment;
    }
    if(patches){
        fragment="#define PATCHES\n"+fragment;
        vertex="#define PATCHES\n#define coord vCoord\n#define globeNormal vNormal\n#define tint vTint\n"+vertex;
        shader=linkStages(ctx.version,{{GL_VERTEX_SHADER,vertex.c_str()},{GL_TESS_EVALUATION_SHADER,patchEval},
                                       {GL_FRAGMENT_SHADER,fragment.c_str()}});
    }else shader=ctx.program(vertex.c_str(),fragment.c_str());
    orbitMask=glGetUniformLocation(shader,"orbitMask");
    weatherUnit=glGetUniformLocation(shader,"weather");
    meshLines=glGetUniformLocation(shader,"meshLines");
    hullMode=glGetUniformLocation(shader,"hullMode");
    hullRows=glGetUniformLocation(shader,"hullRows[0]");
    hullCenter=glGetUniformLocation(shader,"hullCenter");
    hullTint=glGetUniformLocation(shader,"hullTint");
    hullFactors=glGetUniformLocation(shader,"hullFactors");
    gasMode=glGetUniformLocation(shader,"gasMode");
    gasTime=glGetUniformLocation(shader,"gasTime");
    spriteMode=glGetUniformLocation(shader,"spriteMode");
    spriteTime=glGetUniformLocation(shader,"spriteTime");
    shipLamps=glGetUniformLocation(shader,"shipLamps");
    shipStyle=glGetUniformLocation(shader,"shipStyle");
    shipLevels=glGetUniformLocation(shader,"shipLights");
    impactCount=glGetUniformLocation(shader,"impactCount");
    combatScale=glGetUniformLocation(shader,"combatScale");
    impactFrame=glGetUniformLocation(shader,"impactFrame");
    impactBasis=glGetUniformLocation(shader,"impactBasis");
    impactData=glGetUniformLocation(shader,"impacts[0]");
    impactFx=glGetUniformLocation(shader,"impactFx");
    damageMask=glGetUniformLocation(shader,"damageMask");
    damageField=glGetUniformLocation(shader,"damageField");
    damageTime=glGetUniformLocation(shader,"damageTime");
    shipTime=glGetUniformLocation(shader,"shipTime");
    hdMask=glGetUniformLocation(shader,"hdMask");
    const char *units[]={"hdColor","hdNormal","hdSurface","hdEmission"};
    for(int i=0;i<4;i++)hdUnits[i]=glGetUniformLocation(shader,units[i]);
    planetMask=glGetUniformLocation(shader,"planetMask");
    planetKind=glGetUniformLocation(shader,"planetKind");
    planetRadius=glGetUniformLocation(shader,"planetRadius");
    sunAngle=glGetUniformLocation(shader,"sunAngle");
    planetTime=glGetUniformLocation(shader,"planetTime");
    additive = glGetUniformLocation(shader,"additive");
    effects = glGetUniformLocation(shader,"effects");
    textured = glGetUniformLocation(shader, "textured");
    usage = glGetUniformLocation(shader, "extent");
    if(patches)return; // The patch program shares its parent's vertex stream.
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    for (unsigned i=0; i<4; ++i) glEnableVertexAttribArray(i);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Point), nullptr);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Point), (void*)offsetof(Point,color));
    glVertexAttribPointer(3, 3, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Point), (void*)offsetof(Point,spare));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Point), (void*)offsetof(Point,u));
}
Canvas::~Canvas() {
    glDeleteTextures(2,weather);
    glDeleteBuffers(1, &buffer);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(shader);
}
void Canvas::begin(const Point *points, size_t count, int width, int height) {
    glBindVertexArray(vao);
    ctx.upload(buffer, points, count * sizeof(Point));
    glUseProgram(shader);
    frameWidth=width;frameHeight=height;
    glUniform1i(weatherUnit,5);
    glUniform2f(usage, width, height);
    glActiveTexture(GL_TEXTURE0);
    glDepthFunc(GL_LEQUAL);
}
void Canvas::draw(unsigned first, unsigned count, unsigned texture, unsigned flags) {
    if (flags & Depth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    glDepthMask((flags & WriteDepth) != 0);
    if (flags & (CullCW|CullCCW)) {
        glEnable(GL_CULL_FACE);
        glCullFace(flags & CullCW ? GL_BACK : GL_FRONT);
    } else glDisable(GL_CULL_FACE);
    if((flags&Interface)&&!(flags&(Add|AlphaAdd)))flags|=Premultiplied;
    if (flags & (Add|AlphaAdd|Premultiplied)) {
        glEnable(GL_BLEND);
        glBlendFunc(flags & AlphaAdd ? GL_SRC_ALPHA : GL_ONE,
                    flags & Premultiplied ? GL_ONE_MINUS_SRC_ALPHA : GL_ONE);
    } else glDisable(GL_BLEND);
    glUniform1i(additive,(flags & (Add|AlphaAdd))!=0);
    glUniform1i(effects,(flags & Material) / Detail | (flags & Cubic ? 128 : 0) | (flags & Interface ? 256 : 0));
    glUniform1i(textured, texture != 0);
    if (texture) {
        glBindTexture(GL_TEXTURE_2D, texture);
        bool mip=flags & (Cubic|Mipmapped);
        GLint filter = (mip || (flags & Linear)) ? GL_LINEAR : GL_NEAREST;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_LINEAR : filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, flags & ClampU ? GL_CLAMP_TO_EDGE : GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, flags & ClampV ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    }
    const bool smooth=(flags&Lines)&&(flags&SmoothLines);
    if(smooth){
        glEnable(GL_LINE_SMOOTH);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,flags&(Add|AlphaAdd)?GL_ONE:GL_ONE_MINUS_SRC_ALPHA);
    }
    glDrawArrays(patches ? GL_PATCHES : flags & Lines ? GL_LINES : GL_TRIANGLES, first, count);
    if(smooth)glDisable(GL_LINE_SMOOTH);
}
void Canvas::meshOverlay(bool enabled){
    glUniform1i(meshLines,enabled);
}
void Canvas::material(const Maps &maps,unsigned mask,bool world,bool viewNormals){
    materialFlags=mask|(world?128:0)|(viewNormals?256:0);
    glUniform1i(hdMask,materialFlags);
    for(int i=0;i<4;i++){
        glActiveTexture(GL_TEXTURE1+i);
        glBindTexture(GL_TEXTURE_2D,maps.texture[i]);
        glUniform1i(hdUnits[i],1+i);
    }
    glActiveTexture(GL_TEXTURE0);
}
HullMesh::~HullMesh(){
    glDeleteBuffers(1,&buffer);
    glDeleteVertexArrays(1,&vao);
}
void HullMesh::upload(const std::vector<HullVertex> &vertices){
    GLint previousVAO,previousBuffer;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&previousVAO);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&previousBuffer);
    if(!vao)glGenVertexArrays(1,&vao);
    if(!buffer)glGenBuffers(1,&buffer);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,buffer);
    count=vertices.size();
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(HullVertex),vertices.data(),GL_STATIC_DRAW);
    auto attr=[](unsigned location,int size,size_t offset){
        glEnableVertexAttribArray(location);
        glVertexAttribPointer(location,size,GL_FLOAT,GL_FALSE,sizeof(HullVertex),reinterpret_cast<void*>(offset));
    };
    attr(0,3,offsetof(HullVertex,position));
    attr(2,2,offsetof(HullVertex,uv));
    attr(3,3,offsetof(HullVertex,normal));
    attr(4,3,offsetof(HullVertex,flatNormal));
    attr(5,4,offsetof(HullVertex,bounce));
    attr(6,3,offsetof(HullVertex,lamps));
    attr(7,3,offsetof(HullVertex,original));
    glBindVertexArray(previousVAO);
    glBindBuffer(GL_ARRAY_BUFFER,previousBuffer);
}
void Canvas::hull(const HullMesh &mesh,const HullPose &pose,const std::array<float,3> &factors,
                  unsigned texture,unsigned flags,unsigned first,unsigned count){
    glBindVertexArray(mesh.vao);
    glUniform4fv(hullRows,4,pose.rows[0]);
    glUniform2fv(hullCenter,1,pose.center);
    glUniform3fv(hullTint,1,pose.tint);
    glUniform3fv(hullFactors,1,factors.data());
    glUniform1i(hullMode,pose.viewer?1:2);
    if(materialFlags&&factors[0]>0)glUniform1i(hdMask,materialFlags|256);
    draw(first,count?count:mesh.count,texture,flags);
    if(materialFlags)glUniform1i(hdMask,materialFlags);
    glUniform1i(hullMode,0);
    glBindVertexArray(vao);
}
void Canvas::gasLayer(int layer,float seconds){
    glUniform1i(gasMode,layer);
    glUniform1f(gasTime,seconds);
}
void Canvas::sprite(SpriteKind kind,float seconds){
    glUniform1i(spriteMode,int(kind));
    glUniform1f(spriteTime,seconds);
}
void Canvas::shipLights(const std::array<float,4> &levels,float seconds,int group,unsigned lamps){
    glUniform1i(shipStyle,group);
    if(lamps){
        glUniform1i(shipLamps,7);
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D,lamps);
        glActiveTexture(GL_TEXTURE0);
    }
    glUniform4fv(shipLevels,1,levels.data());
    glUniform1f(shipTime,seconds);
}
void Canvas::impacts(unsigned count,const float *records,const float *basis,float cx,float cy,float radius,unsigned mask,float scale){
    if(count>24)throw std::runtime_error("Impact uniform limit exceeded");
    glUniform1f(combatScale,scale);
    glUniform1i(impactCount,count);
    glUniform4fv(impactData,count*2,records);
    glUniform3f(impactFrame,cx,cy,radius);
    glUniformMatrix3fv(impactBasis,1,GL_FALSE,basis);
    glUniform1i(impactFx,mask);
}
void Canvas::clearImpacts(){glUniform1i(impactCount,0);}
void Canvas::damage(unsigned field,unsigned mask,float seconds){
    glUniform1i(damageMask,field?mask:0);
    glUniform1f(damageTime,seconds);
    if(!field)return;
    glUniform1i(damageField,6);
    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D,field);
    glActiveTexture(GL_TEXTURE0);
}
void Canvas::endMaterial(){materialFlags=0;glUniform1i(hdMask,0);}
void Canvas::globe(const Planet &p,unsigned texture,unsigned flags,float seconds){
    if(!patches&&(p.orbit&(4|16|256))){
        bool compute=ctx.version>=46&&(p.orbit&256);
        auto &volume=weather[compute];
        glActiveTexture(GL_TEXTURE5);
        if(!volume){
            glGenTextures(1,&volume);
            fillWeather(ctx.version,compute,volume);
        }else glBindTexture(GL_TEXTURE_3D,volume);
        glActiveTexture(GL_TEXTURE0);
    }
    if(!patches&&ctx.version>=46&&(p.orbit&512)){
        if(!tess)tess=std::make_unique<Canvas>(ctx,Mode::Patches);
        glUseProgram(tess->shader);
        glUniform2f(tess->usage,frameWidth,frameHeight);
        glUniform1i(tess->weatherUnit,5);
        glUniform1i(tess->hdMask,materialFlags);
        for(int i=0;i<4;i++)glUniform1i(tess->hdUnits[i],1+i);
        // All edges share a level to prevent cracks between adjacent patches.
        float n=float(p.subdivision()),levels[]={n,n,n,n};
        glPatchParameteri(GL_PATCH_VERTICES,3);
        glPatchParameterfv(GL_PATCH_DEFAULT_OUTER_LEVEL,levels);
        glPatchParameterfv(GL_PATCH_DEFAULT_INNER_LEVEL,levels);
        tess->globe(p,texture,flags,seconds);
        glUseProgram(shader);
        return;
    }
    glUniform1i(orbitMask,p.orbit);
    glUniform2f(planetRadius,p.radiusX,p.radiusY);
    glUniform1f(sunAngle,p.angle);
    glUniform1f(planetTime,seconds);
    glUniform1i(planetKind,p.kind);
    glUniform1i(planetMask,p.mask);
    draw(p.first,p.count,texture,flags);
    if((p.mask|p.orbit)&2){
        glUniform1i(planetMask,128);
        draw(p.first,p.count,texture,Depth|Add|(flags&(Linear|Mipmapped|Cubic)));
    }
    glUniform1i(orbitMask,0);
    glUniform1i(planetMask,0);
}
} // namespace retro::gl
