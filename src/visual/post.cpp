#include "post.hpp"
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#include <stdexcept>
#include <cmath>

namespace retro::gl {
namespace {
constexpr char fullscreen[]=R"(
void main(){
    vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    gl_Position=vec4(p*2.-1.,0.,1.);
})";

constexpr char shade[]=R"(
uniform sampler2D scene,depthMap,lightMap,selection;
uniform bool selective;
// Offset mip samples soften the block boundaries around small point lights.
vec3 spread(vec2 uv,vec2 px,float level){
    vec2 d=px*exp2(level)*.52;
    vec3 sum=textureLod(selection,uv,level).rgb*2.;
    sum+=textureLod(selection,uv+d,level).rgb+textureLod(selection,uv-d,level).rgb;
    d.x=-d.x;
    sum+=textureLod(selection,uv+d,level).rgb+textureLod(selection,uv-d,level).rgb;
    return sum/6.;
}
uniform bool nebula,ao,bloom,dynamicLight,shield,hdr;
uniform float seconds;
uniform vec4 hit;
out vec4 color;
float hash(vec3 p){
    p=fract(p*vec3(.1031,.11369,.13787));
    p+=dot(p,p.yzx+19.19);
    return fract((p.x+p.y)*p.z);
}
float noise3(vec3 p){
    vec3 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    vec2 a=vec2(1.,0.);
    return mix(mix(mix(hash(i),hash(i+a.xyy),f.x),
                   mix(hash(i+a.yxy),hash(i+a.xxy),f.x),f.y),
               mix(mix(hash(i+a.yyx),hash(i+a.xyx),f.x),
                   mix(hash(i+a.yxx),hash(i+1.),f.x),f.y),f.z);
}
vec3 volume(vec3 c,vec2 uv){
    vec3 ray=normalize(vec3((uv-vec2(.5,.63))*vec2(1.8,1.),1.));
    vec3 p=ray*2.+vec3(seconds*.014,0.,5.);
    vec3 cloud=vec3(0);
    float trans=1.;
    for(int i=0;i<9;i++){
        p+=ray*.18;
        float density=smoothstep(.56,1.,noise3(p*2.)+.32*noise3(p*6.));
        vec3 gas=mix(vec3(.09,.21,.52),vec3(.83,.36,.17),density);
        float absorb=1.-exp(-.095*density);
        cloud+=trans*absorb*gas;
        trans*=1.-absorb;
    }
    return trans*c+cloud;
}
float occlusion(vec2 uv,vec2 px,float z){
    float blocked=0.;
    // Relative depth in units of the local perspective scale.
    float scale=max(1.-z,.0001);
    for(int i=0;i<12;i++){
        float angle=float(i)*2.399963;
        vec2 delta=vec2(cos(angle),sin(angle))*(2.+float(i)*1.1);
        float dz=(z-texture(depthMap,uv+delta*px).r)/scale;
        blocked+=smoothstep(.002,.021,dz)*(1.-smoothstep(.06,.25,dz));
    }
    return 1.-blocked*.053;
}
void main(){
    vec2 px=1./vec2(textureSize(scene,0)),uv=gl_FragCoord.xy*px;
    vec3 c=max(texture(scene,uv).rgb,vec3(0.));
    float z=texture(depthMap,uv).r;
    // The black backing of flat markers writes depth but reflects no light.
    float lit=smoothstep(.004,.04,max(c.r,max(c.g,c.b)));
    if(nebula && z>.993)c=mix(c,volume(c,uv),smoothstep(.993,.999,z));
    if(ao && z<1.)c*=occlusion(uv,px,z);
    if(bloom){
        vec3 halo=.48*textureLod(lightMap,uv,2.).rgb+.35*textureLod(lightMap,uv,4.).rgb
                 +.30*textureLod(lightMap,uv,5.).rgb;
        c+=halo;
    }
    if(selective){
        vec3 halo=.52*spread(uv,px,1.6)+.74*spread(uv,px,3.1)+.8*spread(uv,px,4.55);
        // Retain lens highlights at the center of bright emitters.
        c+=halo*(1.-.92*clamp(c,0.,1.));
    }
    if(dynamicLight && z<.9999){
        vec3 incident=textureLod(lightMap,uv,5.).rgb+textureLod(lightMap,uv,6.).rgb;
        c+=lit*incident*(.5+c)*1.1*(1.-smoothstep(.994,.9999,z));
    }
    if(hit.w<1.){
        float r=length(gl_FragCoord.xy-hit.xy);
        float fade=1.-hit.w;
        if(dynamicLight && z<.9999)
            c+=lit*vec3(1.,.48,.15)*exp(-r/90.)*fade;
        float contactZ=hit.z<0.?texture(depthMap,hit.xy*px).r:hit.z;
        if(shield && z<1. && abs(contactZ-z)<max(.0001,.45*(1.-contactZ))){
            float wave=r-240.*hit.w;
            float pulse=exp(-abs(wave)*.065)+.33*exp(-abs(wave+35.)*.09);
            c+=vec3(.12,.67,1.)*pulse*fade;
        }
    }
    if(hdr){
        // Luminance-preserving shoulder in the RGBA16F scene, SDR output.
        float peak=max(c.r,max(c.g,c.b));
        c*=1.13/(1.+.34*peak);
    }
    color=vec4(c,1);
})";

