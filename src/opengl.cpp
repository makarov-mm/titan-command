#ifdef __APPLE__
#import <Cocoa/Cocoa.h>
#include <OpenGL/gl3.h>
#else
#include <windows.h>
#include <gl/GL.h>
#endif
#include "backend.hpp"
#include "glsl.hpp"
#include <format>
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
void checked(const char* stage) {
    if(const auto e=glGetError()) throw std::runtime_error(std::format("GL error 0x{:04x} {}",e,stage));
}
#define GL_API(X) \
 X(void,GenVertexArrays,int,GLuint*) X(void,BindVertexArray,GLuint) \
 X(void,EnableVertexAttribArray,GLuint) X(void,VertexAttribPointer,GLuint,int,GLenum,GLboolean,int,const void*) \
 X(void,GenBuffers,int,GLuint*) X(void,BindBuffer,GLenum,GLuint) X(void,BufferData,GLenum,ptrdiff_t,const void*,GLenum) X(void,BindBufferBase,GLenum,GLuint,GLuint) \
 X(GLuint,CreateShader,GLenum) X(void,ShaderSource,GLuint,int,const char*const*,const int*) X(void,CompileShader,GLuint) X(void,GetShaderiv,GLuint,GLenum,int*) X(void,GetShaderInfoLog,GLuint,int,int*,char*) X(void,DeleteShader,GLuint) \
 X(GLuint,CreateProgram) X(void,AttachShader,GLuint,GLuint) X(void,LinkProgram,GLuint) X(void,UseProgram,GLuint) X(void,GetProgramiv,GLuint,GLenum,int*) X(void,GetProgramInfoLog,GLuint,int,int*,char*) \
 X(int,GetUniformLocation,GLuint,const char*) X(void,UniformMatrix4fv,int,int,GLboolean,const float*) X(void,Uniform4fv,int,int,const float*) \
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
#endif
    bool hidden{};
    GLuint vaos[2]{},buffers[5]{},targets[3]{},maps[6]{};
    GLuint multi[2]{},resolved{};
    int w{},h{},supported{},samples=1;
    std::string device;
    struct Program {GLuint id{}; int model{},params{};};
    Program shadow,reflection,scene,hud;
    ~GL() override {
#ifdef __APPLE__
        if(context && NSOpenGLContext.currentContext==context) [NSOpenGLContext clearCurrentContext];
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
    template<class T> void load(T& fn,const char* name) {
        const auto p=wglGetProcAddress(name);
        check(uintptr_t(p)>3 && uintptr_t(p)!=UINTPTR_MAX,name);
        static_assert(sizeof(p)==sizeof(fn));
        std::memcpy(&fn,&p,sizeof(p));
    }
#endif
    Program program(const char* name,const char* vs,const char* ps=nullptr) {
        gpuLog(std::string("OpenGL: compiling ")+name);
        const GLuint p=CreateProgram();
        char log[4096]{};
        int ok{};
        auto stage=[&](GLenum type,const char* code) {
            const auto shader=CreateShader(type);
            ShaderSource(shader,1,&code,nullptr);
            CompileShader(shader);GetShaderiv(shader,0x8b81,&ok);
            if(!ok) {GetShaderInfoLog(shader,sizeof(log),nullptr,log); check(false,std::string(name)+" "+log);}
            AttachShader(p,shader);DeleteShader(shader);
        };
        stage(0x8b31,vs);
#ifdef __APPLE__
        // Apple's core profile requires a fragment stage for depth-only draws.
        if(!ps) ps="#version 410 core\nvoid main(){}";
#endif
        if(ps) stage(0x8b30,ps);
        LinkProgram(p);GetProgramiv(p,0x8b82,&ok);
        if(!ok) {GetProgramInfoLog(p,sizeof(log),nullptr,log);check(false,log);}
#ifdef __APPLE__
        UseProgram(p);
        glUniform1i(GetUniformLocation(p,"shadow"),1);
        glUniform1i(GetUniformLocation(p,"atlas"),2);
        glUniform1i(GetUniformLocation(p,"groundGrid"),3);
        glUniform1i(GetUniformLocation(p,"mirrorImage"),4);
#endif
        return {p,GetUniformLocation(p,"obj.model"),GetUniformLocation(p,"obj.params")};
    }
    static void texture(GLuint id,int x,int y,bool depth,const void* source=nullptr) {
        glBindTexture(tex,id);
        glTexImage2D(tex,0,depth?depth32:GL_RGBA8,x,y,0,depth?GL_DEPTH_COMPONENT:GL_RGBA,
            depth?GL_FLOAT:GL_UNSIGNED_BYTE,source);
        for(auto mode:{GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER})glTexParameteri(tex,mode,depth?GL_NEAREST:GL_LINEAR);
        for(auto mode:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T})glTexParameteri(tex,mode,0x812f);
    }
    void target(int i,int x,int y) {
        BindFramebuffer(fb,targets[i]);
        texture(maps[i],x,y,true);
        FramebufferTexture2D(fb,zbuffer,tex,maps[i],0);
        if(i) {
            texture(maps[i+2],x,y,false);
            FramebufferTexture2D(fb,colour,tex,maps[i+2],0);
        } else {glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);}
        check(CheckFramebufferStatus(fb)==0x8cd5,"incomplete framebuffer");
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
    void sceneTarget() {
        // Release both large attachments before allocating their replacements.
        BindFramebuffer(fb,targets[2]);
        if(samples>1)DeleteRenderbuffers(2,multi);
        else if(supported && w>0 && glIsTexture(maps[2])) {
            // Release the single-sample depth storage before retrying MSAA.
            glDeleteTextures(1,&maps[2]);
            glGenTextures(1,&maps[2]);
        }
        samples=1;
        if(supported) {
            BindFramebuffer(fb,resolved);
            texture(maps[4],w,h,false);
            FramebufferTexture2D(fb,colour,tex,maps[4],0);
            check(CheckFramebufferStatus(fb)==0x8cd5,"incomplete resolve target");
            checked("preparing resolve target");
            BindFramebuffer(fb,targets[2]);
            for(const int n:{4,2}) {
                if(!(supported&n))continue;
                GenRenderbuffers(2,multi);
                for(int i=0;i<2;++i) {
                    BindRenderbuffer(renderbuffer,multi[i]);
                    RenderbufferStorageMultisample(renderbuffer,n,i?depth32:GL_RGBA8,w,h);
                    FramebufferRenderbuffer(fb,i?zbuffer:colour,renderbuffer,multi[i]);
                }
                const auto status=CheckFramebufferStatus(fb);
                const auto error=glGetError();
                if(error) while(glGetError()!=GL_NO_ERROR) {}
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
        gpuLog(std::format("OpenGL: scene and HUD {}x samples at {}x{}",samples,w,h));
    }
    void attribute(int slot,int dim,int type,int stride,size_t offset) {
        EnableVertexAttribArray(slot);
        VertexAttribPointer(slot,dim,type,type==GL_FLOAT?GL_FALSE:GL_TRUE,stride,reinterpret_cast<void*>(offset));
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
        const int pixel=ChoosePixelFormat(dc,&pf);
        check(pixel && SetPixelFormat(dc,pixel,&pf),"no double buffered format");
        context=wglCreateContext(dc);
        check(context && wglMakeCurrent(dc,context),"context initialization failed");
        using Modern=HGLRC(WINAPI*)(HDC,HGLRC,const int*);
        Modern modern{};load(modern,"wglCreateContextAttribsARB");
        const int attrs[]={0x2091,4,0x2092,3,0x9126,1,0};
        auto core=modern(dc,nullptr,attrs);
        check(core!=nullptr,"4.3 core required");
        wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);context=core;
        check(wglMakeCurrent(dc,context)!=0,"cannot activate core context");
        load(GetInternalformativ,"glGetInternalformativ");
#define GET(ret,name,...) load(name,"gl" #name);
        GL_API(GET)
#undef GET
#endif
        check(glGetString(GL_RENDERER)!=nullptr,"no current renderer");
        device=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        gpuLog("OpenGL: "+device+" "+reinterpret_cast<const char*>(glGetString(GL_VERSION)));
#undef GL_API
        shadow=program("shadow",glsl::shadow_vert);
        reflection=program("reflection",glsl::reflection_vert,glsl::reflection_frag);
        scene=program("scene",glsl::scene_vert,glsl::scene_frag);
        hud=program("HUD",glsl::hud_vert,glsl::hud_frag);
        GenVertexArrays(2,vaos);GenBuffers(5,buffers);GenFramebuffers(3,targets);glGenTextures(6,maps);
        if(!r.lite)supported=sampleMask(GL_RGBA8)&sampleMask(depth32);
        if(supported) {
            GenFramebuffers(1,&resolved);
            glEnable(0x809d); // GL_MULTISAMPLE
        }
        BindVertexArray(vaos[0]);BindBuffer(array,buffers[0]);BindBuffer(element,buffers[1]);
        attribute(0,3,GL_FLOAT,32,0);attribute(1,4,GL_SHORT,32,12);
        attribute(2,2,GL_FLOAT,32,20);attribute(3,4,GL_UNSIGNED_BYTE,32,28);
        BindVertexArray(vaos[1]);BindBuffer(array,buffers[2]);
        attribute(0,2,GL_FLOAT,20,0);attribute(1,2,GL_FLOAT,20,8);attribute(2,4,GL_UNSIGNED_BYTE,20,16);
        texture(maps[5],Atlas::width,Atlas::height,false,atlas.pixels.data());
        target(0,shadowSize,shadowSize);
        glClearDepth(0);glDepthFunc(GL_GEQUAL);
        glPolygonOffset(-1.8f,-1.25f);
        BlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        checked("initialization");
        gpuLog("OpenGL: shaders, HUD and 3072 shadow ready");
    }
    void upload(const MeshData& mesh) override {
        check(!mesh.vertices.empty() && !mesh.indices.empty(),"empty geometry");
        BindVertexArray(vaos[0]);
        BindBuffer(array,buffers[0]);BufferData(array,mesh.vertices.size()*sizeof(titan::Vertex),mesh.vertices.data(),0x88e4);
        BindBuffer(element,buffers[1]);BufferData(element,mesh.indices.size()*4,mesh.indices.data(),0x88e4);
        checked("geometry upload");
    }
    void objects(const Frame& f,Program prog,int pass,int x,int y) {
        BindFramebuffer(fb,targets[pass]);
        glViewport(0,0,x,y);
        if(pass==1)glClearColor(0,0,0,0);
        if(pass==2)glClearColor(.09f,.19f,.24f,1);
        glClear(pass?GL_DEPTH_BUFFER_BIT|GL_COLOR_BUFFER_BIT:GL_DEPTH_BUFFER_BIT);
        if(pass==1 && f.ground.empty())return;
        UseProgram(prog.id);BindVertexArray(vaos[0]);
        for(const auto& d:f.draws) {
            if(pass!=2 && !d.shadow)continue;
            UniformMatrix4fv(prog.model,1,GL_FALSE,&d.model.col[0].x);
            if(prog.params>=0)Uniform4fv(prog.params,1,&d.params.x);
            glDrawElements(GL_TRIANGLES,d.mesh.indexCount,GL_UNSIGNED_INT,reinterpret_cast<void*>(size_t(d.mesh.firstIndex)*4));
        }
    }
    DrawResult draw(const Frame& f,const std::filesystem::path& path) override {
#ifdef __APPLE__
        if(NSOpenGLContext.currentContext!=context) [context makeCurrentContext];
#endif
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
        if(!f.ground.empty())view.reconnaissance={f.ground.front().z,f.ground.front().w,0,0};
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
        glEnable(GL_DEPTH_TEST);glEnable(GL_POLYGON_OFFSET_FILL);
        objects(f,shadow,0,shadowSize,shadowSize);
        glDisable(GL_POLYGON_OFFSET_FILL);objects(f,reflection,1,(w+1)/2,(h+1)/2);
        ActiveTexture(0x84c1);glBindTexture(tex,maps[0]);
        ActiveTexture(0x84c4);glBindTexture(tex,maps[3]);
        ActiveTexture(0x84c2);glBindTexture(tex,maps[5]);
        objects(f,scene,2,w,h);
        if(!f.overlay.empty()) {
            glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);
            BindVertexArray(vaos[1]);BindBuffer(array,buffers[2]);
            BufferData(array,f.overlay.size()*sizeof(OverlayVertex),f.overlay.data(),0x88e0);
            UseProgram(hud.id);glDrawArrays(GL_TRIANGLES,0,int(f.overlay.size()));
            glDisable(GL_BLEND);
        }
        // Resolve once, without flipping. Both the screen and glReadPixels
        // consume the same single-sample color attachment.
        if(samples>1) {
            BindFramebuffer(drawFB,resolved);
            BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
            BindFramebuffer(readFB,resolved);
        }
        if(!hidden) {
            BindFramebuffer(drawFB,0);
            BlitFramebuffer(0,0,w,h,0,h,w,0,GL_COLOR_BUFFER_BIT,GL_NEAREST);
#ifdef __APPLE__
            [context flushBuffer];
#else
            check(SwapBuffers(dc)!=0,"SwapBuffers failed");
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
