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
noperspective out vec4 tint;
void main(){
    vec2 xy = p.xy / extent * vec2(2,-2) + vec2(-1,1);
    gl_Position = vec4(xy, 2*p.z-1, 1) / (p.w==0 ? 1 : p.w);
    coord = uv;
    tint = color.bgra;
})", R"(
in vec2 coord;
noperspective in vec4 tint;
uniform sampler2D image;
uniform bool textured, detail;
out vec4 result;
void main(){
    vec4 t = textured ? texture(image, coord) : vec4(1);
    if(t.a == 0) discard;
    if (detail && textured) {
        vec2 d = 1.0 / vec2(textureSize(image,0));
        vec2 x = vec2(d.x,0), y = vec2(0,d.y);
        vec4 avg = 0.25*(texture(image,coord+x)+texture(image,coord-x)
                       +texture(image,coord+y)+texture(image,coord-y));
        if (avg.a > .99) t.rgb=clamp(t.rgb+clamp((t.rgb-avg.rgb)*.45,-.06,.06),0.,1.);
    }
    result = tint * t;
})");
    detail = glGetUniformLocation(shader,"detail");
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
    glUniform1i(detail,(flags & Detail)!=0);
    glUniform1i(textured, texture != 0);
    if (texture) {
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, flags & ClampU ? GL_CLAMP_TO_EDGE : GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, flags & ClampV ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    }
    glDrawArrays(flags & Lines ? GL_LINES : GL_TRIANGLES, first, count);
}
} // namespace retro::gl