constexpr char filter[]=R"(
uniform sampler2D frame;
uniform int options;
out vec4 color;
float luma(vec3 c){return dot(c,vec3(.299,.587,.114));}
vec3 fxaa(vec2 uv,vec2 p,vec3 center){
    float nw=luma(texture(frame,uv-p).rgb),ne=luma(texture(frame,uv+vec2(p.x,-p.y)).rgb);
    float sw=luma(texture(frame,uv+vec2(-p.x,p.y)).rgb),se=luma(texture(frame,uv+p).rgb);
    float lo=min(luma(center),min(min(nw,ne),min(sw,se)));
    float hi=max(luma(center),max(max(nw,ne),max(sw,se)));
    if(hi-lo<max(.027,hi*.095))return center;
    vec2 dir=vec2(sw+se-nw-ne,nw+sw-ne-se);
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+max(.008,(nw+ne+sw+se)/32.)),-8.,8.)*p;
    vec3 a=.5*(texture(frame,uv-dir/6.).rgb+texture(frame,uv+dir/6.).rgb);
    vec3 b=.5*a+.25*(texture(frame,uv-dir*.5).rgb+texture(frame,uv+dir*.5).rgb);
    return luma(b)<lo||luma(b)>hi?a:b;
}
vec3 cas(vec2 uv,vec2 p,vec3 center){
    vec2 x=vec2(p.x,0),y=vec2(0,p.y);
    vec3 a=texture(frame,uv-x).rgb,b=texture(frame,uv+x).rgb;
    vec3 c=texture(frame,uv-y).rgb,d=texture(frame,uv+y).rgb;
    vec3 low=min(center,min(min(a,b),min(c,d))),high=max(center,max(max(a,b),max(c,d)));
    vec3 w=-.145*sqrt(clamp(min(low,1.-high)/max(high,.001),0.,1.));
    return (center+w*(a+b+c+d))/(1.+4.*w);
}
void main(){
    vec2 px=1./vec2(textureSize(frame,0)),uv=gl_FragCoord.xy*px;
    vec3 c=texture(frame,uv).rgb;
    if((options&1)!=0)c=fxaa(uv,px,c);
    if((options&2)!=0)c=cas(uv,px,c);
    color=vec4(c,1.);
})";

