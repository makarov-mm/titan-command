#ifdef __APPLE__
#import <Cocoa/Cocoa.h>
#include <OpenGL/gl3.h>
#else
#include <windows.h>
#include <gl/GL.h>
#endif
#include "backend.hpp"
#include "batches.hpp"
#include "finish_map.hpp"
#include "glsl.hpp"
#include <format>
#include <span>
#include <utility>
#include <stdexcept>
#include <cstring>

namespace tc {
namespace {
// WGL exports only GL 1.1 directly. Load the remaining 4.3 functions on
// the current context as in Octane Rivals, with no external GL loader.
constexpr GLenum array=0x8892,element=0x8893,uniformBuffer=0x8a11,
    fb=0x8d40,colour=0x8ce0,zbuffer=0x8d00,depth32=0x8cac,tex=GL_TEXTURE_2D,
    renderbuffer=0x8d41,drawFB=0x8ca9,readFB=0x8ca8;
void check(bool valid,const std::string& stage) {
    if(!valid) throw std::runtime_error("OpenGL: "+stage);
}
GLenum glError() {
    const auto error=glGetError();
    if(error==0x0507) throw DeviceLost("OpenGL: GL_CONTEXT_LOST");
    return error;
}
void checked(const char* stage) {
    if(const auto e=glError()) throw std::runtime_error(std::format("GL error 0x{:04x} {}",e,stage));
}
#define GL_API(X) \
 X(void,GenVertexArrays,int,GLuint*) X(void,BindVertexArray,GLuint) \
 X(void,EnableVertexAttribArray,GLuint) X(void,VertexAttribPointer,GLuint,int,GLenum,GLboolean,int,const void*) \
 X(void,VertexAttribIPointer,GLuint,int,GLenum,int,const void*) X(void,VertexAttribDivisor,GLuint,GLuint) \
 X(void,DrawArraysInstanced,GLenum,int,int,int) \
 X(void,GenBuffers,int,GLuint*) X(void,BindBuffer,GLenum,GLuint) X(void,BufferData,GLenum,ptrdiff_t,const void*,GLenum) X(void,BindBufferBase,GLenum,GLuint,GLuint) \
 X(GLuint,CreateShader,GLenum) X(void,ShaderSource,GLuint,int,const char*const*,const int*) X(void,CompileShader,GLuint) X(void,GetShaderiv,GLuint,GLenum,int*) X(void,GetShaderInfoLog,GLuint,int,int*,char*) X(void,DeleteShader,GLuint) \
 X(GLuint,CreateProgram) X(void,AttachShader,GLuint,GLuint) X(void,LinkProgram,GLuint) X(void,UseProgram,GLuint) X(void,GetProgramiv,GLuint,GLenum,int*) X(void,GetProgramInfoLog,GLuint,int,int*,char*) \
 X(int,GetUniformLocation,GLuint,const char*) X(void,Uniform4fv,int,int,const float*) \
 X(void,ActiveTexture,GLenum) X(void,GenFramebuffers,int,GLuint*) X(void,BindFramebuffer,GLenum,GLuint) \
 X(void,FramebufferTexture2D,GLenum,GLenum,GLenum,GLuint,int) X(GLenum,CheckFramebufferStatus,GLenum) \
 X(void,GenRenderbuffers,int,GLuint*) X(void,DeleteRenderbuffers,int,const GLuint*) X(void,BindRenderbuffer,GLenum,GLuint) \
 X(void,RenderbufferStorageMultisample,GLenum,int,GLenum,int,int) X(void,FramebufferRenderbuffer,GLenum,GLenum,GLenum,GLuint) \
 X(void,BlitFramebuffer,int,int,int,int,int,int,int,int,GLbitfield,GLenum) X(void,BlendFuncSeparate,GLenum,GLenum,GLenum,GLenum)
struct GL final:Backend {
#ifdef __APPLE__
#define DECL(ret,name,...) static constexpr auto name=&gl##name;
#else
    using QueryFormats=void(APIENTRY*)(GLenum,GLenum,GLenum,int,GLint*);
    QueryFormats GetInternalformativ{};
    using DrawGroup=void(APIENTRY*)(GLenum,GLsizei,GLenum,const void*,GLsizei,GLuint);
    DrawGroup DrawElementsInstancedBaseInstance{};
#define DECL(ret,name,...) using name##Type=ret(APIENTRY*)(__VA_ARGS__); name##Type name{};
#endif
    GL_API(DECL)
#undef DECL
#ifdef __APPLE__
    NSOpenGLContext* context{};
    NSOpenGLView* glView{};
    GLuint grid{};
    GLint maxGrid{};
#else
    HDC dc{};
    HWND window{};
    HGLRC context{};
    using ResetStatus=GLenum(APIENTRY*)();
    ResetStatus resetStatus{};
#endif
    bool hidden{},geometryReady{};
    enum {Meshes,Overlay,Effects,Empty,LayoutCount};
    enum {ShadowTarget,MirrorTarget,SceneTarget,TargetCount};
    GLuint vaos[LayoutCount]{},buffers[6]{};
    GLuint instanceBuffer{},finishMap{};
    InstanceBatches batches;
    // Depth of the shadow map, mirror and scene, colors of the last two, atlas.
    GLuint targets[TargetCount]{},maps[6]{};
    // Images of the screen-space passes. The scene itself is maps[4].
    GLuint postTargets[post::ImageCount]{},postMaps[post::ImageCount]{};
    GLuint multi[2]{},resolved{},interfaceTarget{},interfaceBuffer{};
    int w{},h{},supported{},samples=1;
    std::string device;
    struct Program {GLuint id{}; int step{},tune{};};
    Program shadow,reflection,scene,sprite,ambient,bloom,finish,hud;
    ~GL() override {
#ifdef __APPLE__
        auto previous=NSOpenGLContext.currentContext;
        if(context) {
            [context makeCurrentContext];
            if(NSOpenGLContext.currentContext==context) {
                glUseProgram(0);
                for(auto program:{shadow,reflection,scene,sprite,ambient,bloom,finish,hud})
                    if(program.id) glDeleteProgram(program.id);
                glDeleteFramebuffers(TargetCount,targets);
                glDeleteFramebuffers(post::ImageCount,postTargets);
                glDeleteFramebuffers(1,&resolved);
                glDeleteFramebuffers(1,&interfaceTarget);
                if(samples>1) glDeleteRenderbuffers(2,multi);
                glDeleteRenderbuffers(1,&interfaceBuffer);
                glDeleteVertexArrays(LayoutCount,vaos);
                glDeleteBuffers(6,buffers);
                glDeleteBuffers(1,&instanceBuffer);
                glDeleteTextures(6,maps);
                glDeleteTextures(1,&finishMap);
                glDeleteTextures(post::ImageCount,postMaps);
                glDeleteTextures(1,&grid);
                if(previous && previous!=context) [previous makeCurrentContext];
                else [NSOpenGLContext clearCurrentContext];
            }
        }
        glView.openGLContext=nil;
        [glView removeFromSuperview];
        [context clearDrawable];
    }
#else
        // Each instance has one private, non-shared context. WGL releases
        // all of its objects together, including partial initialization.
        if(context) {wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);}
        if(dc) ReleaseDC(window,dc);
        if(hidden && window) DestroyWindow(window);
    }
    template<class T> bool findFunction(T& fn,const char* name) {
        const auto p=wglGetProcAddress(name);
        if(uintptr_t(p)<=3 || uintptr_t(p)==UINTPTR_MAX) return false;
        static_assert(sizeof(p)==sizeof(fn));
        std::memcpy(&fn,&p,sizeof(p));
        return true;
    }
    template<class T> void load(T& fn,const char* name) {
        check(findFunction(fn,name),name);
    }
#endif
    void activate() const {
#ifdef __APPLE__
        if(NSOpenGLContext.currentContext!=context) [context makeCurrentContext];
        if(NSOpenGLContext.currentContext!=context) throw DeviceLost("OpenGL: lost current context");
#else
        if(wglGetCurrentContext()!=context && !wglMakeCurrent(dc,context))
            throw DeviceLost("OpenGL: cannot restore current context");
        if(resetStatus) {
            if(const auto reason=resetStatus())
                throw DeviceLost(std::format("OpenGL: context reset 0x{:04x}",reason));
        }
#endif
    }
    void checkTarget(const char* reason) {
        const auto status=CheckFramebufferStatus(fb);
        if(status!=0x8cd5) {
            activate();
            checked("setting up framebuffer");
            check(false,reason);
        }
    }
    using Source=std::span<const char* const>;
    Program program(const char* name,Source vs,Source ps={}) {
        gpuLog(std::string("OpenGL: compiling ")+name);
        const GLuint p=CreateProgram();
        char log[4096]{};
        int ok{};
        auto stage=[&](GLenum type,Source code) {
            const auto shader=CreateShader(type);
            ShaderSource(shader,int(code.size()),code.data(),nullptr);
            CompileShader(shader);GetShaderiv(shader,0x8b81,&ok);
            if(!ok) {GetShaderInfoLog(shader,sizeof(log),nullptr,log); check(false,std::string(name)+" "+log);}
            AttachShader(p,shader);DeleteShader(shader);
        };
        stage(0x8b31,vs);
#ifdef __APPLE__
        // Apple's core profile requires a fragment stage for depth-only draws.
        static constexpr const char* depthOnly[]={"#version 410 core\nvoid main(){}"};
        if(ps.empty()) ps=depthOnly;
#endif
        if(!ps.empty()) stage(0x8b30,ps);
        LinkProgram(p);GetProgramiv(p,0x8b82,&ok);
        if(!ok) {GetProgramInfoLog(p,sizeof(log),nullptr,log);check(false,log);}
#ifdef __APPLE__
        UseProgram(p);
        constexpr std::pair<const char*,int> units[]{{"shadow",1},{"atlas",2},{"groundGrid",3},{"mirrorImage",4},
                                                      {"finishMap",7},{"source",0},{"glow",1},{"shade",2}};
        for(const auto& [sampler,unit]:units) glUniform1i(GetUniformLocation(p,sampler),unit);
#endif
        const Program result{p,GetUniformLocation(p,"pass_.step_"),GetUniformLocation(p,"pass_.tune")};
        if(vs.data()==glsl::post_vert)
            check(result.step>=0 && result.tune>=0,"missing post-process parameters");
        return result;
    }
    static constexpr GLenum rgba16f=0x881a,rg8=0x822b;
    static void texture(GLuint id,int x,int y,GLenum format,const void* source=nullptr) {
        const bool depth=format==depth32;
        glBindTexture(tex,id);
        glTexImage2D(tex,0,int(format),x,y,0,depth?GL_DEPTH_COMPONENT:GL_RGBA,
            depth || format==rgba16f?GL_FLOAT:GL_UNSIGNED_BYTE,source);
        for(auto mode:{GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER})glTexParameteri(tex,mode,depth?GL_NEAREST:GL_LINEAR);
        for(auto mode:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T})glTexParameteri(tex,mode,0x812f);
    }
    void target(int i,int x,int y) {
        BindFramebuffer(fb,targets[i]);
        texture(maps[i],x,y,depth32);
        FramebufferTexture2D(fb,zbuffer,tex,maps[i],0);
        if(i) {
            texture(maps[i+2],x,y,rgba16f);
            FramebufferTexture2D(fb,colour,tex,maps[i+2],0);
        } else {glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);}
        checkTarget("incomplete framebuffer");
    }
    // GL_SAMPLES gives the exact renderbuffer counts for each format.
    // The global limit alone does not guarantee a matching color/depth pair.
    int sampleMask([[maybe_unused]] GLenum format) {
#ifdef __APPLE__
        // GL 4.1 lacks glGetInternalformativ. sceneTarget verifies each pair.
        GLint limit{};
        glGetIntegerv(GL_MAX_SAMPLES,&limit);
        return limit>=4?6:limit>=2?2:0;
#else
        GLint count{};
        GetInternalformativ(renderbuffer,format,0x9380,1,&count); // GL_NUM_SAMPLE_COUNTS
        if(count<=0)return 0;
        std::vector<GLint> rates(count);
        GetInternalformativ(renderbuffer,format,0x80a9,count,rates.data());
        int mask=0;
        for(auto n:rates)if(n==4 || n==2)mask|=n;
        return mask;
#endif
    }
    post::Extent full() const {return {uint32_t(w),uint32_t(h)};}
    void sceneTarget() {
        // Release both large attachments before allocating their replacements.
        BindFramebuffer(fb,targets[2]);
        if(samples>1) {
            DeleteRenderbuffers(2,multi);
            BindFramebuffer(fb,interfaceTarget);
            DeleteRenderbuffers(1,&interfaceBuffer);
            interfaceBuffer=0;
        }
        else if(supported && w>0 && glIsTexture(maps[2])) {
            // Release the single-sample depth storage before retrying MSAA.
            glDeleteTextures(1,&maps[2]);
            glGenTextures(1,&maps[2]);
        }
        samples=1;
        if(supported) {
            BindFramebuffer(fb,resolved);
            texture(maps[4],w,h,rgba16f);
            FramebufferTexture2D(fb,colour,tex,maps[4],0);
            checkTarget("incomplete resolve target");
            checked("preparing resolve target");
            BindFramebuffer(fb,targets[2]);
            for(const int n:{4,2}) {
                if(!(supported&n))continue;
                GenRenderbuffers(2,multi);
                for(int i=0;i<2;++i) {
                    BindRenderbuffer(renderbuffer,multi[i]);
                    RenderbufferStorageMultisample(renderbuffer,n,i?depth32:rgba16f,w,h);
                    FramebufferRenderbuffer(fb,i?zbuffer:colour,renderbuffer,multi[i]);
                }
                const auto status=CheckFramebufferStatus(fb);
                const auto error=glError();
                if(error) {
                    // Bound draining even on a driver with a sticky error.
                    activate();
                    for(int i=0;i<16 && glError()!=GL_NO_ERROR;++i) {}
                    checked("multisample allocation");
                }
                if(!error && status==0x8cd5) {
                    samples=n;
                    break;
                }
                gpuLog(std::format("OpenGL: {}x MSAA unavailable at {}x{} (FBO 0x{:04x}, error 0x{:04x})",
                                   n,w,h,status,error));
                DeleteRenderbuffers(2,multi);
            }
        }
        if(samples==1)target(2,w,h);
        for(int i=post::Shade;i<post::ImageCount;++i) {
            const auto size=post::extent(i,full());
            BindFramebuffer(fb,postTargets[i]);
            texture(postMaps[i],size.width,size.height,i==post::Display?GL_RGBA8:i==post::Shade?rg8:rgba16f);
            FramebufferTexture2D(fb,colour,tex,postMaps[i],0);
            checkTarget("incomplete post-processing target");
        }
        // Slanted edges of the interface need coverage samples of their own.
        if(samples>1) {
            BindFramebuffer(fb,interfaceTarget);
            GenRenderbuffers(1,&interfaceBuffer);
            BindRenderbuffer(renderbuffer,interfaceBuffer);
            RenderbufferStorageMultisample(renderbuffer,samples,GL_RGBA8,w,h);
            FramebufferRenderbuffer(fb,colour,renderbuffer,interfaceBuffer);
            checkTarget("incomplete interface target");
        }
        gpuLog(std::format("OpenGL: scene and HUD {}x samples at {}x{}",samples,w,h));
    }
    void attribute(int slot,int dim,int type,int stride,size_t offset) {
        EnableVertexAttribArray(slot);
        VertexAttribPointer(slot,dim,type,type==GL_FLOAT?GL_FALSE:GL_TRUE,stride,reinterpret_cast<void*>(offset));
    }
    void modelLayout(size_t first) {
        // Four transform columns followed by the team's material and damage data.
        for(GLuint i=0;i<5;++i) {
            const auto offset=first*sizeof(ModelInstance)+i*sizeof(Vec4);
            VertexAttribPointer(4+i,4,GL_FLOAT,GL_FALSE,sizeof(ModelInstance),reinterpret_cast<void*>(offset));
        }
    }
    void finishTexture() {
        const auto levels=finishLevels();
        glGenTextures(1,&finishMap);
        glBindTexture(tex,finishMap);
        const auto* pixels=levels.data();
        for(int size=FinishMap::size,level=0;size;size/=2,++level) {
            glTexImage2D(tex,level,GL_RGBA8,size,size,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
            pixels+=size*size*4;
        }
        glTexParameteri(tex,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(tex,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        for(auto mode:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T}) glTexParameteri(tex,mode,GL_REPEAT);
    }
    void init(const DeviceRequest& r,const Atlas& atlas) {
        hidden=!r.window;
#ifdef __APPLE__
        NSOpenGLPixelFormatAttribute attrs[]={NSOpenGLPFAOpenGLProfile,NSOpenGLProfileVersion4_1Core,
            NSOpenGLPFAAccelerated,NSOpenGLPFADoubleBuffer,NSOpenGLPFAColorSize,24,0};
        auto format=[[NSOpenGLPixelFormat alloc] initWithAttributes:attrs];
        check(format!=nil,"4.1 core pixel format unavailable");
        context=[[NSOpenGLContext alloc] initWithFormat:format shareContext:nil];
        check(context!=nil,"4.1 core context unavailable");
        if(!hidden) {
            auto parent=(__bridge NSView*)r.window;
            auto view=[[NSOpenGLView alloc] initWithFrame:parent.bounds pixelFormat:format];
            glView=view;
            check(view!=nil,"cannot create OpenGL view");
            view.wantsBestResolutionOpenGLSurface=YES;
            view.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
            view.openGLContext=context;
            [parent addSubview:view];
        }
        [context makeCurrentContext];
        GLint interval=1;
        [context setValues:&interval forParameter:NSOpenGLContextParameterSwapInterval];
        glGenTextures(1,&grid);
        glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE,&maxGrid);
#else
        gpuLog("OpenGL: creating WGL drawable and context");
        window=hidden?CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,16,16,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr):r.window;
        check(window!=nullptr,"no drawable");
        dc=GetDC(window);
        PIXELFORMATDESCRIPTOR pf{};
        pf.nSize=sizeof(pf);pf.nVersion=1;
        pf.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
        pf.iPixelType=PFD_TYPE_RGBA;pf.cColorBits=32;
        check(dc!=nullptr,"no window DC");
        // Windows only permits SetPixelFormat once per window.
        if(!GetPixelFormat(dc)) {
            const int pixel=ChoosePixelFormat(dc,&pf);
            check(pixel && SetPixelFormat(dc,pixel,&pf),"no double buffered format");
        }
        context=wglCreateContext(dc);
        check(context && wglMakeCurrent(dc,context),"context initialization failed");
        using Modern=HGLRC(WINAPI*)(HDC,HGLRC,const int*);
        Modern modern{};load(modern,"wglCreateContextAttribsARB");
        const int attrs[]={0x2091,4,0x2092,3,0x9126,1,0};
        // Request reset notifications on WGL_ARB_create_context_robustness
        // drivers. Plain 4.3 contexts still work on older implementations.
        using Extensions=const char*(WINAPI*)(HDC);
        Extensions extensions{};
        const auto names=findFunction(extensions,"wglGetExtensionsStringARB")?extensions(dc):nullptr;
        HGLRC core{};
        if(names && std::strstr(names,"WGL_ARB_create_context_robustness")) {
            constexpr int strategy=0x8256,loseContextOnReset=0x8252;
            const int robust[]={0x2091,4,0x2092,3,0x9126,1,strategy,loseContextOnReset,0};
            core=modern(dc,nullptr,robust);
        }
        const bool notifications=core!=nullptr;
        if(!core) core=modern(dc,nullptr,attrs);
        check(core!=nullptr,"4.3 core required");
        wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);context=core;
        check(wglMakeCurrent(dc,context)!=0,"cannot activate core context");
        if(notifications && !findFunction(resetStatus,"glGetGraphicsResetStatusARB"))
            findFunction(resetStatus,"glGetGraphicsResetStatus");
        load(GetInternalformativ,"glGetInternalformativ");
        load(DrawElementsInstancedBaseInstance,"glDrawElementsInstancedBaseInstance");
