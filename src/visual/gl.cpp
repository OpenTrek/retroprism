#include "gl.hpp"
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#include <stdexcept>
#include <algorithm>
#include <vector>

namespace retro::gl {
Context::Context(SDL_Window *win, int ceiling) : window(win) {
    if (!win) throw std::runtime_error(SDL_GetError());
    int major = 2, minor = 1, profile = 0;
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &major);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &minor);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &profile);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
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
unsigned Context::program(const char *vert, const char *frag) const {
    const char *prefix = version >= 46 ? "#version 460 core\n" : "#version 330 core\n";
    GLuint p = glCreateProgram();
    char log[2048]{};
    GLint ok;
    for (auto type : {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER}) {
        GLuint shader = glCreateShader(type);
        const char *src[] = {prefix, type == GL_VERTEX_SHADER ? vert : frag};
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
Canvas::Canvas(Context &context) : ctx(context) {
    shader = ctx.program(R"(
layout(location=0) in vec4 p;
layout(location=1) in vec4 color;
layout(location=2) in vec2 uv;
uniform vec2 extent;
out vec2 coord;
noperspective out vec2 projection;
noperspective out vec4 tint;
void main(){
    vec2 xy = p.xy / extent * vec2(2,-2) + vec2(-1,1);
    gl_Position = vec4(xy, 2*p.z-1, 1) / (p.w==0 ? 1 : p.w);
    projection = xy;
    coord = uv;
    tint = color.bgra;
})", R"(
in vec2 coord;
noperspective in vec2 projection;
noperspective in vec4 tint;
uniform sampler2D image;
uniform bool textured;
uniform int effects;
uniform bool additive;
layout(location=0) out vec4 result;
layout(location=1) out vec4 emission;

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
        const vec3 gray=vec3(.299,.587,.114);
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
vec4 sampleColor(){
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
void main(){
    vec4 t = textured ? sampleColor() : vec4(1);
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
    emission = additive ? vec4(result.rgb*smoothstep(.18,.62,max(result.r,max(result.g,result.b))),result.a) : vec4(0.);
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
})");
    additive = glGetUniformLocation(shader,"additive");
    effects = glGetUniformLocation(shader,"effects");
    textured = glGetUniformLocation(shader, "textured");
    usage = glGetUniformLocation(shader, "extent");
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    for (unsigned i=0; i<3; ++i) glEnableVertexAttribArray(i);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Point), nullptr);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Point), (void*)offsetof(Point,color));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Point), (void*)offsetof(Point,u));
}
Canvas::~Canvas() {
    glDeleteBuffers(1, &buffer);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(shader);
}
void Canvas::begin(const Point *points, size_t count, int width, int height) {
    glBindVertexArray(vao);
    ctx.upload(buffer, points, count * sizeof(Point));
    glUseProgram(shader);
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
    if (flags & (Add|AlphaAdd|Premultiplied)) {
        glEnable(GL_BLEND);
        glBlendFunc(flags & AlphaAdd ? GL_SRC_ALPHA : GL_ONE,
                    flags & Premultiplied ? GL_ONE_MINUS_SRC_ALPHA : GL_ONE);
    } else glDisable(GL_BLEND);
    glUniform1i(additive,(flags & (Add|AlphaAdd))!=0);
    glUniform1i(effects,(flags & Material) / Detail | (flags & Cubic ? 128 : 0));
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
    glDrawArrays(flags & Lines ? GL_LINES : GL_TRIANGLES, first, count);
}
} // namespace retro::gl