constexpr char burst[]=R"(
uniform vec4 hit;
uniform vec2 extent;
flat out vec2 heading;
flat out float energy;
flat out float width;
float random(float n){return fract(sin(n*29.7)*43758.5);}
void main(){
    float id=float(gl_VertexID),t=hit.w;
    // Bursts shrink with the distance of the struck surface.
    float scale=hit.z<0.?1.:clamp(pow((1.-hit.z)/.1,.6),.2,1.15);
    float a=id*2.399963+.9*random(id+3.);
    vec2 dir=vec2(cos(a),sin(a));
    float r=random(id),speed=(35.+300.*r*r)*scale;
    float life=.35+.65*random(id+11.),age=t/life;
    vec2 p=hit.xy+dir*speed*t*(1.-.37*t);
    energy=age<1.?(1.-age)*(1.-age)*(.45+.55*random(id+7.)):0.;
    heading=dir*vec2(1.,-1.);
    // The point sprite encloses a streak along the velocity.
    float size=clamp((5.+speed*.085*(1.-.6*age))*mix(.5,1.,scale),3.,40.);
    width=clamp(.9+.7*scale,1.,1.7)/size;
    gl_Position=vec4(2.*p/extent-1.,0.,1.);
    gl_PointSize=energy>0.?size:0.;
})";
constexpr char spark[]=R"(
flat in vec2 heading;
flat in float energy;
flat in float width;
out vec4 color;
void main(){
    vec2 q=gl_PointCoord-.5;
    float along=dot(q,heading),across=dot(q,vec2(-heading.y,heading.x));
    float tail=smoothstep(-.5,.36,along)*(1.-smoothstep(.36,.5,along));
    float line=exp(-across*across/(width*width));
    // Sparks cool from white through orange to dark red.
    vec3 heat=mix(vec3(.75,.12,.02),vec3(1.,.5,.12),smoothstep(.02,.3,energy));
    heat=mix(heat,vec3(1.,.93,.72),smoothstep(.3,.8,energy)*tail);
    color=vec4(heat*line*tail*tail*min(1.,energy*2.6),1.);
})";

void check(){
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Framebuffer de efectos incompleto");
}
void uniform(unsigned program,const char *key,int value){
    glUniform1i(glGetUniformLocation(program,key),value);
}
}