#define GET(ret,name,...) load(name,"gl" #name);
        GL_API(GET)
#undef GET
#endif
        check(glGetString(GL_RENDERER)!=nullptr,"no current renderer");
        device=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        gpuLog("OpenGL: "+device+" "+reinterpret_cast<const char*>(glGetString(GL_VERSION)));
#undef GL_API
        sprite=program("effects",glsl::sprite_vert,glsl::sprite_frag);
        ambient=program("ambient shade",glsl::post_vert,glsl::ambient_frag);
        bloom=program("bloom",glsl::post_vert,glsl::bloom_frag);
        finish=program("finishing",glsl::post_vert,glsl::finish_frag);
        shadow=program("shadow",glsl::shadow_vert);
        reflection=program("reflection",glsl::reflection_vert,glsl::reflection_frag);
        scene=program("scene",glsl::scene_vert,glsl::scene_frag);
        hud=program("HUD",glsl::hud_vert,glsl::hud_frag);
        GenVertexArrays(LayoutCount,vaos);GenBuffers(6,buffers);GenFramebuffers(TargetCount,targets);glGenTextures(6,maps);
        GenFramebuffers(post::ImageCount,postTargets);glGenTextures(post::ImageCount,postMaps);
        GenFramebuffers(1,&interfaceTarget);
        if(!r.lite)supported=sampleMask(rgba16f)&sampleMask(depth32)&sampleMask(GL_RGBA8);
        if(supported) {
            GenFramebuffers(1,&resolved);
            glEnable(0x809d); // GL_MULTISAMPLE
        }
        BindVertexArray(vaos[Meshes]);BindBuffer(array,buffers[0]);BindBuffer(element,buffers[1]);
        attribute(0,3,GL_FLOAT,32,0);attribute(1,4,GL_SHORT,32,12);
        attribute(2,2,GL_FLOAT,32,20);attribute(3,4,GL_UNSIGNED_BYTE,32,28);
        GenBuffers(1,&instanceBuffer);BindBuffer(array,instanceBuffer);
        modelLayout(0);
        for(GLuint i=4;i<=8;++i) {
            EnableVertexAttribArray(i);
            VertexAttribDivisor(i,1);
        }
        BindVertexArray(vaos[Overlay]);BindBuffer(array,buffers[2]);
        attribute(0,2,GL_FLOAT,20,0);attribute(1,2,GL_FLOAT,20,8);attribute(2,4,GL_UNSIGNED_BYTE,20,16);
        BindVertexArray(vaos[Effects]);BindBuffer(array,buffers[5]);
        attribute(0,4,GL_FLOAT,sizeof(Particle),offsetof(Particle,start));
        attribute(1,4,GL_FLOAT,sizeof(Particle),offsetof(Particle,end));
        attribute(2,4,GL_FLOAT,sizeof(Particle),offsetof(Particle,extra));
        attribute(3,4,GL_UNSIGNED_BYTE,sizeof(Particle),offsetof(Particle,color));
        attribute(4,2,GL_FLOAT,sizeof(Particle),offsetof(Particle,gain));
        EnableVertexAttribArray(5);
        VertexAttribIPointer(5,1,GL_UNSIGNED_INT,sizeof(Particle),reinterpret_cast<void*>(offsetof(Particle,shape)));
        for(GLuint i=0;i<6;++i) VertexAttribDivisor(i,1);
        finishTexture();
        texture(maps[5],Atlas::width,Atlas::height,GL_RGBA8,atlas.pixels.data());
        target(0,shadowSize,shadowSize);
        glClearDepth(0);glDepthFunc(GL_GEQUAL);
        glPolygonOffset(-1.8f,-1.25f);
        checked("initialization");
        gpuLog("OpenGL: shaders, HUD and 3072 shadow ready");
    }
    void upload(const MeshData& mesh) override {
        activate();
        check(!mesh.vertices.empty() && !mesh.indices.empty(),"empty geometry");
        BindVertexArray(vaos[Meshes]);
        BindBuffer(array,buffers[0]);BufferData(array,mesh.vertices.size()*sizeof(titan::Vertex),mesh.vertices.data(),0x88e4);
        BindBuffer(element,buffers[1]);BufferData(element,mesh.indices.size()*4,mesh.indices.data(),0x88e4);
        checked("geometry upload");
        batches.upload(mesh);
        geometryReady=true;
    }
    void objects(const Frame& f,Program prog,int pass,int x,int y) {
        BindFramebuffer(fb,targets[pass]);
        glViewport(0,0,x,y);
        if(pass)glClearColor(0,0,0,0);
        glClear(pass?GL_DEPTH_BUFFER_BIT|GL_COLOR_BUFFER_BIT:GL_DEPTH_BUFFER_BIT);
        if(!geometryReady || (pass==0 && f.scene.limits.z>=.5f) ||
           (pass==1 && (f.ground.empty() || f.scene.limits.w>=.5f))) return;
        UseProgram(prog.id);BindVertexArray(vaos[Meshes]);
        // Off-screen casters may still contribute shadows and reflections.
        const bool camera=pass==SceneTarget;
        const auto count=camera?batches.groups.size():batches.casters.size();
        for(size_t i=0;i<count;++i) {
            const auto& group=batches.groups[camera?i:batches.casters[i]];
            const auto n=GLsizei(camera?group.visible:group.count);
            if(!n) continue;
            const auto* offset=reinterpret_cast<const void*>(size_t(group.mesh.firstIndex)*sizeof(uint32_t));
#ifdef __APPLE__
            // GL 4.1 has no base-instance draws. Rebase the five streams together.
            modelLayout(group.first);
            glDrawElementsInstanced(GL_TRIANGLES,group.mesh.indexCount,GL_UNSIGNED_INT,offset,n);
#else
            DrawElementsInstancedBaseInstance(GL_TRIANGLES,group.mesh.indexCount,GL_UNSIGNED_INT,offset,n,GLuint(group.first));
#endif
        }
    }
    void postprocess(const Frame& f) {
        const Program* programs[]{&ambient,&bloom,&bloom,&finish};
        glDisable(GL_DEPTH_TEST);
        BindVertexArray(vaos[Empty]);
        for(const auto& pass:post::passes(f.scene,full(),full())) {
            const auto& prog=*programs[int(pass.shader)];
            const auto size=post::extent(pass.target,full());
            const bool add=pass.shader==post::Shader::Widen, last=pass.target==post::Display;
            BindFramebuffer(fb,last && samples>1?interfaceTarget:postTargets[pass.target]);
            glViewport(0,0,size.width,size.height);
            const auto source=[&](GLenum unit,int image) {
                ActiveTexture(unit);
                glBindTexture(tex,image==post::Scene?maps[4]:postMaps[image]);
            };
            if(last) {source(0x84c1,post::Bloom);source(0x84c2,post::Shade);}
            source(0x84c0,pass.source);
            if(add) {glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);}
            UseProgram(prog.id);
            Uniform4fv(prog.step,1,&pass.params.step.x);
            Uniform4fv(prog.tune,1,&pass.params.tune.x);
            glDrawArrays(GL_TRIANGLES,0,3);
            if(add) glDisable(GL_BLEND);
        }
    }
    DrawResult draw(const Frame& f,const std::filesystem::path& path) override {
        activate();
        auto view=f.scene;
        const int width=int(view.viewport.x),height=int(view.viewport.y);
        if(width<=0 || height<=0)return DrawResult::Skipped;
        if(w!=width || h!=height) {
#ifdef __APPLE__
            if(!hidden) [context update];
#endif
            w=width;h=height;
            gpuLog(std::format("OpenGL: resizing to {}x{} + reflection",w,h));
            target(1,(w+1)/2,(h+1)/2);sceneTarget();
        }
        BindBuffer(uniformBuffer,buffers[3]);BufferData(uniformBuffer,sizeof(view),&view,0x88e0);
        BindBufferBase(uniformBuffer,0,buffers[3]);
        const Vec4 empty{};
        const auto marks=f.ground.empty()?&empty:f.ground.data();
#ifdef __APPLE__
        check(f.ground.size()<=size_t(maxGrid),"terrain data exceeds texture buffer limit");
        ActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_BUFFER,grid);
        BindBuffer(GL_TEXTURE_BUFFER,buffers[4]);
        BufferData(GL_TEXTURE_BUFFER,std::max<size_t>(16,f.ground.size()*sizeof(Vec4)),
            marks,GL_STREAM_DRAW);
        glTexBuffer(GL_TEXTURE_BUFFER,GL_RGBA32F,buffers[4]);
