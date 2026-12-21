#include "render_plan.hpp"

// GPU-only multisample resolve, separable Lanczos2 reduction and output-scale
// contrast-adaptive sharpening. HUD is submitted afterward at output resolution.
class RenderTarget {
    PFNGLGENFRAMEBUFFERSPROC genFbo_{};PFNGLBINDFRAMEBUFFERPROC bindFbo_{};
    PFNGLDELETEFRAMEBUFFERSPROC deleteFbo_{};PFNGLCHECKFRAMEBUFFERSTATUSPROC status_{};
    PFNGLFRAMEBUFFERTEXTURE2DPROC attachTexture_{};PFNGLGENRENDERBUFFERSPROC genRbo_{};
    PFNGLBINDRENDERBUFFERPROC bindRbo_{};PFNGLRENDERBUFFERSTORAGEPROC storage_{};
    PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC storageMs_{};PFNGLFRAMEBUFFERRENDERBUFFERPROC attachRbo_{};
    PFNGLDELETERENDERBUFFERSPROC deleteRbo_{};PFNGLBLITFRAMEBUFFERPROC blit_{};
    PFNGLACTIVETEXTUREPROC activeTexture_{};PFNGLUNIFORM2FPROC uniform2_{};PFNGLUNIFORM1FPROC uniform1_{};
    GLuint scene_{},resolve_{},horizontal_{},filtered_{},color_{},depth_{},resolvedTex_{},horizontalTex_{},filteredTex_{},program_{},vao_{};
    int requestW_{},requestH_{},requestScale_{},requestSamples_{};lp::RenderPlan plan_;
    bool loaded_{};
    template<class T> static T proc(const char* name){auto pointer=reinterpret_cast<T>(SDL_GL_GetProcAddress(name));if(!pointer)throw std::runtime_error(std::string("Missing OpenGL function ")+name);return pointer;}
    void load(){if(loaded_)return;
        genFbo_=proc<PFNGLGENFRAMEBUFFERSPROC>("glGenFramebuffers");bindFbo_=proc<PFNGLBINDFRAMEBUFFERPROC>("glBindFramebuffer");
        deleteFbo_=proc<PFNGLDELETEFRAMEBUFFERSPROC>("glDeleteFramebuffers");status_=proc<PFNGLCHECKFRAMEBUFFERSTATUSPROC>("glCheckFramebufferStatus");
        attachTexture_=proc<PFNGLFRAMEBUFFERTEXTURE2DPROC>("glFramebufferTexture2D");genRbo_=proc<PFNGLGENRENDERBUFFERSPROC>("glGenRenderbuffers");
        bindRbo_=proc<PFNGLBINDRENDERBUFFERPROC>("glBindRenderbuffer");storage_=proc<PFNGLRENDERBUFFERSTORAGEPROC>("glRenderbufferStorage");
        storageMs_=proc<PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC>("glRenderbufferStorageMultisample");attachRbo_=proc<PFNGLFRAMEBUFFERRENDERBUFFERPROC>("glFramebufferRenderbuffer");
        deleteRbo_=proc<PFNGLDELETERENDERBUFFERSPROC>("glDeleteRenderbuffers");blit_=proc<PFNGLBLITFRAMEBUFFERPROC>("glBlitFramebuffer");
        activeTexture_=proc<PFNGLACTIVETEXTUREPROC>("glActiveTexture");uniform2_=proc<PFNGLUNIFORM2FPROC>("glUniform2f");uniform1_=proc<PFNGLUNIFORM1FPROC>("glUniform1f");
        const char* vertex=R"(#version 330 core
out vec2 uv;void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);uv=p;gl_Position=vec4(p*2-1,0,1);})";
        const char* fragment=R"(#version 330 core