PostProcess::PostProcess(const Context &ctx,int w,int h,int worldHeight)
    :width(w),height(h),bottom(h-worldHeight){
    lighting=ctx.program(fullscreen,shade);
    resolve=ctx.program(fullscreen,filter);
    particles=ctx.program(burst,spark);
    glGenTextures(4,textures);
    for(int i=0;i<4;i++){
        bool depth=i==1;
        glBindTexture(GL_TEXTURE_2D,textures[i]);
        glTexImage2D(GL_TEXTURE_2D,0,depth?GL_DEPTH_COMPONENT24:GL_RGBA16F,w,h,0,
                     depth?GL_DEPTH_COMPONENT:GL_RGBA,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,depth?GL_NEAREST:GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,depth?GL_NEAREST:GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
    glGenFramebuffers(1,&scene);
    glBindFramebuffer(GL_FRAMEBUFFER,scene);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,textures[0],0);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,textures[1],0);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_TEXTURE_2D,textures[2],0);
    GLenum targets[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2,targets);
    check();
    glGenFramebuffers(1,&intermediate);
    glBindFramebuffer(GL_FRAMEBUFFER,intermediate);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,textures[3],0);
    check();
    glBindFramebuffer(GL_FRAMEBUFFER,0);
}
PostProcess::~PostProcess(){
    glDeleteTextures(1,&selected);
    glDeleteTextures(4,textures);
    glDeleteFramebuffers(1,&scene);
    glDeleteFramebuffers(1,&intermediate);
    for(auto p:{lighting,resolve,particles})glDeleteProgram(p);
}
void PostProcess::begin(bool selectiveBloom,bool copyBackground){
    selective=selectiveBloom;
    auto now=SDL_GetPerformanceCounter();
    if(last)age+=float(double(now-last)/SDL_GetPerformanceFrequency());
    last=now;
    glGetIntegerv(GL_CURRENT_PROGRAM,&previous);
    glBindFramebuffer(GL_FRAMEBUFFER,scene);
    if(selective&&!selected){
        glGenTextures(1,&selected);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,selected);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,width,height,0,GL_RGBA,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT2,GL_TEXTURE_2D,selected,0);
        check();
    }
    GLenum targets[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1,GL_COLOR_ATTACHMENT2};
    glDrawBuffers(selective?3:2,targets);
    glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_TRUE);
    glClearColor(0,0,0,0);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    if(copyBackground){
        glBindFramebuffer(GL_READ_FRAMEBUFFER,0);
        glDrawBuffer(GL_COLOR_ATTACHMENT0);
        glBlitFramebuffer(0,0,width,height,0,0,width,height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,scene);
        glDrawBuffers(selective?3:2,targets);
    }
    glEnable(GL_SCISSOR_TEST);
}
void PostProcess::clearSelection(){
    if(selective){
        const float zero[]={0,0,0,0};
        glClearBufferfv(GL_COLOR,2,zero);
    }
}
void PostProcess::flare(float x,float y,float depth){
    if(age<.75f||x<0||x>=width||y<bottom||y>=height||!(depth>0&&depth<1))return;
    hitX=x; hitY=y; hitDepth=depth; age=0;
}
unsigned PostProcess::finish(unsigned mask,bool preview,bool emitted,int left){
    float seconds=SDL_GetTicks()*.001f;
    float hit[]={hitX,hitY,hitDepth,age};
    if(preview){
        hit[0]=width*.5f; hit[1]=height*.5f; hit[2]=-1.f;
        hit[3]=std::fmod(seconds,1.f);
    }
    if(hit[3]>=1)mask&=~(Shield|Sparks);
    if(!emitted){
        mask&=~Bloom;
        if(hit[3]>=1)mask&=~Light;
    }
    glBindFramebuffer(GL_FRAMEBUFFER,intermediate);
    glViewport(0,0,width,height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glUseProgram(lighting);
    for(int i=0;i<3;i++){
        glActiveTexture(GL_TEXTURE0+i);
        glBindTexture(GL_TEXTURE_2D,textures[i]);
    }
    if(mask&(Bloom|Light)){
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    uniform(lighting,"selective",selective);
    uniform(lighting,"selection",3);
    if(selective){
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D,selected);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    uniform(lighting,"scene",0);
    uniform(lighting,"depthMap",1);
    uniform(lighting,"lightMap",2);
    uniform(lighting,"nebula",bool(mask&Nebula));
    uniform(lighting,"ao",bool(mask&AO));
    uniform(lighting,"bloom",bool(mask&Bloom));
    uniform(lighting,"dynamicLight",bool(mask&Light));
    uniform(lighting,"shield",bool(mask&Shield));
    uniform(lighting,"hdr",bool(mask&HDR));
    glUniform1f(glGetUniformLocation(lighting,"seconds"),seconds);
    glUniform4fv(glGetUniformLocation(lighting,"hit"),1,hit);
    glDrawArrays(GL_TRIANGLES,0,3);
    glActiveTexture(GL_TEXTURE0);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glEnable(GL_SCISSOR_TEST);
    glScissor(left,bottom,width-left,height-bottom);
    glUseProgram(resolve);
    glBindTexture(GL_TEXTURE_2D,textures[3]);
    uniform(resolve,"options",mask/FXAA);
    glDrawArrays(GL_TRIANGLES,0,3);
    if(mask&Sparks){
        glUseProgram(particles);
        glUniform4fv(glGetUniformLocation(particles,"hit"),1,hit);
        glUniform2f(glGetUniformLocation(particles,"extent"),width,height);
        glEnable(GL_PROGRAM_POINT_SIZE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE,GL_ONE);
        glDrawArrays(GL_POINTS,0,112);
        glDisable(GL_PROGRAM_POINT_SIZE);
        glDisable(GL_BLEND);
    }
    glUseProgram(previous);
    return mask;
}
}