#else
        constexpr GLenum storage=0x90d2;
        BindBuffer(storage,buffers[4]);BufferData(storage,std::max<size_t>(16,f.ground.size()*sizeof(Vec4)),
            marks,0x88e0);
        BindBufferBase(storage,3,buffers[4]);
#endif
        batches.prepare(f);
        BindBuffer(array,instanceBuffer);
        if(!batches.instances.empty())
            BufferData(array,batches.instances.size()*sizeof(ModelInstance),batches.instances.data(),0x88e0);
        glEnable(GL_DEPTH_TEST);glEnable(GL_POLYGON_OFFSET_FILL);
        objects(f,shadow,0,shadowSize,shadowSize);
        glDisable(GL_POLYGON_OFFSET_FILL);objects(f,reflection,1,(w+1)/2,(h+1)/2);
        ActiveTexture(0x84c1);glBindTexture(tex,maps[0]);
        ActiveTexture(0x84c4);glBindTexture(tex,maps[3]);
        ActiveTexture(0x84c7);glBindTexture(tex,finishMap);
        objects(f,scene,2,w,h);
        if(!f.particles.empty()) {
            glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
            // Alpha of the scene is the height of the opaque surface.
            glDepthMask(GL_FALSE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
            BindVertexArray(vaos[Effects]);BindBuffer(array,buffers[5]);
            BufferData(array,f.particles.size()*sizeof(Particle),f.particles.data(),0x88e0);
            UseProgram(sprite.id);DrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,int(f.particles.size()));
            glDepthMask(GL_TRUE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
            glDisable(GL_BLEND);
        }
        if(samples>1) {
            BindFramebuffer(drawFB,resolved);
            BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        }
        postprocess(f);
        if(!f.overlay.empty()) {
            glEnable(GL_BLEND);
            BlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
            ActiveTexture(0x84c2);glBindTexture(tex,maps[5]);
            BindVertexArray(vaos[Overlay]);BindBuffer(array,buffers[2]);
            BufferData(array,f.overlay.size()*sizeof(OverlayVertex),f.overlay.data(),0x88e0);
            UseProgram(hud.id);glDrawArrays(GL_TRIANGLES,0,int(f.overlay.size()));
            glDisable(GL_BLEND);
        }
        // Resolve once, without flipping. Both the screen and glReadPixels
        // consume the same single-sample color attachment.
        if(samples>1) {
            BindFramebuffer(readFB,interfaceTarget);
            BindFramebuffer(drawFB,postTargets[post::Display]);
            BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        }
        BindFramebuffer(readFB,postTargets[post::Display]);
        if(!hidden) {
            BindFramebuffer(drawFB,0);
            BlitFramebuffer(0,0,w,h,0,h,w,0,GL_COLOR_BUFFER_BIT,GL_NEAREST);
#ifdef __APPLE__
            [context flushBuffer];
#else
            if(!SwapBuffers(dc)) {
                const auto error=GetLastError();
                activate();
                checked("presentation");
                if(error==ERROR_INVALID_HANDLE || error==ERROR_DC_NOT_FOUND)
                    throw DeviceLost("OpenGL: presentation DC lost");
                throw std::runtime_error(std::format("OpenGL: SwapBuffers failed (Win32 {})",error));
            }
#endif
        }
        checked("drawing");
        if(!path.empty()) {
            std::vector<unsigned char> data(size_t(w)*h*4);
            glReadPixels(0,0,w,h,0x80e1,GL_UNSIGNED_BYTE,data.data());
            checked("readback");
            try {savePng(path,w,h,data.data());}catch(...) {if(hidden)throw;return DrawResult::CaptureFailed;}
        }
        return DrawResult::Presented;
    }
    std::string gpuName() const override {
        if(!w) return "OpenGL | "+device;
        return std::format("OpenGL | {} | {}x{}",device,w,h);
    }
};
}
std::unique_ptr<Backend> makeGL(const DeviceRequest& r,const Atlas& atlas) {
    auto gl=std::make_unique<GL>();
    gl->init(r,atlas);
    return gl;
}
} // namespace tc