in vec2 uv;out vec4 result;uniform sampler2D image;uniform vec2 destinationSize,axis;uniform float sharpen;
float lanczos(float x){x=abs(x);if(x<0.00001)return 1.;if(x>=2.)return 0.;float p=3.14159265359*x;return sin(p)*sin(p*.5)/(p*p*.5);}
void main(){vec2 size=vec2(textureSize(image,0));
if(axis.x+axis.y>0.){float ratio=dot(size/destinationSize,axis);vec2 center=uv*size-.5;float fraction=fract(dot(center,axis));vec4 sum=vec4(0);float total=0.;
for(int i=-8;i<=8;i++){float offset=float(i)-fraction;float weight=lanczos(offset/ratio);if(weight==0.)continue;sum+=texture(image,(center+axis*offset+.5)/size)*weight;total+=weight;}result=sum/max(total,.00001);return;}
vec4 c=texture(image,uv);if(sharpen<=0.){result=c;return;}vec2 d=1./size;
vec3 l=texture(image,uv-vec2(d.x,0)).rgb,r=texture(image,uv+vec2(d.x,0)).rgb,u=texture(image,uv+vec2(0,d.y)).rgb,b=texture(image,uv-vec2(0,d.y)).rgb;
vec3 lo=min(c.rgb,min(min(l,r),min(u,b))),hi=max(c.rgb,max(max(l,r),max(u,b)));float adaptive=1./(1.+4.*dot(hi-lo,vec3(.333333)));
result=vec4(clamp(c.rgb+(c.rgb-(l+r+u+b)*.25)*sharpen*.75*adaptive,lo,hi),c.a);})";
        auto v=shader(GL_VERTEX_SHADER,vertex),f=shader(GL_FRAGMENT_SHADER,fragment);program_=createProgram();attachShader(program_,v);attachShader(program_,f);linkProgram(program_);deleteShader(v);deleteShader(f);
        auto get=proc<PFNGLGETPROGRAMIVPROC>("glGetProgramiv");GLint linked{};get(program_,GL_LINK_STATUS,&linked);if(!linked)throw std::runtime_error("Postprocess shader link failed");
        genVertexArrays(1,&vao_);loaded_=true;
    }
    void releaseTargets(){
        for(auto value:{scene_,resolve_,horizontal_,filtered_})if(value)deleteFbo_(1,&value);
        for(auto value:{color_,depth_})if(value)deleteRbo_(1,&value);
        for(auto value:{resolvedTex_,horizontalTex_,filteredTex_})if(value)glDeleteTextures(1,&value);
        scene_=resolve_=horizontal_=filtered_=color_=depth_=resolvedTex_=horizontalTex_=filteredTex_=0;
    }
    GLuint texture(int width,int height){GLuint value;glGenTextures(1,&value);glBindTexture(GL_TEXTURE_2D,value);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_BASE_LEVEL,0);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,0);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);return value;
    }
    void target(GLuint& framebuffer,GLuint texture){genFbo_(1,&framebuffer);bindFbo_(GL_FRAMEBUFFER,framebuffer);attachTexture_(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);}
    bool allocate(int outputW,int outputH){
        while(glGetError()!=GL_NO_ERROR){};
        resolvedTex_=texture(plan_.width,plan_.height);
        if(plan_.samples){target(resolve_,resolvedTex_);if(status_(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return false;
            genFbo_(1,&scene_);bindFbo_(GL_FRAMEBUFFER,scene_);genRbo_(1,&color_);bindRbo_(GL_RENDERBUFFER,color_);
            storageMs_(GL_RENDERBUFFER,plan_.samples,GL_RGBA8,plan_.width,plan_.height);attachRbo_(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,color_);
        }else target(scene_,resolvedTex_);
        genRbo_(1,&depth_);bindRbo_(GL_RENDERBUFFER,depth_);
        if(plan_.samples)storageMs_(GL_RENDERBUFFER,plan_.samples,GL_DEPTH_COMPONENT24,plan_.width,plan_.height);else storage_(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,plan_.width,plan_.height);
        attachRbo_(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depth_);if(status_(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return false;
        if(plan_.scale>1){horizontalTex_=texture(outputW,plan_.height);target(horizontal_,horizontalTex_);if(status_(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return false;
            filteredTex_=texture(outputW,outputH);target(filtered_,filteredTex_);if(status_(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return false;}
        return glGetError()==GL_NO_ERROR;
    }
    void pass(GLuint framebuffer,GLuint image,int x,int y,int width,int height,float ax,float ay,float strength){
        bindFbo_(GL_FRAMEBUFFER,framebuffer);glViewport(x,y,width,height);glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        useProgram(program_);activeTexture_(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,image);uniform1i(getUniformLocation(program_,"image"),0);
        uniform2_(getUniformLocation(program_,"destinationSize"),static_cast<float>(width),static_cast<float>(height));uniform2_(getUniformLocation(program_,"axis"),ax,ay);uniform1_(getUniformLocation(program_,"sharpen"),strength);
        bindVertexArray(vao_);glDrawArrays(GL_TRIANGLES,0,3);
    }
public:
    const lp::RenderPlan& plan()const{return plan_;}
    void begin(int width,int height,int scale,int samples,std::ostream& log){load();
        if(width!=requestW_||height!=requestH_||scale!=requestScale_||samples!=requestSamples_){
            releaseTargets();GLint maximum{},rboMaximum{},maxSamples{};glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maximum);glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE,&rboMaximum);glGetIntegerv(GL_MAX_SAMPLES,&maxSamples);
            std::uint64_t budget=0;auto stringi=proc<PFNGLGETSTRINGIPROC>("glGetStringi");GLint count{};glGetIntegerv(GL_NUM_EXTENSIONS,&count);
            for(int i=0;i<count;i++)if(std::string(reinterpret_cast<const char*>(stringi(GL_EXTENSIONS,i)))=="GL_NVX_gpu_memory_info"){
                GLint available{};glGetIntegerv(0x9049,&available);if(available>0)budget=static_cast<std::uint64_t>(available)*1024*3/4;break;}
            bool ready=false;
            for(int level=scale;level>=1;level--){
                try{plan_=lp::renderPlan(width,height,level,samples,std::min(maximum,rboMaximum),maxSamples,budget);}catch(const std::exception&){continue;}
                if(allocate(width,height)){ready=true;break;}releaseTargets();log<<"Framebuffer allocation failed at "<<plan_.scale<<"x; trying lower scale\n";
                level=plan_.scale;
            }
            if(!ready&&samples){plan_=lp::renderPlan(width,height,1,0,std::min(maximum,rboMaximum),maxSamples,budget);ready=allocate(width,height);}
            if(!ready)throw std::runtime_error("GPU cannot allocate output framebuffer; lower resolution or use safe mode");
            requestW_=width;requestH_=height;requestScale_=scale;requestSamples_=samples;
            log<<"Render target: output="<<width<<'x'<<height<<" requestedScale="<<scale<<" effectiveScale="<<plan_.scale<<" internal="<<plan_.width<<'x'<<plan_.height<<" MSAA="<<plan_.samples<<" estimatedBytes="<<plan_.bytes<<" VRAMBudget="<<budget<<'\n';log.flush();
        }
        bindFbo_(GL_FRAMEBUFFER,scene_);glViewport(0,0,plan_.width,plan_.height);glDepthMask(GL_TRUE);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    }
    void finish(lp::Rect viewport,int sharpen){
        if(plan_.samples){bindFbo_(GL_READ_FRAMEBUFFER,scene_);bindFbo_(GL_DRAW_FRAMEBUFFER,resolve_);blit_(0,0,plan_.width,plan_.height,0,0,plan_.width,plan_.height,GL_COLOR_BUFFER_BIT,GL_NEAREST);}
        GLuint image=resolvedTex_;
        if(plan_.scale>1){pass(horizontal_,image,0,0,requestW_,plan_.height,1,0,0);pass(filtered_,horizontalTex_,0,0,requestW_,requestH_,0,1,0);image=filteredTex_;}
        pass(0,image,viewport.x,viewport.y,viewport.width,viewport.height,0,0,std::clamp(sharpen,0,100)/100.f);
    }
    void release(){if(!loaded_)return;releaseTargets();if(vao_)deleteVertexArrays(1,&vao_);if(program_)deleteProgram(program_);vao_=program_=0;loaded_=false;}
    ~RenderTarget(){release();}
};
