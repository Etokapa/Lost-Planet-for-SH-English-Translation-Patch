#include "core.hpp"
#include "mission.hpp"
#include "skeleton.hpp"
#include "topology.hpp"
#include "campaign.hpp"
#include "audio.hpp"
#include "sound_bank.hpp"
#include "desktop_input.hpp"
#include "input_panel.hpp"
#include "gamepad_haptics.hpp"
#include "local_seats.hpp"
#include "texture_pack.hpp"
#include "world_presentation.hpp"
#include "native_session.hpp"
#include "native_transport.hpp"
#include "native_server.hpp"
#include "prediction.hpp"
#include "records.hpp"
#include "diagnostics.hpp"
#include "locale.hpp"
#include "input_tape.hpp"
#include "profile.hpp"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_opengl_glext.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_opengl3.h>
#include "fixture_click.hpp"
#include <array>
#include <deque>
#include <chrono>
#include <cmath>
#include <fstream>
#include <set>
#include <iostream>
#include <thread>
#include <cstdlib>
#include <random>
#include <algorithm>
#include <memory>
#include <utility>

namespace fs=std::filesystem;
using Time=std::chrono::steady_clock;
struct Vertex { float x,y,z,u,v,r,g,b,a; };
static PFNGLCREATESHADERPROC createShader;
static PFNGLSHADERSOURCEPROC shaderSource;
static PFNGLCOMPILESHADERPROC compileShader;
static PFNGLGETSHADERIVPROC getShaderiv;
static PFNGLGETSHADERINFOLOGPROC getShaderInfoLog;
static PFNGLCREATEPROGRAMPROC createProgram;
static PFNGLATTACHSHADERPROC attachShader;
static PFNGLLINKPROGRAMPROC linkProgram;
static PFNGLUSEPROGRAMPROC useProgram;
static PFNGLGENBUFFERSPROC genBuffers;
static PFNGLBINDBUFFERPROC bindBuffer;
static PFNGLBUFFERDATAPROC bufferData;
static PFNGLBUFFERSUBDATAPROC bufferSubData;
static PFNGLGENVERTEXARRAYSPROC genVertexArrays;
static PFNGLBINDVERTEXARRAYPROC bindVertexArray;
static PFNGLENABLEVERTEXATTRIBARRAYPROC enableVertexAttribArray;
static PFNGLVERTEXATTRIBPOINTERPROC vertexAttribPointer;
static PFNGLGETUNIFORMLOCATIONPROC getUniformLocation;
static PFNGLUNIFORMMATRIX4FVPROC uniformMatrix4fv;
static PFNGLUNIFORM1IPROC uniform1i;
static PFNGLUNIFORM2FPROC uniform2f;
static PFNGLUNIFORM3FPROC uniform3f;
static PFNGLBLENDCOLORPROC blendColor;
static PFNGLBLENDEQUATIONPROC blendEquation;
static PFNGLDELETEPROGRAMPROC deleteProgram;
static PFNGLDELETESHADERPROC deleteShader;
static PFNGLDELETEBUFFERSPROC deleteBuffers;
static PFNGLDELETEVERTEXARRAYSPROC deleteVertexArrays;
static void loadGL() {
#define LOAD(name,type,glname) name=reinterpret_cast<type>(SDL_GL_GetProcAddress(glname)); if(!name)throw std::runtime_error("Missing OpenGL function " glname)
    LOAD(createShader,PFNGLCREATESHADERPROC,"glCreateShader");LOAD(shaderSource,PFNGLSHADERSOURCEPROC,"glShaderSource");
    LOAD(compileShader,PFNGLCOMPILESHADERPROC,"glCompileShader");LOAD(getShaderiv,PFNGLGETSHADERIVPROC,"glGetShaderiv");
    LOAD(getShaderInfoLog,PFNGLGETSHADERINFOLOGPROC,"glGetShaderInfoLog");LOAD(createProgram,PFNGLCREATEPROGRAMPROC,"glCreateProgram");
    LOAD(attachShader,PFNGLATTACHSHADERPROC,"glAttachShader");LOAD(linkProgram,PFNGLLINKPROGRAMPROC,"glLinkProgram");
    LOAD(useProgram,PFNGLUSEPROGRAMPROC,"glUseProgram");LOAD(genBuffers,PFNGLGENBUFFERSPROC,"glGenBuffers");
    LOAD(bindBuffer,PFNGLBINDBUFFERPROC,"glBindBuffer");LOAD(bufferData,PFNGLBUFFERDATAPROC,"glBufferData");
    LOAD(bufferSubData,PFNGLBUFFERSUBDATAPROC,"glBufferSubData");
    LOAD(genVertexArrays,PFNGLGENVERTEXARRAYSPROC,"glGenVertexArrays");LOAD(bindVertexArray,PFNGLBINDVERTEXARRAYPROC,"glBindVertexArray");
    LOAD(enableVertexAttribArray,PFNGLENABLEVERTEXATTRIBARRAYPROC,"glEnableVertexAttribArray");
    LOAD(vertexAttribPointer,PFNGLVERTEXATTRIBPOINTERPROC,"glVertexAttribPointer");
    LOAD(getUniformLocation,PFNGLGETUNIFORMLOCATIONPROC,"glGetUniformLocation");
    LOAD(uniformMatrix4fv,PFNGLUNIFORMMATRIX4FVPROC,"glUniformMatrix4fv");LOAD(uniform1i,PFNGLUNIFORM1IPROC,"glUniform1i");
    LOAD(uniform2f,PFNGLUNIFORM2FPROC,"glUniform2f");LOAD(uniform3f,PFNGLUNIFORM3FPROC,"glUniform3f");
    LOAD(blendColor,PFNGLBLENDCOLORPROC,"glBlendColor");LOAD(blendEquation,PFNGLBLENDEQUATIONPROC,"glBlendEquation");
    LOAD(deleteProgram,PFNGLDELETEPROGRAMPROC,"glDeleteProgram");LOAD(deleteShader,PFNGLDELETESHADERPROC,"glDeleteShader");
    LOAD(deleteBuffers,PFNGLDELETEBUFFERSPROC,"glDeleteBuffers");LOAD(deleteVertexArrays,PFNGLDELETEVERTEXARRAYSPROC,"glDeleteVertexArrays");
#undef LOAD
}
static GLuint shader(GLenum kind,const char* text) {
    auto id=createShader(kind);shaderSource(id,1,&text,nullptr);compileShader(id);
    GLint success;getShaderiv(id,GL_COMPILE_STATUS,&success);
    if(!success){char message[2048]{};getShaderInfoLog(id,2048,nullptr,message);throw std::runtime_error(message);}return id;
}
static GLuint program() {
    const char* vs="#version 330 core\nlayout(location=0)in vec3 pos;layout(location=1)in vec2 tex;layout(location=2)in vec4 color;uniform mat4 mvp;out vec2 uv;out vec4 tint;out float depth;void main(){gl_Position=mvp*vec4(pos,1);uv=tex;tint=color;depth=gl_Position.w;}";
    const char* fs="#version 330 core\nin vec2 uv;in vec4 tint;in float depth;uniform sampler2D image;uniform bool textured,premultiply,fogEnabled,additive,beaconTinted;uniform vec2 fogRange;uniform vec3 fogColor,beaconTint;out vec4 outColor;void main(){vec4 c=tint*(textured?texture(image,uv):vec4(1));if(c.a<0.01)discard;if(beaconTinted)c.rgb=max(c.r,max(c.g,c.b))*beaconTint;if(fogEnabled)c.rgb=mix(c.rgb,additive?vec3(0):fogColor,clamp((depth-fogRange.x)/max(1.,fogRange.y-fogRange.x),0.,1.));if(premultiply)c.rgb*=c.a;outColor=c;}";
    auto v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs),p=createProgram();
    attachShader(p,v);attachShader(p,f);linkProgram(p);deleteShader(v);deleteShader(f);return p;
}
static void configureBlend(GLuint program,int flags){
    int mode=flags&0x60;if(mode==0)mode=(flags&6)<<4;
    glEnable(GL_BLEND);blendEquation(GL_FUNC_ADD);uniform1i(getUniformLocation(program,"premultiply"),mode==32?1:0);
    uniform1i(getUniformLocation(program,"additive"),mode==64||mode==96);
    if(mode==32){blendColor(0,0,0,.5f);glBlendFunc(GL_CONSTANT_ALPHA,GL_ONE_MINUS_CONSTANT_ALPHA);}
    else if(mode==64)glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    else if(mode==96){blendEquation(GL_FUNC_REVERSE_SUBTRACT);glBlendFunc(GL_SRC_ALPHA,GL_ONE);}
    else glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
}
enum class SceneFogPass { Geometry,Effects };
static void configureSceneFog(GLuint program,const lp::Mission& mission,SceneFogPass pass){
    // DrawOnImain/DrawOnTutorial turn fog off after DrawField/DrawObj and
    // before DrawPurePrim/DrawAddEffect/DrawObjEff (including snow overlays).
    uniform1i(getUniformLocation(program,"fogEnabled"),pass==SceneFogPass::Geometry&&mission.fogStart!=0&&mission.fogEnd!=0);
    uniform2f(getUniformLocation(program,"fogRange"),static_cast<float>(mission.fogStart),static_cast<float>(mission.fogEnd));
    auto color=mission.fogColor;uniform3f(getUniformLocation(program,"fogColor"),((color>>16)&255)/255.f,((color>>8)&255)/255.f,(color&255)/255.f);
}
static lp::Json verifySceneFog(GLuint program){
    GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);glViewport(0,0,8,8);
    GLuint vao=0,vbo=0;genVertexArrays(1,&vao);genBuffers(1,&vbo);bindVertexArray(vao);bindBuffer(GL_ARRAY_BUFFER,vbo);
    const std::array<Vertex,6> vertices{{{-1,-1,0,0,0,1,64/255.f,0,1},{1,-1,0,0,0,1,64/255.f,0,1},{1,1,0,0,0,1,64/255.f,0,1},
        {-1,-1,0,0,0,1,64/255.f,0,1},{1,1,0,0,0,1,64/255.f,0,1},{-1,1,0,0,0,1,64/255.f,0,1}}};
    bufferData(GL_ARRAY_BUFFER,sizeof(vertices),vertices.data(),GL_STATIC_DRAW);
    enableVertexAttribArray(0);vertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
    enableVertexAttribArray(1);vertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(3*sizeof(float)));
    enableVertexAttribArray(2);vertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(5*sizeof(float)));
    useProgram(program);uniform1i(getUniformLocation(program,"textured"),0);glDisable(GL_DEPTH_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_DITHER);
    lp::Json cases=lp::Json::array();lp::Mission mission;mission.fogStart=100;mission.fogEnd=200;mission.fogColor=0x3366cc;
    auto sample=[&](const char* name,SceneFogPass pass,int depth,int blend,std::array<int,3> expected){
        configureSceneFog(program,mission,pass);configureBlend(program,blend);
        std::array<float,16> matrix{float(depth),0,0,0,0,float(depth),0,0,0,0,1,0,0,0,0,float(depth)};
        uniformMatrix4fv(getUniformLocation(program,"mvp"),1,GL_FALSE,matrix.data());glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
        glDrawArrays(GL_TRIANGLES,0,6);std::array<unsigned char,4> pixel{};glReadPixels(4,4,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel.data());
        for(int i=0;i<3;i++)if(std::abs(int(pixel[i])-expected[i])>1)throw std::runtime_error(std::string("Fog GPU color mismatch: ")+name);
        cases.push_back({{"name",name},{"rgb",{pixel[0],pixel[1],pixel[2]}},{"expectedRgb",expected}});
    };
    sample("geometry-before",SceneFogPass::Geometry,50,0,{255,64,0});
    sample("geometry-middle",SceneFogPass::Geometry,150,0,{153,83,102});
    sample("geometry-after",SceneFogPass::Geometry,250,0,{51,102,204});
    sample("effects-before",SceneFogPass::Effects,50,0,{255,64,0});
    sample("effects-middle",SceneFogPass::Effects,150,0,{255,64,0});
    sample("effects-after",SceneFogPass::Effects,250,0,{255,64,0});
    sample("geometry-additive",SceneFogPass::Geometry,250,64,{0,0,0});
    sample("effects-additive",SceneFogPass::Effects,250,64,{255,64,0});
    mission.fogStart=0;sample("disabled-start",SceneFogPass::Geometry,250,0,{255,64,0});
    mission.fogStart=100;mission.fogEnd=0;sample("disabled-end",SceneFogPass::Geometry,250,0,{255,64,0});
    mission.fogEnd=200;sample("next-geometry-pass",SceneFogPass::Geometry,250,0,{51,102,204});
    configureSceneFog(program,mission,SceneFogPass::Effects);configureBlend(program,0);bindVertexArray(0);bindBuffer(GL_ARRAY_BUFFER,0);
    deleteBuffers(1,&vbo);deleteVertexArrays(1,&vao);glEnable(GL_DITHER);glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    return {{"passed",true},{"cases",cases},{"windowedOnly",true},{"fixturePixelReadbackOnly",true},{"originalRuntimeCaptureComparison",false}};
}
static std::array<float,16> multiply(const std::array<float,16>& a,const std::array<float,16>& b){
    std::array<float,16> r{};for(int c=0;c<4;c++)for(int row=0;row<4;row++)for(int k=0;k<4;k++)r[c*4+row]+=a[k*4+row]*b[c*4+k];return r;
}
struct Model {
    GLuint vao{},vbo{};int count{};std::string key;
    struct Batch { int first{},count{},texture{},blend{};bool textured{},doubleSided{},wind{}; };
    std::vector<Batch> batches;std::vector<Vertex> vertices;std::vector<size_t> vertexIndices;
    std::vector<float> windBaseU;
    std::unique_ptr<lp::Skeleton> skeleton;lp::Json animation;
    void load(const fs::path& root,const lp::Json& entry,int tw,int th,bool normalize=true,
              const std::vector<std::array<int,2>>& dimensions={}){
        auto mesh=lp::readJson(root/entry.at("file").get<std::string>());key=mesh.at("key").get<std::string>();
        skeleton=normalize?nullptr:std::make_unique<lp::Skeleton>(mesh);animation=nullptr;
        std::vector<float> positions=mesh.at("vertices").get<std::vector<float>>();
        std::array<float,3> lo{1e30f,1e30f,1e30f},hi{-1e30f,-1e30f,-1e30f};
        for(size_t i=0;i+2<positions.size();i+=3)for(int a=0;a<3;a++){lo[a]=std::min(lo[a],positions[i+a]);hi[a]=std::max(hi[a],positions[i+a]);}
        float scale=2.0f/std::max({hi[0]-lo[0],hi[1]-lo[1],hi[2]-lo[2],0.001f});
        vertices.clear();vertexIndices.clear();batches.clear();windBaseU.clear();
        const bool snow=!normalize&&key=="effect2.jar!/yuki.mbac";
        const auto windFirst=snow?positions.size()/3-mesh.at("bones").back().at("length").get<size_t>():positions.size()/3;
        for(const auto& p:mesh.at("polygons")){
            auto indices=p.at("indices").get<std::vector<int>>();auto uv=p.at("uv").get<std::vector<float>>();
            std::uint32_t color=p.at("color").get<std::uint32_t>();
            int textureSlot=p.at("texture");bool texturedPolygon=!uv.empty();
            int logicalWidth=tw,logicalHeight=th;
            if(textureSlot>=0&&static_cast<size_t>(textureSlot)<dimensions.size()){
                logicalWidth=dimensions[textureSlot][0];logicalHeight=dimensions[textureSlot][1];}
            Batch batch{static_cast<int>(vertices.size()),0,textureSlot,p.at("blend"),texturedPolygon,p.at("doubleSided")};
            batch.wind=snow&&std::all_of(indices.begin(),indices.end(),[&](int i){return static_cast<size_t>(i)>=windFirst;});
            if(texturedPolygon)color=0xffffff;
            for(const auto& triangle:lp::mbacTriangles(indices.size()))for(size_t corner:triangle){
                size_t index=static_cast<size_t>(indices[corner])*3;if(index+2>=positions.size())throw std::runtime_error("Invalid mesh index");
                vertexIndices.push_back(index/3);
                vertices.push_back({normalize?(positions[index]-(lo[0]+hi[0])/2)*scale:positions[index],
                    normalize?(positions[index+1]-(lo[1]+hi[1])/2)*scale:positions[index+1],
                    normalize?-(positions[index+2]-(lo[2]+hi[2])/2)*scale:-positions[index+2],
                    corner*2+1<uv.size()?(batch.wind?(uv[corner*2]-2)/235.f:uv[corner*2]/std::max(1,logicalWidth)):0,
                    corner*2+1<uv.size()?uv[corner*2+1]/std::max(1,logicalHeight):0,
                    ((color>>16)&255)/255.0f,((color>>8)&255)/255.0f,(color&255)/255.0f,1.0f});
                if(snow)windBaseU.push_back(vertices.back().u);
            }
            if(batch.wind)batch.texture=1;
            batch.count=static_cast<int>(vertices.size())-batch.first;
            if(!batches.empty()&&batches.back().texture==batch.texture&&batches.back().blend==batch.blend
                &&batches.back().textured==batch.textured&&batches.back().doubleSided==batch.doubleSided&&batches.back().wind==batch.wind)batches.back().count+=batch.count;
            else batches.push_back(batch);
        }
        count=static_cast<int>(vertices.size());if(!vao)genVertexArrays(1,&vao);if(!vbo)genBuffers(1,&vbo);
        bindVertexArray(vao);bindBuffer(GL_ARRAY_BUFFER,vbo);bufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),normalize?GL_STATIC_DRAW:GL_DYNAMIC_DRAW);
        enableVertexAttribArray(0);vertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
        enableVertexAttribArray(1);vertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(3*sizeof(float)));
        enableVertexAttribArray(2);vertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(5*sizeof(float)));
    }
    void animate(int action,double frame,lp::TorsoAim aim={}){
        if(!skeleton||animation.is_null())return;
        uploadPose(skeleton->pose(&animation,lp::AnimationSample{action,frame},nullptr,2,aim));
    }
    void animate(lp::AnimationSample lower,lp::AnimationSample upper){
        if(!skeleton||animation.is_null())return;
        uploadPose(skeleton->pose(&animation,lower,&upper));
    }
    void animate(lp::AnimationSample sample){
        if(skeleton&&!animation.is_null())uploadPose(skeleton->pose(&animation,sample));
    }
    void uploadPose(const std::vector<lp::Vec3>& positions){
        for(size_t i=0;i<vertices.size();i++){auto v=positions.at(vertexIndices[i]);vertices[i].x=static_cast<float>(v.x);vertices[i].y=static_cast<float>(v.y);vertices[i].z=-static_cast<float>(v.z);}
        bindBuffer(GL_ARRAY_BUFFER,vbo);bufferSubData(GL_ARRAY_BUFFER,0,vertices.size()*sizeof(Vertex),vertices.data());
    }
    void uploadSnowPose(const std::vector<lp::Vec3>& from,const std::vector<lp::Vec3>& to,double fraction,
                        const std::vector<lp::Vec3>& windPose,double windPhase){
        for(const auto& batch:batches)for(int i=batch.first;i<batch.first+batch.count;++i){
            const auto index=vertexIndices[i];
            const auto sample=batch.wind?lp::SnowVertex{windPose[index],1.f}:lp::blendSnowVertex(from[index],to[index],fraction);
            auto& v=vertices[i];v.x=float(sample.position.x);v.y=float(sample.position.y);v.z=float(-sample.position.z);v.a=sample.opacity;
            if(batch.wind)v.u=windBaseU[i]+float(windPhase);
        }
        bindBuffer(GL_ARRAY_BUFFER,vbo);bufferSubData(GL_ARRAY_BUFFER,0,vertices.size()*sizeof(Vertex),vertices.data());
    }
    void release(){if(vbo)deleteBuffers(1,&vbo);if(vao)deleteVertexArrays(1,&vao);vbo=vao=0;}
};
static lp::TexturePacks texturePacks;
// ImGui records texture IDs now and submits them at the end of the frame.
// Scene/profile changes must not delete artwork already queued for submission.
static std::vector<GLuint> retiredUiTextures;
static void retireUiTexture(GLuint& texture){if(texture)retiredUiTextures.push_back(texture);texture=0;}
static void collectUiTextures(){if(!retiredUiTextures.empty())glDeleteTextures(static_cast<GLsizei>(retiredUiTextures.size()),retiredUiTextures.data());retiredUiTextures.clear();}
static GLuint uploadTexture(const lp::TextureImage& image){
    int w=image.width,h=image.height;
    GLuint texture;glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_BASE_LEVEL,0);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,0);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,image.pixels.data());return texture;
}
static GLuint loadTexture(const fs::path& root,const lp::Json& entry){
    GLint maximum;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maximum);
    return uploadTexture(texturePacks.image(root,entry,maximum));
}
#include "sprite_renderer.hpp"
#include "world_scene.hpp"
#include "campaign_menu.hpp"
#include "controller_selection.hpp"
#include "help_panel.hpp"
#include "history_panel.hpp"
#include "render_target.hpp"
static fs::path profileRoot(const std::string& profile){
    const char* data=std::getenv("APPDATA");return fs::path(data?data:".")/"LostPlanetSH"/"windows"/profile;
}
static std::string controllerGuid(SDL_Gamepad* gamepad){if(!gamepad)return {};char guid[33]{};SDL_GUIDToString(SDL_GetJoystickGUID(SDL_GetGamepadJoystick(gamepad)),guid,sizeof(guid));return guid;}
static void importProfile(const std::string& profile,const fs::path& destination){
    const char* data=std::getenv("APPDATA");if(!data)return;
    lp::importLegacyProfile(fs::path(data)/"LostPlanetSH",profile,destination);
}

int main(int argc,char** argv){
    SDL_Window* window=nullptr;SDL_GLContext context=nullptr;
    fs::path diagnostic;bool automated=false;
    try{
        fs::path base=fs::path(SDL_GetBasePath());fs::path assets=base/"assets";
        bool smoke=false,noVsync=false,validateAssets=false,startMission=false,sceneSmoke=false,combatSmoke=false,silent=false,captureResults=false,audioSmoke=false,geometryCheck=false,boundaryCheck=false,reloadCheck=false;
        int movingReloadTicks=0,idleReloadTicks=0;bool pilotSmoke=false,pauseCheck=false;int pausedAt=-1,freeAt=-1;
        bool weatherCheck=false,noSnow=false,effectsCheck=false,mission2Smoke=false,postBeaconArenaCheck=false,chapterSmoke=false,grenadeCheck=false,equipmentCheck=false,vehicleCheck=false,startupVehicleCheck=false;int selectedMission=1;
        int resultsFrames=0;bool anchorCheck=false,anchorFixturePressed=false;std::array<bool,4> anchorStages{};
        fs::path replayInput,replayExpected,replayReport;std::vector<lp::CampaignInput> replayTape;size_t replayIndex=0;
        std::string replayResultAction="confirm";bool replayKeyboard=false,capturedDebrief=false;int replayMission{},resultKeyStage{},replayLaunchedMission{},replayTransitionFrame{},replayCompletedHudDraws{};
        lp::Json replayResult,trainingFinalState;bool replayCompared=false,replayContinued=false,capturedSuitJump=false,capturedTorsoAim=false,capturedReplayResults=false,trainingCheck=false,menuCheck=false;std::set<int> trainingActions;
        bool captureMuzzle=false,capturedMuzzle=false,capturedCpuPose=false;
        bool capturedPartnerHud=false;
        bool menuLocalCheck=false,menuLocalGuest=false,capturedCoopScore=false,capturedCoopDebrief=false;
        bool menuLocalVersusCheck=false,localVersusLaunchCheck=false,localVersusPlayed=false;
        bool localDuelGuestCloses=false,localDuelBattleMusic=false,localDuelResultsMusic=false,localDuelDetached=false;
        int localDuelLoads=0,localDuelCapture=0,localDuelConfirm=0;
        int localMenuStep=0;
        std::string splitCheck;
        int splitStep=0,splitLoads=0,splitViewFrames=0,splitResultActions=0;
        bool splitDistinctViews=false,splitBriefing=false,splitDown=false,splitRevived=false,splitEnded=false,splitCapture=false,splitSeatBurst=false,splitFilledViews=false;
        SDL_JoystickID splitPad{};
        std::string onlineMenuCheck;
        int onlineMenuStep=0;
        bool onlineMenuPlayed=false;
        bool mirroredArea=false,mirroredMission=false,mirroredBriefing=false,guestToolsAttempt=false;
        bool humanPoseCheck=false,capturedHumanPose=false;int humanPoseInputTicks=0;
        std::set<int> checkedMenuPages,capturedMenuPages,capturedHelpSections;std::set<std::string> capturedHistoryViews;int menuCheckStep=0;
        std::set<std::string> capturedDialogueStages;int gameplayHudFrames=0,dialogueFrames=0,menuRadioKeys=0;
        bool menuRadioAcknowledged=false;
        int selectedChapter=1;bool serverPanelCheck=false,serverPanelLocal=false,serverPanelStopped=false,profileTabsCheck=false;int serverPanelFrames=0,profileTabStep=0,profileTabClicks=0,profileSaveClicks=0;
        FixtureClick serverStopClick,profileTabClick,profileSaveClick;
        std::string profile="Player1";int overrideFps=-1;
        std::string localPairCheck;bool localPairGameplay=false,lobbyCheck=false,localPairClicked=false;int lobbyFrames=0,localPairInputStage=0,localPairConnectedFrames=0;ImVec2 localPairMouse;
        bool localPairRematch=false,versusRematchCheck=false,rematchSelected=false,rematchConfirmed=false;
        int rematchInputStage=0;std::vector<std::uint64_t> versusStarts;lp::Json versusResults=lp::Json::array();
        int overrideWidth=0,overrideHeight=0;std::string overrideOrientation;fs::path capture,dataOverride,versionReport;double smokeDuration=0;
        int overrideScale=0,overrideMsaa=-1;float overrideFov=0;
        bool safeMode=false,helpCheck=false,helpReaderCheck=false,historyCheck=false,settingsCheck=false,resizeCheck=false,displayCheck=false,displayVerified=false,startupCheck=false,fovCheck=false,fogCheck=false;
        std::array<bool,4> resizedStages{};
        bool coopSmoke=false,reviveCheck=false,networkSmoke=false,sessionLog=false,persistenceCheck=false,reconnectCheck=false;
        bool coopFailureCheck=false;int fixtureDownTick=-1,fixtureGuestDownTick=-1,fixtureFailedFrames=0;
        bool fixturePickup=false,fixtureRevived=false,fixtureRecovered=false,fixtureResultKey=false,fixtureSawFailure=false,fixtureSawGuestDown=false;
        std::string onlineMode,onlineGameMode="coop",onlineAddress="127.0.0.1:27020";bool onlineUpnp=true,onlineLocalOnly=false,trainingMode=false;
        bool overrideOnlineAddress=false,overrideOnlineNetwork=false;
        for(int i=1;i<argc;i++){std::string arg=argv[i];if(arg=="--smoke")smoke=true;
            if(arg=="--no-vsync")noVsync=true;
            if(arg=="--persistence-check")persistenceCheck=true;
            if(arg=="--safe-mode")safeMode=true;
            if(arg=="--help-check"){helpCheck=true;smoke=true;smokeDuration=3;}
            if(arg=="--help-reader-check"){helpReaderCheck=helpCheck=smoke=true;smokeDuration=4;}
            if(arg=="--history-check"){historyCheck=smoke=true;smokeDuration=6;}
            if(arg=="--settings-check"){settingsCheck=true;smoke=true;smokeDuration=3;}
            if(arg=="--server-panel-check"){serverPanelCheck=settingsCheck=smoke=true;smokeDuration=3;}
            if(arg=="--profile-tabs-check"){profileTabsCheck=settingsCheck=smoke=true;smokeDuration=12;}
            if(arg.starts_with("--local-pair-check=")){localPairCheck=arg.substr(19);settingsCheck=smoke=true;smokeDuration=16;}
            if(arg.starts_with("--local-pair-gameplay-check=")){localPairCheck=arg.substr(28);localPairGameplay=settingsCheck=smoke=true;smokeDuration=localPairCheck=="versus"?115:42;}
            if(arg=="--local-pair-rematch-check"){localPairCheck="versus";localPairRematch=localPairGameplay=settingsCheck=smoke=true;smokeDuration=225;}
            if(arg=="--versus-rematch-check")versusRematchCheck=true;
            if(arg=="--lobby-check"){lobbyCheck=settingsCheck=smoke=true;smokeDuration=9;}
            if(arg=="--startup-check")startupCheck=true;
            if(arg=="--fov-check"){fovCheck=startMission=smoke=true;smokeDuration=5;}
            if(arg=="--fog-check"){fogCheck=startMission=smoke=true;smokeDuration=1;}
            if(arg=="--session-log")sessionLog=true;
            if(arg.starts_with("--online=")){onlineMode=arg.substr(9);
                if(onlineMode=="local-guest"){onlineMode="join";menuLocalGuest=true;}}
            if(arg.starts_with("--game-mode="))onlineGameMode=arg.substr(12);
            if(arg=="--training"){trainingMode=startMission=true;selectedMission=37;}
            if(arg=="--training-check"){trainingCheck=trainingMode=startMission=smoke=true;selectedMission=37;smokeDuration=95;}
            if(arg=="--menu-check"){menuCheck=smoke=true;smokeDuration=10;}
            if(arg.starts_with("--address=")){onlineAddress=arg.substr(10);overrideOnlineAddress=true;}
            if(arg=="--no-upnp"){onlineUpnp=false;overrideOnlineNetwork=true;}
            if(arg=="--local-only"){onlineLocalOnly=true;onlineUpnp=false;overrideOnlineNetwork=true;}
            if(arg=="--mission1")startMission=true;
            if(arg=="--coop-smoke"){coopSmoke=true;startMission=smoke=true;smokeDuration=20;}
            if(arg=="--menu-local-check"){menuLocalCheck=networkSmoke=persistenceCheck=smoke=true;smokeDuration=36;}
            if(arg=="--menu-local-versus-check"){menuLocalVersusCheck=localVersusLaunchCheck=smoke=true;smokeDuration=27;}
            if(arg.starts_with("--split-check=")){splitCheck=arg.substr(14);smoke=persistenceCheck=true;smokeDuration=30;}
            if(arg.starts_with("--online-menu-check=")){onlineMenuCheck=arg.substr(20);smoke=true;smokeDuration=22;}
            if(arg=="--local-versus-launch-check"){localVersusLaunchCheck=smoke=true;smokeDuration=18;}
            if(arg=="--local-duel-guest-closes")localDuelGuestCloses=true;
            if(arg=="--coop-revive-check"){reviveCheck=true;startMission=smoke=true;smokeDuration=5;}
            if(arg=="--network-smoke"){networkSmoke=smoke=true;smokeDuration=30;}
            if(arg=="--coop-failure-check")coopFailureCheck=true;
            if(arg=="--reconnect-check")reconnectCheck=true;
            if(arg=="--mission2"){startMission=true;selectedMission=2;}
            if(arg=="--mission3"){startMission=true;selectedMission=3;}
            if(arg=="--mission4"){startMission=true;selectedMission=4;}
            if(arg.starts_with("--menu-chapter="))selectedChapter=std::clamp(std::stoi(arg.substr(15)),1,8);
            if(arg.starts_with("--mission=")){auto id=arg.substr(10);auto dash=id.find('-');
                if(dash==std::string::npos)throw std::runtime_error("Use --mission=chapter-stage");
                selectedMission=lp::missionOrdinal({std::stoi(id.substr(0,dash)),std::stoi(id.substr(dash+1))});startMission=true;}
            if(arg=="--chapter-smoke"){startMission=true;smoke=true;chapterSmoke=true;smokeDuration=14;}
            if(arg=="--grenade-check"){startMission=true;smoke=true;grenadeCheck=true;}
            if(arg=="--anchor-check"){startMission=true;smoke=true;anchorCheck=true;}
            if(arg=="--human-pose-check"){startMission=true;smoke=true;humanPoseCheck=true;}
            if(arg=="--equipment-check"){startMission=true;smoke=true;equipmentCheck=true;selectedMission=3;}
            if(arg=="--vehicle-check"){startMission=true;smoke=true;vehicleCheck=true;selectedMission=7;}
            if(arg=="--startup-vehicle-check"){startMission=smoke=startupVehicleCheck=true;selectedMission=8;smokeDuration=1;}
            if(arg=="--mission2-smoke"){startMission=true;smoke=true;mission2Smoke=true;selectedMission=2;smokeDuration=15;}
            if(arg=="--post-beacon-arena-check"){startMission=smoke=postBeaconArenaCheck=true;selectedMission=37;smokeDuration=1;}
            if(arg=="--geometry-check"){startMission=true;smoke=true;geometryCheck=true;}
            if(arg=="--resize-check"){startMission=true;smoke=true;geometryCheck=true;resizeCheck=true;}
            if(arg=="--display-check"){startMission=true;smoke=true;geometryCheck=true;displayCheck=true;}
            if(arg=="--boundary-check"){startMission=true;smoke=true;boundaryCheck=true;}
            if(arg=="--reload-check"){startMission=true;smoke=true;reloadCheck=true;}
            if(arg=="--weather-check"){startMission=true;smoke=true;weatherCheck=true;}
            if(arg=="--effects-check"){startMission=true;smoke=true;effectsCheck=true;}
            if(arg=="--no-snow")noSnow=true;
            if(arg=="--scene-smoke"){startMission=true;sceneSmoke=true;smoke=true;}
            if(arg=="--combat-smoke"){startMission=true;combatSmoke=true;smoke=true;smokeDuration=12;}
            if(arg=="--pilot-smoke"){startMission=pilotSmoke=smoke=true;smokeDuration=5;}
            if(arg=="--pause-check"){startMission=pauseCheck=smoke=true;smokeDuration=3;}
            if(arg=="--silent")silent=true;
            if(arg=="--audio-smoke")audioSmoke=true;
            if(arg=="--capture-results")captureResults=true;
            if(arg=="--capture-muzzle")captureMuzzle=true;
            if(arg.starts_with("--capture="))capture=arg.substr(10);
            if(arg.starts_with("--data="))dataOverride=arg.substr(7);
            if(arg.starts_with("--smoke-duration="))smokeDuration=std::stod(arg.substr(17));
            if(arg=="--validate-assets"){validateAssets=true;smoke=true;}
            if(arg.starts_with("--fps=")){auto cap=arg.substr(6);overrideFps=cap=="uncapped"||cap=="unlimited"?0:std::stoi(cap);}
            if(arg.starts_with("--resolution=")){auto size=arg.substr(13);auto separator=size.find('x');overrideWidth=std::stoi(size.substr(0,separator));overrideHeight=std::stoi(size.substr(separator+1));}
            if(arg.starts_with("--orientation="))overrideOrientation=arg.substr(14);
            if(arg.starts_with("--render-scale="))overrideScale=std::clamp(std::stoi(arg.substr(15)),1,4);
            if(arg.starts_with("--msaa="))overrideMsaa=std::stoi(arg.substr(7));
            if(arg.starts_with("--fov="))overrideFov=std::stof(arg.substr(6));
            if(arg.starts_with("--version-report="))versionReport=arg.substr(17);
            if(arg.starts_with("--replay-input="))replayInput=arg.substr(15);
            if(arg.starts_with("--replay-expected="))replayExpected=arg.substr(18);
            if(arg.starts_with("--replay-report="))replayReport=arg.substr(16);
            if(arg.starts_with("--replay-result-action=")){replayResultAction=arg.substr(23);replayKeyboard=true;}
            if(arg.starts_with("--profile="))profile=arg.substr(10);if(arg.starts_with("--assets="))assets=arg.substr(9);}
        if(!versionReport.empty()){lp::writeJson(versionReport,{{"buildRevision",LPSH_BUILD_REVISION},{"nativeStateVersion",lp::nativeStateVersion},{"nativeProtocolVersion",lp::nativeProtocolVersion},{"windowsConfigVersion",lp::Config{}.schema},{"runtime","C++20 / SDL3 / OpenGL 3.3"}});return 0;}
        if(profile!="Player1"&&profile!="Player2")throw std::runtime_error("Profile must be Player1 or Player2");
        if(persistenceCheck&&(!smoke||dataOverride.empty()))throw std::runtime_error("Persistence fixture requires smoke mode and an isolated --data directory");
        if(versusRematchCheck&&(!networkSmoke||!persistenceCheck||!onlineLocalOnly||onlineGameMode!="versus"||
           onlineAddress.rfind("127.0.0.1:",0)!=0||(onlineMode!="host"&&onlineMode!="join")||startMission||reconnectCheck||coopFailureCheck))
            throw std::runtime_error("Versus rematch fixture requires isolated loopback arena clients");
        if(coopFailureCheck&&(!networkSmoke||!persistenceCheck||!onlineLocalOnly||onlineGameMode!="coop"||
           onlineAddress.rfind("127.0.0.1:",0)!=0||(onlineMode!="host"&&onlineMode!="join")||startMission||reconnectCheck))
            throw std::runtime_error("Co-op failure fixture requires isolated loopback campaign clients");
        if(pilotSmoke&&(dataOverride.empty()||!onlineMode.empty()||sceneSmoke||combatSmoke||trainingMode||coopSmoke||reviveCheck||networkSmoke||chapterSmoke||mission2Smoke||postBeaconArenaCheck||grenadeCheck||anchorCheck||equipmentCheck||vehicleCheck||startupVehicleCheck||geometryCheck||boundaryCheck||reloadCheck||weatherCheck||effectsCheck||fogCheck||fovCheck||settingsCheck||menuCheck||helpCheck||historyCheck||!replayInput.empty()))throw std::runtime_error("Pilot scene check requires isolated offline --data and no other gameplay fixture/replay");
        if(postBeaconArenaCheck&&(dataOverride.empty()||!onlineMode.empty()||selectedMission!=37))throw std::runtime_error("Arena beacon check requires an isolated offline arena");
        if(displayCheck&&dataOverride.empty())throw std::runtime_error("Display fixture requires an isolated --data directory");
        if(fovCheck&&dataOverride.empty())throw std::runtime_error("FOV fixture requires an isolated --data directory");
        if(fogCheck&&(dataOverride.empty()||!onlineMode.empty()))throw std::runtime_error("Fog fixture requires isolated offline --data");
        if(serverPanelCheck&&(dataOverride.empty()||!onlineMode.empty()))throw std::runtime_error("Server panel check requires isolated offline --data");
        if(profileTabsCheck&&(dataOverride.empty()||!onlineMode.empty()||startMission||profile!="Player1"))throw std::runtime_error("Profile tab check requires isolated offline Player1 settings startup");
        if(!localPairCheck.empty()&&(dataOverride.empty()||!onlineMode.empty()||startMission||(localPairCheck!="coop"&&localPairCheck!="versus")||!onlineLocalOnly))throw std::runtime_error("Local pair check requires isolated offline --data, local-only mode and coop/versus");
        if((menuLocalCheck||menuLocalVersusCheck)&&(dataOverride.empty()||!onlineMode.empty()||startMission||!onlineLocalOnly||profile!="Player1"))throw std::runtime_error("Menu local check requires isolated Windowed Player1 and loopback-only --data");
        if(!splitCheck.empty()&&(dataOverride.empty()||!onlineMode.empty()||startMission||profile!="Player1"||
            (splitCheck!="coop"&&splitCheck!="duel"&&splitCheck!="settings")))throw std::runtime_error("Split check requires isolated offline Windowed Player1");
        if(!onlineMenuCheck.empty()&&(dataOverride.empty()||!onlineMode.empty()||startMission||!onlineLocalOnly||
            (onlineMenuCheck!="host"&&onlineMenuCheck!="join")))throw std::runtime_error("Online menu check requires an isolated loopback address");
        if(localVersusLaunchCheck&&!menuLocalVersusCheck&&(!menuLocalGuest||dataOverride.empty()||onlineGameMode!="versus"))throw std::runtime_error("Local Versus guest check requires isolated local menu guest");
        if(menuLocalGuest&&(!onlineLocalOnly||onlineMode!="join"||(onlineGameMode!="coop"&&onlineGameMode!="versus")||!onlineAddress.starts_with("127.0.0.1:")))throw std::runtime_error("Local menu guest requires a loopback multiplayer connection");
        if(lobbyCheck&&(dataOverride.empty()||!onlineLocalOnly||(onlineMode!="host"&&onlineMode!="join")||startMission))throw std::runtime_error("Lobby check requires isolated local-only online --data");
        if(trainingCheck&&(dataOverride.empty()||!onlineMode.empty()))throw std::runtime_error("Training check requires isolated --data and no online session");
        if(menuCheck&&(dataOverride.empty()||!onlineMode.empty()||startMission))throw std::runtime_error("Menu check requires isolated --data, offline title startup");
        if(helpReaderCheck&&(dataOverride.empty()||!onlineMode.empty()||startMission))throw std::runtime_error("Help check requires isolated --data and offline title startup");
        if(historyCheck&&(dataOverride.empty()||!onlineMode.empty()||startMission))throw std::runtime_error("History check requires isolated --data and offline title startup");
        if(!replayInput.empty()){
            replayMission=selectedMission;
            if(replayResultAction!="confirm"&&replayResultAction!="retry"&&replayResultAction!="next")throw std::runtime_error("Invalid replay result action");
            if(replayResultAction=="next"&&selectedMission>=36)throw std::runtime_error("Final mission has no direct Continue action");
            if(dataOverride.empty()||replayExpected.empty()||replayReport.empty()||!onlineMode.empty()||trainingMode)
                throw std::runtime_error("Replay requires isolated --data, --replay-expected and --replay-report, offline campaign only");
            replayTape=lp::loadInputTape(replayInput);replayResult=lp::readJson(replayExpected);
            if(replayResult.at("nativeStateVersion")!=lp::nativeStateVersion||replayResult.at("mission")!=lp::missionId(selectedMission).key()||!replayResult.at("completed").get<bool>())
                throw std::runtime_error("Replay expected result has incompatible schema/mission or is not complete");
            if(replayResult.at("inputSha256")!=lp::sha256(lp::Json::to_cbor(lp::readJson(replayInput))))throw std::runtime_error("Input tape hash differs from expected result");
            startMission=smoke=true;smokeDuration=replayTape.size()*lp::tickSeconds+10;
        }
        if(startupCheck&&(dataOverride.empty()||startMission||!onlineMode.empty()))throw std::runtime_error("Startup check requires isolated --data and ordinary offline menu startup");
        automated=smoke||startupCheck;
        auto data=dataOverride.empty()?profileRoot(profile):dataOverride/profile;
        fs::create_directories(data);diagnostic=data/"engine.log";
        if(sessionLog){fs::create_directories(data/"logs");diagnostic=data/"logs"/("engine-"+std::to_string(std::chrono::system_clock::now().time_since_epoch().count())+".log");}
        std::ofstream log(diagnostic);
        auto eventLog=diagnostic;eventLog.replace_extension("events.log");lp::Diagnostics diagnostics(eventLog);
        log<<"BOOT profile="<<profile<<" C++ campaign-development\n";log.flush();
        auto loadSettings=[](const fs::path& path){auto settings=lp::Config::load(path);DesktopInput::migrateBindings(settings.input);return settings;};
        if(!smoke)importProfile(profile,data);auto config=safeMode?lp::Config{}:loadSettings(data/"config.json");
        if(!replayInput.empty()){config=lp::Config{};config.input["controlScheme"]="A";}
        if(helpReaderCheck||historyCheck)config.input["device"]="controller"; // Recovery navigation must not depend on gameplay device.
        if(automated)config.fullscreen=false; // Automated runs must not change desktop modes.
        if(safeMode){config.msaa=0;log<<"Safe mode: default display; existing configuration will not be saved automatically\n";}
        lp::ensureProfileIdentity(config,data);
        if(!overrideOnlineAddress)onlineAddress=config.onlineAddress;
        if(!overrideOnlineNetwork){onlineUpnp=config.onlineUpnp;onlineLocalOnly=config.onlineLocalOnly;}
        if(overrideFps>=0){if(!lp::validPresentationRate(overrideFps))throw std::runtime_error("FPS must be 10, 20, 30, 60, 120, 144 or unlimited");config.fps=overrideFps;}
        if(overrideWidth>0&&overrideHeight>0){config.width=overrideWidth;config.height=overrideHeight;}
        if(!overrideOrientation.empty())config.orientation=overrideOrientation;
        if(overrideScale)config.renderScale=overrideScale;
        if(overrideMsaa>=0){if(overrideMsaa!=0&&overrideMsaa!=2&&overrideMsaa!=4&&overrideMsaa!=8)throw std::runtime_error("MSAA must be 0, 2, 4 or 8");config.msaa=overrideMsaa;}
        if(overrideFov)config.fieldOfView=std::clamp(overrideFov,30.f,120.f);
        if(noVsync)config.vsync=false;
        auto manifest=lp::readJson(assets/"manifest.json");auto texts=lp::readJson(assets/"texts.json");
        if(!replayInput.empty()&&replayResult.at("gameplaySha256")!=lp::gameplayFingerprint(assets,manifest))throw std::runtime_error("Replay gameplay assets differ from recorded route");
        auto strings=lp::readJson(assets/"strings.json");
        lp::loadUiLocale(assets/"native-ui.json");
        lp::loadGameLocale(assets/"native-game-translations.json");
        auto discoverPacks=[&](){std::vector<fs::path> roots{fs::path(SDL_GetBasePath())/"texture-packs"};
            if(const char* appData=std::getenv("APPDATA"))roots.push_back(fs::path(appData)/"LostPlanetSH"/"texture-packs");
            roots.push_back(data/"texture-packs");texturePacks.discover(roots,log);texturePacks.select(config.texturePacks,manifest.at("textures"));};
        discoverPacks();
        if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
        const std::string productTitle="Lost Planet SH r"+std::to_string(LPSH_BUILD_REVISION);
        window=SDL_CreateWindow((productTitle+" - Now Loading...").c_str(),config.width,config.height,SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE);
        if(!window)throw std::runtime_error(SDL_GetError());context=SDL_GL_CreateContext(window);
        if(!context)throw std::runtime_error(std::string("OpenGL 3.3 initialization failed: ")+SDL_GetError());
        loadGL();SDL_GL_SetSwapInterval(config.vsync?1:0);
        auto applyDisplay=[&](){
            if(automated&&config.fullscreen)throw std::runtime_error("Automated display tests are windowed-only");
            int count=0;auto displays=SDL_GetDisplays(&count);if(!displays||count<1){SDL_free(displays);throw std::runtime_error("No display available");}
            auto display=displays[std::clamp(config.monitor,0,count-1)];SDL_free(displays);
            // SDL fullscreen changes can be asynchronous. Resizing a still-
            // fullscreen/minimized window only updates its restore rectangle;
            // a later mode event can then replace the requested safe size.
            if(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN){
                if(!SDL_SetWindowFullscreen(window,false)||!SDL_SyncWindow(window))throw std::runtime_error(std::string("Leaving fullscreen failed: ")+SDL_GetError());}
            if(SDL_GetWindowFlags(window)&(SDL_WINDOW_MINIMIZED|SDL_WINDOW_MAXIMIZED)){
                if(!SDL_RestoreWindow(window)||!SDL_SyncWindow(window))throw std::runtime_error(std::string("Restoring display window failed: ")+SDL_GetError());}
            if(!SDL_SetWindowPosition(window,SDL_WINDOWPOS_CENTERED_DISPLAY(display),SDL_WINDOWPOS_CENTERED_DISPLAY(display)))throw std::runtime_error(SDL_GetError());
            if(config.fullscreen){SDL_DisplayMode mode{};
                if(SDL_GetClosestFullscreenDisplayMode(display,config.width,config.height,config.refreshRate,true,&mode)&&mode.w==config.width&&mode.h==config.height){if(!SDL_SetWindowFullscreenMode(window,&mode))throw std::runtime_error(SDL_GetError());}
                else{if(!SDL_SetWindowFullscreenMode(window,nullptr))throw std::runtime_error(SDL_GetError());log<<"Fullscreen: unsupported custom mode; using desktop mode, retaining windowed size\n";}}
            if(config.fullscreen&&(!SDL_SetWindowFullscreen(window,true)||!SDL_SyncWindow(window)))throw std::runtime_error(std::string("Entering fullscreen failed: ")+SDL_GetError());
            if(!config.fullscreen&&!SDL_SetWindowSize(window,config.width,config.height))throw std::runtime_error(SDL_GetError());
            if(!SDL_SyncWindow(window))throw std::runtime_error(std::string("Display transition timed out: ")+SDL_GetError());
        };
        if(!smoke)applyDisplay();
        RenderTarget renderTarget;
        log<<"GPU "<<glGetString(GL_RENDERER)<<" driver "<<glGetString(GL_VERSION)<<'\n';
        auto exportDiagnostics=[&](){
            auto report=lp::diagnosticReport(eventLog);report["nativeStateVersion"]=lp::nativeStateVersion;
            report["engineSha256"]=lp::sha256(lp::readBinary(lp::applicationExecutable()));
            report["display"]={{"width",config.width},{"height",config.height},{"orientation",config.orientation},{"renderScale",config.renderScale},{"msaa",config.msaa},{"fieldOfView",config.fieldOfView},{"fps",config.fps}};
            auto gpu=[](GLenum key){auto value=glGetString(key);return value?reinterpret_cast<const char*>(value):"unavailable";};
            report["gpu"]={{"vendor",gpu(GL_VENDOR)},{"renderer",gpu(GL_RENDERER)},{"driver",gpu(GL_VERSION)}};
            auto path=data/"diagnostics"/"shareable-report.json";lp::writeJson(path,report);return path;
        };
        log<<"Campaign development build; native co-op integration under verification; Training/Versus and original-behavior fidelity remain incomplete\n";
        IMGUI_CHECKVERSION();ImGui::CreateContext();ImGui::StyleColorsDark();auto& io=ImGui::GetIO();io.IniFilename=nullptr;
        io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard|ImGuiConfigFlags_NavEnableGamepad;
        ImFontGlyphRangesBuilder glyphBuilder;ImVector<ImWchar> glyphRanges;
        glyphBuilder.AddRanges(io.Fonts->GetGlyphRangesDefault());glyphBuilder.AddRanges(io.Fonts->GetGlyphRangesJapanese());
        glyphBuilder.AddText(lp::uiLocaleText().c_str());
        glyphBuilder.AddText(lp::gameLocaleText().c_str());
        for(const auto& text:texts.items())if(text.value().is_string())glyphBuilder.AddText(text.value().get_ref<const std::string&>().c_str());
        for(const auto& text:strings.items())if(text.value().is_string())glyphBuilder.AddText(text.value().get_ref<const std::string&>().c_str());
        for(const auto& asset:manifest["assets"])if(asset["key"].get<std::string>().ends_with(".mdt")){
            auto source=lp::Mission::decode(lp::readBinary(assets/asset["file"].get<std::string>()));
            for(const auto& event:source.events)glyphBuilder.AddText(event.text.c_str());}
        glyphBuilder.BuildRanges(&glyphRanges);
        std::vector<fs::path> fontPaths{base/"fonts/NotoSansCJKjp-Regular.otf"};
        for(const char* name:{"meiryo.ttc","YuGothM.ttc","msgothic.ttc","segoeui.ttf"})fontPaths.push_back(fs::path("C:/Windows/Fonts")/name);
        ImFont* radioFont=nullptr;
        for(const auto& font:fontPaths){
            if(fs::exists(font)&&io.Fonts->AddFontFromFileTTF(font.string().c_str(),17,nullptr,glyphRanges.Data)){
                ImFontConfig radioConfig;radioConfig.OversampleH=1;radioConfig.OversampleV=1;
                // 12 logical pixels × up to four output pixels without
                // magnifying a 17-pixel launcher glyph bitmap.
                radioFont=io.Fonts->AddFontFromFileTTF(font.string().c_str(),48,&radioConfig,glyphRanges.Data);
                log<<"UI font: "<<font.filename().string()<<'\n';break;
            }
        }
        ImGui_ImplSDL3_InitForOpenGL(window,context);ImGui_ImplOpenGL3_Init("#version 330 core");
        if(!automated){
            ImGui_ImplOpenGL3_NewFrame();ImGui_ImplSDL3_NewFrame();ImGui::NewFrame();
            const char* loading="Now Loading...";const auto center=ImGui::GetMainViewport()->GetCenter();
            const auto extent=ImGui::CalcTextSize(loading);
            ImGui::GetBackgroundDrawList()->AddText({center.x-extent.x/2,center.y-extent.y/2},IM_COL32_WHITE,loading);
            ImGui::Render();glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());SDL_GL_SwapWindow(window);
        }
        GameAudio gameAudio;int musicState=-1;std::set<int> menuMusicRoutes,menuSoundRoutes;
        if(!silent&&(!smoke||audioSmoke)&&!gameAudio.open(assets,manifest))log<<"Audio device unavailable: "<<SDL_GetError()<<'\n';
        auto p=program();Model model;GLuint texture=0;int modelIndex=0,textureIndex=0;
        if(fogCheck){auto report=verifySceneFog(p);report["engineSha256"]=lp::sha256(lp::readBinary(lp::applicationExecutable()));
            lp::writeJson(data/"fog-verification.json",report);log<<"Fog geometry/effect pass GPU pixels: 11 cases passed\n";}
        int logicalW=256,logicalH=256;bool textured=false;std::string error;
        auto loadModel=[&](){if(manifest["models"].empty())return;model.load(assets,manifest["models"][modelIndex],logicalW,logicalH);};
        auto selectTexture=[&](){if(manifest["textures"].empty())return;if(texture)glDeleteTextures(1,&texture);
            const auto& t=manifest["textures"][textureIndex];texture=loadTexture(assets,t);
            logicalW=t["logicalWidth"];logicalH=t["logicalHeight"];loadModel();};
        loadModel();selectTexture();
        CampaignMenu campaignMenu;campaignMenu.radioFont=radioFont;campaignMenu.load(assets,manifest);
        const bool legacyMultiplayer=menuCheck||menuLocalCheck||menuLocalVersusCheck||historyCheck||!localPairCheck.empty();
        campaignMenu.navigation.legacyMultiplayer=legacyMultiplayer;
        auto campaignProgress=lp::loadCampaignProgress(data);
        WorldScene scene;HelpPanel helpPanel;HistoryPanel historyPanel;lp::ProfileTabSelection profileTabs;int helpReaderStep=0,historyCheckStep=0;std::string historyReadDigest;
        bool showPanel=settingsCheck,showHistory=false,showHelp=helpCheck,historySaved=false,showDebugMenu=false,historyTextInput=false;
        lp::PauseNavigation missionPause;std::optional<lp::MenuNavigation> returnFromPauseOptions;
        enum class GamePage{None,Multiplayer,Local,Seats,Online,Advanced,Display,Graphics,Controls,Bindings,Packs,Testing};
        GamePage gamePage=GamePage::None,seatsBack=GamePage::Local,controlsBack=GamePage::Advanced;
        int pageRow=0,settingsSeat=0,bindingCapture=-1,testingMission=1;
        bool nativeOnline=false,addressEditing=false,packReloadPending=false,seatRecoveryOffered=false;
        std::string pageStatus;std::deque<std::uint32_t> seatMenuKeys;
        lp::LocalSeats local;
        auto localProfile=[&](int seat){auto name=seat?"Player2":"Player1";return dataOverride.empty()?profileRoot(name):dataOverride/name;};
        auto pageTo=[&](GamePage value){gamePage=value;pageRow=0;pageStatus.clear();bindingCapture=-1;campaignMenu.pending=0;seatMenuKeys.clear();};
        bool hideGameplayHud=false;std::uint32_t toolsButtons=0,toolsChords=0;
        std::string recordSession;lp::Json history=lp::Json::object();std::optional<lp::NativeCheckpoint> resumeCheckpoint;bool requestResume=false,recoveringWorld=false;
        int lastCheckpointTick=-1,lastCheckpointDown=-1;lp::CampaignPhase lastCheckpointPhase=lp::CampaignPhase::Menu;
        lp::NativeSession online;lp::NativeTransport transport;lp::NativeServer server,privateLocalServer;lp::ServerStatusPoller serverStatus;lp::GuestPrediction prediction;
        bool reconnectCut=false,reconnectVerified=false;double reconnectAt=0;lp::Json retainedReconnectState;
        lp::Json disconnectedReadOnlyState;int disconnectedReadOnlyFrames=0;bool disconnectedUiRequestsChecked=false;
        std::array<char,128> addressText{};if(onlineAddress.size()>=addressText.size())throw std::runtime_error("Game address is too long");
        std::copy(onlineAddress.begin(),onlineAddress.end(),addressText.begin());
        std::string engineDigest,gameplayDigest;bool friendlyFire=config.friendlyFire;double snapshotTime=0;std::uint32_t onlinePress{};
        auto restoreOnlinePreferences=[&](){addressText.fill(0);std::copy(config.onlineAddress.begin(),config.onlineAddress.end(),addressText.begin());onlineUpnp=config.onlineUpnp;onlineLocalOnly=config.onlineLocalOnly;friendlyFire=config.friendlyFire;};
        bool launchedProfiles=false;std::uint16_t localLaunchPort{27020};
        bool inlineLocalPending=false,inlineGuestWaiting=menuLocalGuest;
        bool inlineGuestSession=menuLocalGuest,detachedDuelResult=false;
        std::optional<std::uint16_t> privateLocalPort;
        std::optional<lp::SessionSelector> publishedSelector;
        std::string localStatus;double localDeadline=0;
        auto inlineLocalSession=[&](){return privateLocalPort.has_value()||inlineGuestSession;};
        auto mirrorLocalSelector=[&](){return inlineGuestSession&&online.active()&&!scene.active&&onlineGameMode=="coop";};
        auto selectorPage=[](lp::SelectorPage page){
            switch(page){case lp::SelectorPage::Briefing:return CampaignMenu::Page::Briefing;
                case lp::SelectorPage::Missions:return CampaignMenu::Page::Missions;
                default:return CampaignMenu::Page::Areas;}
        };
        auto localArguments=[&](const std::string& role,const std::string& mode,const std::string& player){
            std::vector<std::string> args{"--online="+role,"--game-mode="+mode,"--profile="+player,"--local-only","--session-log","--address=127.0.0.1:"+std::to_string(localLaunchPort),"--assets="+assets.string()};
            if(!dataOverride.empty())args.push_back("--data="+dataOverride.string());
            if(menuLocalCheck)args.insert(args.end(),{"--silent","--no-vsync","--fps=60","--msaa=0","--render-scale=1","--resolution=854x480","--network-smoke","--persistence-check","--smoke-duration=31"});
            if(menuLocalVersusCheck)args.insert(args.end(),{"--silent","--no-vsync","--fps=60","--msaa=0","--render-scale=1","--resolution=854x480","--local-versus-launch-check"});
            if(menuLocalVersusCheck&&localDuelLoads==0)args.push_back("--local-duel-guest-closes");
            if(!localPairCheck.empty()){
                args.insert(args.end(),{"--silent","--no-vsync","--fps=30","--msaa=0","--render-scale=1","--resolution=854x480"});
                if(localPairGameplay){int duration=localPairRematch?210:mode=="versus"?105:32;if(role=="join")duration-=2;
                    args.insert(args.end(),{"--network-smoke","--persistence-check","--smoke-duration="+std::to_string(duration)});
                    if(localPairRematch)args.push_back("--versus-rematch-check");}
                else args.push_back("--lobby-check");
            }return args;};
        auto disconnectOnline=[&](){online.close();for(const auto& message:online.drain())transport.send(message);transport.close();online.abandon();prediction.clear();onlinePress=0;recoveringWorld=false;
            if(privateLocalServer.owned())try{privateLocalServer.stop();}catch(const std::exception& failure){log<<"Private local server shutdown: "<<failure.what()<<'\n';}
            privateLocalPort.reset();publishedSelector.reset();inlineGuestSession=false;};
        auto connectOnline=[&](bool host,std::optional<std::uint16_t> localPort={}){
            if(!online.offline()){error="Leave the current session or reconnect its retained match first";showPanel=true;return;}
            try{
                auto address=localPort?lp::parsePeerAddress("127.0.0.1:"+std::to_string(*localPort)):lp::parsePeerAddress(addressText.data());
                if(host){if(address.port==65535)throw std::runtime_error("Leave a port available for loopback management");
                    auto& hostServer=localPort?privateLocalServer:server;
                    hostServer.ensure(base/"lpsh-server.exe",data/(localPort?"server-menu-local.log":"server.log"),address.port,static_cast<std::uint16_t>(address.port+1),!localPort&&onlineUpnp,localPort.has_value()||onlineLocalOnly);
                    if(localPort&&!hostServer.owned())throw std::runtime_error("The private local port was claimed by another process. Retry from Online Play.");
                    hostServer.registerHost(onlineGameMode);serverStatus.invalidate();address.host="127.0.0.1";}
                if(engineDigest.empty())engineDigest=lp::sha256(lp::readBinary(lp::applicationExecutable()));
                if(gameplayDigest.empty())gameplayDigest=lp::gameplayFingerprint(assets,manifest);
                if(!requestResume)resumeCheckpoint.reset();
                if(host&&requestResume){resumeCheckpoint=lp::loadNativeCheckpoint(lp::nativeCheckpointPath(data),engineDigest,gameplayDigest);selectedMission=resumeCheckpoint->mission;onlineGameMode="coop";}
                lp::NativeHello identity;identity.engine=engineDigest;identity.assets=gameplayDigest;identity.role=host?1:2;identity.mode=onlineGameMode;identity.playerId=config.playerId;
                online.begin(identity,lp::networkSeconds());transport.open(address);for(const auto& message:online.drain())if(!transport.send(message))throw std::runtime_error("Cannot queue native handshake");
                recoveringWorld=false;scene.release();gameAudio.stop();musicState=-1;showPanel=true;error.clear();
                log<<"Native co-op transport opened ("<<(host?"host":"join")<<"); compatibility/peer handshake pending\n";log.flush();
            }catch(const std::exception& failure){disconnectOnline();error=failure.what();showPanel=true;log<<"Online error: "<<error<<'\n';log.flush();}
        };
        lp::LocalPairStartup localStartup([&](const std::string& role,const std::string& mode,std::uint16_t port){
            localLaunchPort=port;
            if(inlineLocalPending&&role=="host"){
                onlineGameMode=mode;requestResume=false;connectOnline(true,port);
                if(online.offline())throw std::runtime_error(error);
                showPanel=false;return;
            }
            auto profileName=inlineLocalPending?(profile=="Player1"?"Player2":"Player1"):(role=="host"?"Player1":"Player2");
            auto args=localArguments(role,mode,profileName);
            if(inlineLocalPending&&role=="join")args.front()="--online=local-guest";
            lp::launchApplication(lp::applicationExecutable(),args);
            if(inlineLocalPending){localStatus=lp::tr("Second window opened. Connecting both players...");log<<"Local menu launched guest profile "<<profileName<<'\n';log.flush();}
            if(role=="host")launchedProfiles=true;
        });
        auto reconnectOnline=[&](){
            try{
                if(!scene.active||!scene.game.coop||!online.recoverable())throw std::runtime_error("No retained match is available to reconnect");
                transport.close();auto address=privateLocalPort?lp::parsePeerAddress("127.0.0.1:"+std::to_string(*privateLocalPort)):lp::parsePeerAddress(addressText.data());
                if(online.host()){(privateLocalPort?privateLocalServer:server).registerHost(onlineGameMode);address.host="127.0.0.1";}
                online.reconnect(lp::networkSeconds());transport.open(address);
                for(const auto& message:online.drain())if(!transport.send(message))throw std::runtime_error("Cannot queue reconnect handshake");
                recoveringWorld=true;prediction.clear();onlinePress=0;showPanel=true;error.clear();
                log<<"Reconnect opened; retained world paused, original partner required\n";log.flush();
            }catch(const std::exception& failure){online.close(failure.what());transport.close();recoveringWorld=false;onlinePress=0;prediction.clear();error=failure.what();showPanel=true;}
        };
        auto loadScene=[&](){try{missionPause={};returnFromPauseOptions.reset();campaignMenu.duelResultStarted=-1;detachedDuelResult=false;scene.load(assets,manifest,selectedMission,trainingMode);scene.filter(config.textureFilter=="bilinear");scene.game.exploration=sceneSmoke;showPanel=false;error.clear();musicState=-1;pageTo(GamePage::None);
            if(local.engaged()){
                if(!scene.game.duel.enabled)scene.game.enableCoop(scene.collision);
                scene.game.friendlyFire=scene.game.duel.enabled||local.friendlyFire;
                scene.localActor=0;local.clear();
                if(!splitCheck.empty()){
                    ++splitLoads;
                    if(scene.game.duel.enabled)scene.game.duel.limitTicks=120;
                }
            }
            // Renderer counters belong to this loaded scene. Do not compare
            // the previous mission's HUD frames to a fresh briefing's quads.
            gameplayHudFrames=dialogueFrames=0;
            if(startupVehicleCheck){const auto& game=scene.game;int index=game.mountedVehicle;
                if(index<0||game.vehicles.at(index).owner!=0||!game.vehicles[index].entered)throw std::runtime_error("Live mission did not initialize its authored startup suit");
                const auto& suit=game.vehicles[index];lp::writeJson(data/"vehicle-startup-verification.json",{{"mission",game.missionKey},{"vehicle",index},{"owner",suit.owner},
                    {"playerHealth",game.health},{"playerHeat",game.heat},{"vehicleHealth",suit.health},{"vehicleHeat",suit.heat},
                    {"bearingPreserved",suit.yaw==game.player.yaw},{"forcedStateEdits",false},{"originalRuntimeComparison",false}});}
            recordSession=std::to_string(std::chrono::system_clock::now().time_since_epoch().count());historySaved=false;lastCheckpointTick=lastCheckpointDown=-1;lastCheckpointPhase=lp::CampaignPhase::Menu;
            log<<"Mission "<<scene.missionNumber<<" loaded: enemies="<<scene.mission.enemies.size()<<" floorTriangles="<<scene.collision.layers[0].size()<<" spawn="
                <<scene.player.position.x<<","<<scene.player.position.y<<","<<scene.player.position.z<<'\n';log.flush();
        }catch(const std::exception& failure){error=failure.what();log<<"Scene error: "<<error<<'\n';log.flush();showPanel=true;}};
        auto playMission=[&](){try{if(!online.canStartMission())throw std::runtime_error("Reconnect or leave the retained match before starting a mission");if(!online.offline()){
                if(!online.host())throw std::runtime_error("The host selects and starts the shared mission");online.startMission(onlineGameMode=="versus"?37:selectedMission,friendlyFire,lp::networkSeconds());
            }else loadScene();
        }catch(const std::exception& failure){error=failure.what();showPanel=true;}};
        if(startMission)loadScene();
        if(pauseCheck&&scene.active){
            while(scene.game.phase==lp::CampaignPhase::Dialogue)scene.game.acknowledge();
            scene.game.exploration=true; // Keep authored combat/dialogue from interrupting the pause fixture.
        }
        if(!onlineMode.empty()){if(onlineMode!="host"&&onlineMode!="join")throw std::runtime_error("Use --online=host or --online=join");connectOnline(onlineMode=="host");}
        if(inlineGuestWaiting){campaignMenu.navigation.page=CampaignMenu::Page::LocalCoop;showPanel=false;localDeadline=lp::networkSeconds()+25;
            if(online.offline()){inlineGuestWaiting=false;localStatus=error;}else localStatus=lp::tr("Connecting to the local host...");}
        if(scene.active&&(coopSmoke||reviveCheck)){scene.game.enableCoop(scene.collision);scene.partnerDraws=0;
            if(coopSmoke){scene.localActor=1;log<<"Shared-world co-op combat fixture: guest-only controls; no forced hits or kills; not an Internet test\n";}
            if(reviveCheck){scene.game.mission.triggers.clear();scene.game.triggerRemaining.clear();for(auto& enemy:scene.game.enemies)enemy.definition.enabled=0;
                scene.game.actor(1).health=0;scene.game.actor(1).player.position=scene.game.actor(1).player.previous=scene.collision.move(scene.player.position,{180,0,0});
                log<<"Shared-world revival fixture: one Pickup press; original kneel/get-up poses; not an Internet test\n";}
        }
        if(scene.active){scene.showSnow=!noSnow;if(weatherCheck)scene.game.seconds=1;}
        if(effectsCheck&&scene.active){scene.game.mission.triggers.clear();scene.game.triggerRemaining.clear();
            // Inject the loadout once; charge and release must use normal inputs.
            int slot=scene.game.activeSlot^1;
            scene.game.inventory[slot]={2,1000,1000};scene.game.equip(slot);
            scene.game.inventory[slot^1]={3,1000,1000};
            scene.game.heat=300000;
            auto origin=scene.player.position;double bearing=scene.player.yaw;
            scene.game.spawnHeat(origin,40000); // Normal collection on the first active update.
            scene.game.spawnHeat({origin.x+600*std::sin(bearing),origin.y,origin.z-600*std::cos(bearing)},40000);
            for(int type:{0,4}){
                double side=type==0?-250:250;
                auto point=lp::Vec3{origin.x+700*std::sin(bearing)+side*std::cos(bearing),origin.y,
                                    origin.z-700*std::cos(bearing)+side*std::sin(bearing)};
                if(auto floor=scene.collision.ground(point,origin.y+150))point.y=*floor;
                scene.game.pickups.push_back({{type,5,point},true});
            }
            for(auto& enemy:scene.game.enemies)enemy.definition.enabled=0;
            auto soldier=std::find_if(scene.game.enemies.begin(),scene.game.enemies.end(),[](const auto& enemy){return enemy.definition.type==15;});
            if(soldier!=scene.game.enemies.end()){
                soldier->definition.enabled=1;soldier->dead=true;soldier->removed=false;soldier->stateTime=0;soldier->health=0;
                auto point=scene.player.position;double yaw=scene.player.yaw;
                soldier->position=soldier->previous={point.x+std::sin(yaw)*800,point.y,point.z-std::cos(yaw)*800};
            }}
        if(mission2Smoke&&scene.active){for(auto& enemy:scene.game.enemies)enemy.definition.power[0]=enemy.definition.power[1]=0;
            log<<"Mission 2 objective fixture: teleports near posts; enemy damage disabled; traversal/combat require manual testing\n";}
        if(postBeaconArenaCheck&&scene.active){
            scene.game.duel.points=scene.game.duel.displayedPoints={740,410};
            scene.game.duel.combos[0]=2;scene.game.duel.comboFrames[0]=65;scene.game.duel.comboBonuses[0]=60;
            int owner=0;
            for(size_t i=0;i<scene.game.mission.objects.size()&&owner<2;i++)
                if(const auto& object=scene.game.mission.objects[i];object.type==1&&object.enabled){
                    auto& state=scene.game.posts[i];state.raiseTicks=72;state.active=true;state.owner=owner++;
                }
            if(owner!=2)throw std::runtime_error("Arena fixture has fewer than two enabled posts");
        }
        if(chapterSmoke&&scene.active){
            if(selectedMission<3)throw std::runtime_error("Chapter fixture requires Mission 3 or 4");
            for(auto& enemy:scene.game.enemies)enemy.definition.power[0]=enemy.definition.power[1]=0;
            auto point=scene.game.enemies[0].position;point.z+=selectedMission==4?1200:1500;
            if(auto floor=scene.collision.ground(point,32767))point.y=*floor;
            scene.player.position=scene.player.previous=point;scene.player.yaw=scene.player.previousYaw=0;
            log<<"Chapter script fixture: teleports, explicit damage, zero enemy damage; not a normal-play completion test\n";
        }
        if(grenadeCheck&&scene.active){scene.game.grenades=2;for(auto& enemy:scene.game.enemies)enemy.definition.enabled=0;
            scene.game.mission.triggers.clear();scene.game.triggerRemaining.clear();}
        if((equipmentCheck||vehicleCheck)&&scene.active){
            scene.game.mission.triggers.clear();scene.game.triggerRemaining.clear();for(auto& enemy:scene.game.enemies)enemy.definition.enabled=0;
            if(equipmentCheck){
                auto found=std::find_if(scene.game.pickups.begin(),scene.game.pickups.end(),[](const auto& pickup){return pickup.definition.type<4;});
                if(found==scene.game.pickups.end())throw std::runtime_error("Equipment fixture lacks an original weapon pickup");
                auto pickup=*found;scene.game.pickups={pickup};scene.player.position=scene.player.previous=pickup.definition.position;
                scene.game.inventory={lp::WeaponSlot{-1},lp::WeaponSlot{-1}};scene.game.activeSlot=0;scene.game.weaponType=-1;scene.game.rounds=scene.game.magazine=0;
                scene.tick({0,0,0,0,lp::Pickup});
                if(scene.game.weaponType!=pickup.definition.type||scene.game.pickups[0].enabled)throw std::runtime_error("Actual weapon pickup did not equip");
                log<<"Original MDT weapon equipped through buffered Pickup input: type="<<scene.game.weaponType<<'\n';
            }else{
                auto found=std::find_if(scene.game.vehicles.begin(),scene.game.vehicles.end(),[](const auto& suit){return suit.enabled&&suit.health>0&&suit.heat>0;});
                if(found==scene.game.vehicles.end())throw std::runtime_error("Vehicle fixture lacks an original usable suit");
                scene.game.pickups.clear();scene.player.position=scene.player.previous=found->position;scene.tick({0,0,0,0,lp::Pickup});
                if(scene.game.mountedVehicle<0)throw std::runtime_error("Actual suit did not mount through buffered Pickup input");
                log<<"Original MDT Vital Suit mounted through buffered Pickup input\n";
            }
        }
        if(reloadCheck){
            if(!scene.active)throw std::runtime_error("Reload fixture failed to load Mission 1");
            scene.game.mission.triggers.clear();scene.game.triggerRemaining.clear();scene.game.magazine=3;
            for(auto& enemy:scene.game.enemies)enemy.definition.enabled=0;
        }
        if(geometryCheck&&scene.active){auto fixture=scene.mission;fixture.spawn={-5500,0,-3500};fixture.yaw=290;
            scene.player.reset(fixture,scene.collision);scene.game.exploration=true;
            log<<"Building geometry fixture at "<<scene.player.position.x<<","<<scene.player.position.y<<","<<scene.player.position.z<<'\n';}
        if(boundaryCheck&&scene.active){bool reached=false;
            for(const auto& object:scene.mission.objects)if(object.type==6&&object.enabled&&object.range>0){
                for(int bearing=0;bearing<360&&!reached;bearing++){
                    double yaw=bearing*3.141592653589793/180,radius=object.range*8-4;
                    lp::Vec3 point{object.position.x+std::sin(yaw)*radius,0,object.position.z-std::cos(yaw)*radius};
                    if(auto floor=scene.collision.ground(point,32767)){
                        point.y=*floor;scene.player.position=scene.player.previous=point;scene.player.yaw=scene.player.previousYaw=yaw;
                        scene.tick({1,0,0});reached=scene.game.wallHit&&scene.game.phase==lp::CampaignPhase::Dialogue;
                    }
                }
            }
            if(!reached)throw std::runtime_error("Walkable mission boundary did not trigger its warning");
            log<<"Boundary warning at "<<scene.player.position.x<<","<<scene.player.position.y<<","<<scene.player.position.z
               <<": "<<scene.game.dialogue.front()<<'\n';
        }
        if(validateAssets){
            for(const auto& entry:manifest["models"])model.load(assets,entry,256,256);
            for(const auto& entry:manifest["textures"]){auto id=loadTexture(assets,entry);glDeleteTextures(1,&id);}
            for(const auto& entry:manifest["animations"]){
                auto animation=lp::readJson(assets/entry.at("file").get<std::string>());
                auto bones=animation.at("bones").get<size_t>();
                for(const auto& action:animation.at("actions"))for(const auto& frame:action.at("matrices"))
                    if(frame.size()!=bones*12)throw std::runtime_error("Invalid converted animation matrix count");
            }
            log<<"All converted models, textures and animations validated\n";loadModel();
        }
        SDL_Gamepad* gamepad=nullptr;DesktopInput inputs;InputPanel inputPanel;GamepadHaptics haptics;std::string hapticStatus;
        if(!splitCheck.empty()&&splitCheck!="settings"){
            SDL_VirtualJoystickDesc pad{};SDL_INIT_INTERFACE(&pad);pad.type=SDL_JOYSTICK_TYPE_GAMEPAD;
            pad.naxes=SDL_GAMEPAD_AXIS_COUNT;pad.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;pad.name="Split-screen test controller";
            pad.axis_mask=(1u<<SDL_GAMEPAD_AXIS_COUNT)-1;pad.button_mask=(1u<<SDL_GAMEPAD_BUTTON_COUNT)-1;
            splitPad=SDL_AttachVirtualJoystick(&pad);if(!splitPad)throw std::runtime_error(SDL_GetError());
        }
        lp::Clock clock;lp::Vec3 current{},previous{};
        {int count=0;auto ids=SDL_GetGamepads(&count);if(ids&&count){int choice=0;auto preferred=config.input.value("preferredController",std::string{});
            for(int i=0;i<count;i++){char guid[33]{};SDL_GUIDToString(SDL_GetJoystickGUIDForID(ids[i]),guid,sizeof(guid));if(preferred==guid)choice=i;}gamepad=SDL_OpenGamepad(ids[choice]);}SDL_free(ids);}
        auto last=Time::now(),rateStart=last,sessionStart=last;int presented=0,ticks=0,totalFrames=0,totalTicks=0;
        int activeTicks=0,totalActiveTicks=0;bool receivedMissionSnapshot=false;std::uint32_t menuAnalogDirection{};
        auto presentationDeadline=last;int previousCap=config.fps;
        bool running=true,wireframe=false,turntable=true,assetPreview=false;float zoom=3.5f;
        lp::Vec3 sceneStart=scene.player.position;
        int proposedW=config.width,proposedH=config.height;float proposedRefresh=config.refreshRate;bool pendingDisplay=false;
        bool proposedFullscreen=config.fullscreen;int proposedMonitor=config.monitor;
        lp::Config previousConfig=config;Time::time_point displayDeadline;
        auto saveSettings=[&](){config.save(data/"config.json",pendingDisplay?&previousConfig:nullptr);};
        auto saveSeat=[&](int index){
            auto& seat=local.seats[index];
            if(localProfile(index)==data){config.input=seat.settings.input;if(!safeMode)saveSettings();}
            else if(!safeMode)seat.settings.save(localProfile(index)/"config.json");
        };
        auto leaveLocal=[&](){local.leave();seatRecoveryOffered=false;scene.release();missionPause={};returnFromPauseOptions.reset();inputs.clear();
            campaignProgress=lp::loadCampaignProgress(data);pageTo(GamePage::Local);gameAudio.stop();musicState=-1;};
        auto toggleTools=[&](){if(inlineGuestWaiting||mirrorLocalSelector()||local.engaged()||gamePage!=GamePage::None)return;showPanel=!showPanel;if(showPanel){showHelp=showHistory=false;campaignMenu.results.pending=helpPanel.navigation.pending=historyPanel.navigation.pending=0;historyPanel.navigation.editing=false;}inputs.clear();};
        auto returnFromLocalMatch=[&](){
            disconnectOnline();scene.release();missionPause={};returnFromPauseOptions.reset();detachedDuelResult=inlineLocalPending=inlineGuestWaiting=false;
            campaignMenu.navigation.page=CampaignMenu::Page::Online;campaignMenu.navigation.row=onlineGameMode=="versus"?1:3;
            campaignMenu.pending=0;showPanel=false;inputs.clear();gameAudio.stop();musicState=-1;
        };
        auto toggleFreeCamera=[&](){
            if(scene.freeCamera.active){scene.freeCamera.active=false;inputs.clear();return;}
            if(!scene.active||local.engaged()||!online.offline()||scene.game.phase!=lp::CampaignPhase::Playing||missionPause.opened||showPanel||showHelp||showHistory||showDebugMenu)return;
            scene.freeCamera.start(scene.cameraEye,scene.cameraTarget);inputs.clear();
        };
        auto previewDisplay=[&](int w,int h,float refresh,bool fullscreen,int monitor){
            if(!pendingDisplay)previousConfig=config;
            config.width=w;config.height=h;config.refreshRate=refresh;config.fullscreen=fullscreen;config.monitor=monitor;
            try{applyDisplay();displayDeadline=Time::now()+std::chrono::seconds(15);pendingDisplay=true;}
            catch(...){config.restoreDisplayMode(previousConfig);pendingDisplay=false;applyDisplay();throw;}
        };
        const auto initialDisplay=config;int displayStage=0;bool displayMinimizeRequested=false,displayMinimizeObserved=false;Time::time_point displayTrialStart,secondDisplayStart;
        std::array<bool,4> fovStages{};
        auto checkSavedDisplay=[&](){auto saved=lp::Config::load(data/"config.json");
            if(saved.width!=initialDisplay.width||saved.height!=initialDisplay.height||saved.fullscreen!=initialDisplay.fullscreen||saved.monitor!=initialDisplay.monitor||saved.refreshRate!=initialDisplay.refreshRate||saved.effectsVolume!=31)
                throw std::runtime_error("Display preview leaked to disk or lost unrelated settings");};
        SDL_AudioStream* audio=nullptr;std::vector<unsigned char> audioBytes;
        int soundIndex=0;
        while(running){
            diagnostics.beat("input");
            campaignMenu.results.sync(scene.active?scene.game.phase:lp::CampaignPhase::Menu,scene.missionNumber);
            if(showPanel||showHelp||showHistory||showDebugMenu||!online.canControlResults()){
                campaignMenu.results.pending=0;campaignMenu.radioConfirmPending=false;
            }
            gameAudio.volumes(config.musicVolume,config.effectsVolume);gameAudio.mute(config.muteAudio);
            inputs.configure(DesktopInput::forController(config.input,controllerGuid(gamepad),config.orientation));
            if(local.engaged())for(auto& seat:local.seats)seat.configure(config.orientation);
            auto now=Time::now();double dt=std::chrono::duration<double>(now-last).count();last=now;
            SDL_Event event;
            if(!onlineMenuCheck.empty()&&!scene.active&&totalFrames>=20&&totalFrames%10==0){
                SDL_Scancode key=SDL_SCANCODE_UNKNOWN;
                const int connectRow=onlineMenuCheck=="host"?3:4;
                if(onlineMenuStep<4){constexpr SDL_Scancode keys[]{SDL_SCANCODE_RIGHT,SDL_SCANCODE_RETURN,SDL_SCANCODE_DOWN,SDL_SCANCODE_RETURN};key=keys[onlineMenuStep++];}
                else if(gamePage==GamePage::Online&&onlineMenuStep==4){key=pageRow==connectRow?SDL_SCANCODE_RETURN:SDL_SCANCODE_DOWN;if(pageRow==connectRow)++onlineMenuStep;}
                else if(onlineMenuCheck=="host"&&onlineMenuStep==5&&online.phase()==lp::SessionPhase::Lobby){key=pageRow==7?SDL_SCANCODE_RETURN:SDL_SCANCODE_DOWN;if(pageRow==7)++onlineMenuStep;}
                if(key!=SDL_SCANCODE_UNKNOWN){
                    SDL_Event tap{};tap.type=SDL_EVENT_KEY_DOWN;tap.key.windowID=SDL_GetWindowID(window);tap.key.scancode=key;tap.key.down=true;
                    if(!SDL_PushEvent(&tap))throw std::runtime_error("Cannot queue Online Play test key");
                    tap.type=SDL_EVENT_KEY_UP;tap.key.down=false;if(!SDL_PushEvent(&tap))throw std::runtime_error("Cannot release Online Play test key");
                }
            }
            if(!splitCheck.empty()&&totalFrames>=20&&totalFrames%12==8){
                SDL_Scancode key=SDL_SCANCODE_UNKNOWN;
                if(splitCheck=="settings"){
                    constexpr SDL_Scancode keys[]{SDL_SCANCODE_RIGHT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_RETURN,
                        SDL_SCANCODE_UP,SDL_SCANCODE_UP,SDL_SCANCODE_RETURN,SDL_SCANCODE_DOWN,SDL_SCANCODE_RETURN,
                        SDL_SCANCODE_RIGHT,SDL_SCANCODE_ESCAPE,SDL_SCANCODE_ESCAPE};
                    if(splitStep<int(std::size(keys)))key=keys[splitStep++];
                    else if(config.renderScale==2&&campaignMenu.navigation.page==CampaignMenu::Page::Options&&gamePage==GamePage::None)splitEnded=true;
                }else if(!scene.active){
                    if(splitStep<4){constexpr SDL_Scancode keys[]{SDL_SCANCODE_RIGHT,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN};
                        if(splitCheck=="duel"&&splitStep==3){key=SDL_SCANCODE_DOWN;++splitStep;}
                        else key=keys[splitStep++];}
                    else if(splitCheck=="duel"&&splitStep==4&&gamePage==GamePage::Local){key=SDL_SCANCODE_RETURN;++splitStep;}
                    else if(gamePage==GamePage::Seats)key=pageRow==6?SDL_SCANCODE_RETURN:SDL_SCANCODE_DOWN;
                    else if(splitCheck=="coop"&&local.engaged()&&splitLoads==0&&gamePage==GamePage::None){
                        if(campaignMenu.navigation.page==CampaignMenu::Page::Briefing)splitBriefing=true;
                        key=SDL_SCANCODE_RETURN;
                    }else if(gamePage==GamePage::Local&&splitLoads==2)splitEnded=true;
                    else if(splitCheck=="coop"&&splitLoads==1&&scene.game.missionCompleted)
                        splitEnded=scene.game.returnToArea&&campaignMenu.navigation.page==CampaignMenu::Page::Areas&&scene.partnerHudFrames==0;
                }else if(splitCheck=="duel"&&lp::ResultNavigation::active(scene.game.phase)&&resultsFrames>=20){
                    if(splitLoads==1&&splitResultActions<2)key=splitResultActions++==0?SDL_SCANCODE_RIGHT:SDL_SCANCODE_RETURN;
                    else if(splitLoads==2&&splitResultActions==2){key=SDL_SCANCODE_RETURN;++splitResultActions;}
                }else if(splitCheck=="coop"&&scene.game.phase==lp::CampaignPhase::Success&&resultsFrames>=12){
                    constexpr SDL_Scancode resultKeys[]{SDL_SCANCODE_RETURN,SDL_SCANCODE_LEFT,SDL_SCANCODE_RETURN,SDL_SCANCODE_LEFT,SDL_SCANCODE_RETURN};
                    if(splitResultActions<int(std::size(resultKeys)))key=resultKeys[splitResultActions++];
                }
                if(key!=SDL_SCANCODE_UNKNOWN){
                    const bool burst=gamePage==GamePage::Seats&&key==SDL_SCANCODE_DOWN&&pageRow==0&&!splitSeatBurst;
                    if(gamePage==GamePage::Seats&&pageRow==2)splitSeatBurst=true;
                    if(gamePage==GamePage::Seats&&pageRow==1&&!splitSeatBurst)throw std::runtime_error("Local setup lost one of two rapid Down taps");
                    for(int i=0;i<(burst?2:1);++i){
                        SDL_Event tap{};tap.type=SDL_EVENT_KEY_DOWN;tap.key.windowID=SDL_GetWindowID(window);tap.key.scancode=key;tap.key.down=true;
                        if(!SDL_PushEvent(&tap))throw std::runtime_error("Cannot queue split-screen test key");
                        tap.type=SDL_EVENT_KEY_UP;tap.key.down=false;if(!SDL_PushEvent(&tap))throw std::runtime_error("Cannot release split-screen test key");
                    }
                }
            }
            if((menuLocalCheck||menuLocalVersusCheck||(networkSmoke&&inlineGuestWaiting))&&totalFrames%24==0&&!scene.active){
                SDL_Scancode key=SDL_SCANCODE_UNKNOWN;
                if(inlineGuestWaiting&&mirroredArea&&!guestToolsAttempt){key=SDL_SCANCODE_F1;guestToolsAttempt=true;}
                else if(menuLocalVersusCheck&&localMenuStep<4&&totalFrames>=12){constexpr SDL_Scancode sequence[]{SDL_SCANCODE_RIGHT,SDL_SCANCODE_RETURN,SDL_SCANCODE_DOWN,SDL_SCANCODE_RETURN};key=sequence[localMenuStep++];}
                else if(menuLocalVersusCheck&&localDuelConfirm==1&&localDuelLoads==1&&localMenuStep==4&&online.offline()&&campaignMenu.navigation.page==CampaignMenu::Page::Online){key=SDL_SCANCODE_RETURN;++localMenuStep;}
                else if(menuLocalCheck&&localMenuStep<6&&totalFrames>=12){constexpr SDL_Scancode sequence[]{SDL_SCANCODE_RIGHT,SDL_SCANCODE_RETURN,SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_RETURN};key=sequence[localMenuStep++];}
                else if(menuLocalCheck&&localMenuStep>=6&&localMenuStep<=8&&campaignMenu.navigation.page==CampaignMenu::Page::Areas){
                    constexpr SDL_Scancode sequence[]{SDL_SCANCODE_RIGHT,SDL_SCANCODE_LEFT,SDL_SCANCODE_RETURN};key=sequence[localMenuStep++-6];}
                else if(menuLocalCheck&&localMenuStep==9&&campaignMenu.navigation.page==CampaignMenu::Page::Missions){key=SDL_SCANCODE_RETURN;++localMenuStep;}
                else if(menuLocalCheck&&localMenuStep==10&&campaignMenu.navigation.page==CampaignMenu::Page::Briefing){key=SDL_SCANCODE_RETURN;++localMenuStep;}
                if(key!=SDL_SCANCODE_UNKNOWN){SDL_Event press{};press.type=SDL_EVENT_KEY_DOWN;press.key.windowID=SDL_GetWindowID(window);press.key.scancode=key;press.key.down=true;
                    if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot queue local co-op menu key");press.type=SDL_EVENT_KEY_UP;press.key.down=false;
                    if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot release local co-op menu key");}
            }
            if(localVersusLaunchCheck&&scene.active&&scene.game.duel.enabled&&scene.game.phase==lp::CampaignPhase::Success&&
                localDuelCapture==localDuelLoads&&localDuelCapture>localDuelConfirm){
                if(localDuelGuestCloses)running=false;
                else if(detachedDuelResult||(menuLocalVersusCheck&&localDuelLoads==2)){
                    SDL_Event press{};press.type=SDL_EVENT_KEY_DOWN;press.key.windowID=SDL_GetWindowID(window);press.key.scancode=SDL_SCANCODE_RETURN;press.key.down=true;
                    if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot queue local duel result OK");
                    press.type=SDL_EVENT_KEY_UP;press.key.down=false;
                    if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot release local duel result OK");
                    ++localDuelConfirm;
                }
            }
            if(pauseCheck){
                if(totalFrames==21){if(!missionPause.opened)throw std::runtime_error("Escape did not open mission pause");pausedAt=scene.game.ticks;}
                if(totalFrames==29&&scene.game.ticks!=pausedAt)throw std::runtime_error("Offline mission advanced while paused");
                if(totalFrames==31&&missionPause.opened)throw std::runtime_error("Escape did not resume mission");
                if(totalFrames==41){if(!scene.freeCamera.active)throw std::runtime_error("F2 did not enable Freecam");freeAt=scene.game.ticks;}
                if(totalFrames==51&&(!hideGameplayHud||scene.game.ticks!=freeAt))throw std::runtime_error("Freecam advanced mission time or F3 did not hide the HUD");
                if(totalFrames==61&&scene.freeCamera.active)throw std::runtime_error("F2 did not restore the gameplay camera");
                if(totalFrames==101&&(scene.active||campaignMenu.navigation.page!=CampaignMenu::Page::Title))throw std::runtime_error("Pause exit did not return to Title");
                auto key=totalFrames==20||totalFrames==30||totalFrames==70?SDL_SCANCODE_ESCAPE:
                    totalFrames==40||totalFrames==60?SDL_SCANCODE_F2:totalFrames==50?SDL_SCANCODE_F3:
                    totalFrames==80?SDL_SCANCODE_UP:totalFrames==95?SDL_SCANCODE_LEFT:totalFrames==90||totalFrames==100?SDL_SCANCODE_RETURN:SDL_SCANCODE_UNKNOWN;
                if(key!=SDL_SCANCODE_UNKNOWN){SDL_Event press{};press.type=SDL_EVENT_KEY_DOWN;press.key.windowID=SDL_GetWindowID(window);press.key.scancode=key;press.key.down=true;
                    if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot queue pause test key");press.type=SDL_EVENT_KEY_UP;press.key.down=false;
                    if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot release pause test key");}
            }
            if(versusRematchCheck&&resultsFrames>=12&&scene.active&&scene.game.phase==lp::CampaignPhase::Success){
                SDL_Scancode code=SDL_SCANCODE_UNKNOWN;
                if(versusStarts.size()==1&&online.host()&&rematchInputStage<2)
                    code=rematchInputStage==0?SDL_SCANCODE_RIGHT:SDL_SCANCODE_RETURN;
                else if(versusStarts.size()==2&&!online.host()&&rematchInputStage==0)
                    code=SDL_SCANCODE_RETURN;
                if(code!=SDL_SCANCODE_UNKNOWN){
                    SDL_Event key{};key.type=SDL_EVENT_KEY_DOWN;key.key.windowID=SDL_GetWindowID(window);key.key.scancode=code;key.key.down=true;
                    if(!SDL_PushEvent(&key))throw std::runtime_error("Cannot queue isolated Versus result key");
                    key.type=SDL_EVENT_KEY_UP;key.key.down=false;
                    if(!SDL_PushEvent(&key))throw std::runtime_error("Cannot release isolated Versus result key");
                    ++rematchInputStage;
                }
            }
            if(coopFailureCheck&&scene.active&&scene.game.coop&&(online.host()||receivedMissionSnapshot)){
                const auto& game=scene.game;const auto& guest=game.actor(1);
                if(game.phase==lp::CampaignPhase::Playing&&game.health>0&&game.recoverTicks>0&&guest.reviveTicks>0)
                    fixtureRevived|=game.health==lp::PlayerState::maximumHealth&&game.heat==300000;
                if(fixtureRevived&&game.health>0&&guest.health>0&&!game.recoverTicks&&!game.hitReactionTicks&&!guest.reviveTicks)
                    fixtureRecovered=true;
                if(fixtureRecovered&&game.phase==lp::CampaignPhase::Playing&&game.health>0&&guest.health==0)fixtureSawGuestDown=true;
                auto tap=[&](SDL_Scancode code){
                    SDL_Event key{};key.type=SDL_EVENT_KEY_DOWN;key.key.windowID=SDL_GetWindowID(window);key.key.scancode=code;key.key.down=true;
                    if(!SDL_PushEvent(&key))throw std::runtime_error("Cannot queue isolated co-op key");
                    key.type=SDL_EVENT_KEY_UP;key.key.down=false;
                    if(!SDL_PushEvent(&key))throw std::runtime_error("Cannot release isolated co-op key");
                };
                if(!online.host()&&!fixturePickup&&!fixtureRevived&&game.phase==lp::CampaignPhase::Playing&&game.health==0&&
                   game.ticks>=30&&guest.health>0){tap(SDL_SCANCODE_F);fixturePickup=true;}
                if(game.phase==lp::CampaignPhase::Failed&&game.allPlayersDown()){
                    fixtureSawFailure=true;
                    if(online.host()&&!fixtureResultKey){++fixtureFailedFrames;
                        if(fixtureFailedFrames==12||fixtureFailedFrames==36)tap(SDL_SCANCODE_RETURN);
                        if(fixtureFailedFrames>=36)fixtureResultKey=true;}
                }
            }
            if(replayKeyboard&&replayCompared&&((resultsFrames>=6&&resultKeyStage<2)||
                (!scene.active&&replayResultAction!="confirm"&&resultKeyStage>=2&&totalFrames%8==0&&resultKeyStage<6))){
                SDL_Event key{};key.type=SDL_EVENT_KEY_DOWN;key.key.windowID=SDL_GetWindowID(window);key.key.down=true;
                key.key.scancode=replayResultAction=="retry"&&resultKeyStage==0?SDL_SCANCODE_RIGHT:SDL_SCANCODE_RETURN;
                if(!SDL_PushEvent(&key))throw std::runtime_error("Cannot queue isolated result key");key.type=SDL_EVENT_KEY_UP;key.key.down=false;
                if(!SDL_PushEvent(&key))throw std::runtime_error("Cannot release isolated result key");++resultKeyStage;
            }
            if(menuCheck&&totalFrames>=10&&totalFrames%8==2&&menuCheckStep<38){
                constexpr SDL_Scancode sequence[]{SDL_SCANCODE_LEFT,SDL_SCANCODE_RETURN,SDL_SCANCODE_DOWN,SDL_SCANCODE_RETURN,SDL_SCANCODE_LEFT,
                    SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN,SDL_SCANCODE_UP,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RIGHT,SDL_SCANCODE_RIGHT,
                    SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN,SDL_SCANCODE_ESCAPE,SDL_SCANCODE_ESCAPE,
                    SDL_SCANCODE_RIGHT,SDL_SCANCODE_RETURN,SDL_SCANCODE_ESCAPE,SDL_SCANCODE_RIGHT,SDL_SCANCODE_RETURN,SDL_SCANCODE_LEFT,
                    SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_RIGHT,
                    SDL_SCANCODE_DOWN,SDL_SCANCODE_RIGHT,SDL_SCANCODE_ESCAPE,SDL_SCANCODE_LEFT,SDL_SCANCODE_LEFT,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN};
                SDL_Event press{};press.type=SDL_EVENT_KEY_DOWN;press.key.windowID=SDL_GetWindowID(window);press.key.scancode=sequence[menuCheckStep++];press.key.down=true;
                if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot queue isolated native menu key");press.type=SDL_EVENT_KEY_UP;press.key.down=false;
                if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot release isolated native menu key");
            }
            if(menuCheck&&scene.active&&scene.game.phase==lp::CampaignPhase::Dialogue&&
               ((menuRadioKeys==0&&capturedDialogueStages.contains("partial"))||(menuRadioKeys==1&&capturedDialogueStages.contains("full")))){
                SDL_Event press{};press.type=SDL_EVENT_KEY_DOWN;press.key.windowID=SDL_GetWindowID(window);press.key.scancode=SDL_SCANCODE_RETURN;press.key.down=true;
                if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot queue dialogue reveal key");
                press.type=SDL_EVENT_KEY_UP;press.key.down=false;if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot release dialogue reveal key");
                ++menuRadioKeys;
            }
            if(helpReaderCheck&&totalFrames>=10&&totalFrames%12==2&&helpReaderStep<8){
                constexpr SDL_Scancode sequence[]{SDL_SCANCODE_RIGHT,SDL_SCANCODE_LEFT,SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_RIGHT,SDL_SCANCODE_LEFT,SDL_SCANCODE_ESCAPE};
                SDL_Event press{};press.type=SDL_EVENT_KEY_DOWN;press.key.windowID=SDL_GetWindowID(window);press.key.scancode=sequence[helpReaderStep++];press.key.down=true;
                if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot queue isolated Help key");press.type=SDL_EVENT_KEY_UP;press.key.down=false;
                if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot release isolated Help key");
            }
            if(historyCheck&&totalFrames>=10&&totalFrames%10==2&&historyCheckStep<22){
                constexpr SDL_Scancode sequence[]{SDL_SCANCODE_RIGHT,SDL_SCANCODE_RETURN,SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_RETURN,
                    SDL_SCANCODE_PAGEDOWN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RIGHT,SDL_SCANCODE_ESCAPE,SDL_SCANCODE_RIGHT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_RIGHT,
                    SDL_SCANCODE_SLASH,SDL_SCANCODE_UNKNOWN,SDL_SCANCODE_RETURN,SDL_SCANCODE_SLASH,SDL_SCANCODE_BACKSPACE,SDL_SCANCODE_UNKNOWN,SDL_SCANCODE_RETURN,SDL_SCANCODE_ESCAPE};
                int index=historyCheckStep++;SDL_Event press{};
                if(index==15||index==19){press.type=SDL_EVENT_TEXT_INPUT;press.text.windowID=SDL_GetWindowID(window);press.text.text=index==15?"missing":"training";
                    if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot queue isolated history text");}
                else{press.type=SDL_EVENT_KEY_DOWN;press.key.windowID=SDL_GetWindowID(window);press.key.scancode=sequence[index];press.key.down=true;if(index==18)press.key.mod=SDL_KMOD_CTRL;
                    if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot queue isolated history key");press.type=SDL_EVENT_KEY_UP;press.key.down=false;
                    if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot release isolated history key");}
            }
            while(SDL_PollEvent(&event)){
                ImGui_ImplSDL3_ProcessEvent(&event);
                if(event.type==SDL_EVENT_QUIT)running=false;
                if(addressEditing){
                    std::string address=addressText.data();
                    if(event.type==SDL_EVENT_TEXT_INPUT){
                        for(unsigned char c:std::string_view(event.text.text))if(c>32&&c<127&&address.size()<127)address+=static_cast<char>(c);
                        addressText.fill(0);std::copy(address.begin(),address.end(),addressText.begin());continue;
                    }
                    if(event.type==SDL_EVENT_KEY_DOWN){
                        if(event.key.scancode==SDL_SCANCODE_V&&(event.key.mod&SDL_KMOD_CTRL)){
                            if(char* clip=SDL_GetClipboardText()){
                                address.clear();for(unsigned char c:std::string_view(clip))if(c>32&&c<127&&address.size()<127)address+=static_cast<char>(c);
                                SDL_free(clip);addressText.fill(0);std::copy(address.begin(),address.end(),addressText.begin());
                            }
                        }
                        if(event.key.scancode==SDL_SCANCODE_BACKSPACE&&!address.empty())addressText[address.size()-1]='\0';
                        if(event.key.scancode==SDL_SCANCODE_RETURN||event.key.scancode==SDL_SCANCODE_ESCAPE){
                            addressEditing=false;SDL_StopTextInput(window);
                        }continue;
                    }
                }
                if(bindingCapture>=0){
                    auto& target=local.engaged()?local.seats[settingsSeat].settings:config;
                    auto* pad=local.engaged()?local.seats[settingsSeat].pad:gamepad;
                    const bool keyboard=local.engaged()?local.seats[settingsSeat].keyboard:target.input.value("device",std::string("keyboard"))=="keyboard";
                    int code=-1;
                    if(event.type==SDL_EVENT_KEY_DOWN&&!event.key.repeat){
                        if(event.key.scancode==SDL_SCANCODE_ESCAPE){bindingCapture=-1;continue;}
                        if(keyboard)code=event.key.scancode;
                    }else if(!keyboard&&pad&&event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN&&event.gbutton.which==SDL_GetGamepadID(pad)){
                        if(event.gbutton.button==SDL_GAMEPAD_BUTTON_START)continue; // Reserved for Pause.
                        code=event.gbutton.button;
                    }
                    else if(!keyboard&&pad&&event.type==SDL_EVENT_GAMEPAD_AXIS_MOTION&&event.gaxis.which==SDL_GetGamepadID(pad)&&event.gaxis.value>16000){
                        if(event.gaxis.axis==SDL_GAMEPAD_AXIS_LEFT_TRIGGER)code=32;
                        if(event.gaxis.axis==SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)code=33;
                    }
                    if(code>=0){
                        auto guid=controllerGuid(pad);std::string key=keyboard?"keyboard":guid.empty()?"controller":"controller-"+guid;
                        auto defaults=keyboard?DesktopInput::defaultKeyboard():DesktopInput::defaultController();
                        auto bindings=target.input.value(key,lp::Json(defaults));
                        if(!bindings.is_array()||bindings.size()!=defaults.size())bindings=defaults;
                        for(int i=0;i<int(defaults.size());i++)if(i!=bindingCapture&&bindings[i]==code){
                            if(!keyboard&&((i==8&&bindingCapture==10)||(i==10&&bindingCapture==8)))continue;
                            bindings[i]=bindings[bindingCapture];
                        }
                        bindings[bindingCapture]=code;target.input[key]=std::move(bindings);
                        bindingCapture=-1;inputs.clear();local.clear();
                        if(local.engaged())saveSeat(settingsSeat);else if(!safeMode)saveSettings();
                        continue;
                    }
                }
                const int claiming=local.claim;
                if(local.engaged()&&(event.type==SDL_EVENT_KEY_DOWN||event.type==SDL_EVENT_KEY_UP)){
                    const auto key=DesktopInput::menuKey(event.key.scancode);
                    const bool p1Keyboard=local.seats[0].keyboard;
                    const bool pauseKeyboard=missionPause.opened&&(p1Keyboard||!local.seats[0].connected());
                    const bool resultKeyboard=p1Keyboard&&scene.active&&!missionPause.opened&&lp::ResultNavigation::active(scene.game.phase);
                    if(key&&(gamePage==GamePage::Seats||pauseKeyboard||resultKeyboard)){
                        if(event.type==SDL_EVENT_KEY_UP)local.event(event);
                        else if(!event.key.repeat){
                            if(gamePage==GamePage::Seats){
                                if(local.claim>=0){if(key==lp::Back){local.claim=-1;local.clear();}}
                                else seatMenuKeys.push_back(key);
                            }else if(gamePage!=GamePage::None||returnFromPauseOptions)campaignMenu.pending|=key;
                            else if(pauseKeyboard)missionPause.pending|=key;
                            else campaignMenu.results.pending|=key;
                        }
                        continue;
                    }
                }
                if(gamePage==GamePage::Seats&&local.claim<0&&!local.seats[0].keyboard&&
                   (event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN||event.type==SDL_EVENT_GAMEPAD_BUTTON_UP)&&event.gbutton.which==local.seats[0].id){
                    std::uint32_t key=0;
                    switch(event.gbutton.button){
                    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:key=1;break;
                    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:key=2;break;
                    case SDL_GAMEPAD_BUTTON_DPAD_UP:key=4;break;
                    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:key=8;break;
                    default:break;
                    }
                    if(key){if(event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN)seatMenuKeys.push_back(key);else local.event(event);continue;}
                }
                if(local.engaged()&&(splitCheck.empty()||event.type!=SDL_EVENT_WINDOW_FOCUS_LOST)&&local.event(event)){
                    if(claiming>=0&&local.claim<0&&event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN){
                        auto& seat=local.seats[claiming];seat.settings.input["device"]="controller";seat.settings.input["preferredController"]=seat.guid;saveSeat(claiming);pageStatus.clear();
                    }
                    continue;
                }
                if(gamePage!=GamePage::None&&!showHistory&&!showHelp&&(event.type==SDL_EVENT_KEY_DOWN||event.type==SDL_EVENT_KEY_UP)){
                    if(auto key=DesktopInput::menuKey(event.key.scancode);key){
                        if(event.type==SDL_EVENT_KEY_DOWN&&!event.key.repeat)campaignMenu.pending|=key;
                        continue;
                    }
                }
                if(event.type==SDL_EVENT_WINDOW_FOCUS_LOST){inputs.focus(false);toolsButtons=toolsChords=missionPause.pending=0;campaignMenu.pending=campaignMenu.results.pending=helpPanel.navigation.pending=historyPanel.navigation.pending=0;seatMenuKeys.clear();campaignMenu.radioConfirmPending=false;campaignMenu.results.analogReady=false;historyPanel.navigation.editing=false;haptics.stop(gamepad);hapticStatus.clear();}
                if(event.type==SDL_EVENT_WINDOW_FOCUS_GAINED)inputs.focus(true);
                if(inputPanel.event(event,config,gamepad?SDL_GetGamepadID(gamepad):0)){inputs.clear();continue;}
                if(showHistory&&!showPanel&&!showHelp&&!showDebugMenu&&historyPanel.event(event,smoke||(SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS))){inputs.clear();continue;}
                if(event.type==SDL_EVENT_KEY_DOWN||event.type==SDL_EVENT_KEY_UP){
                    if(event.type==SDL_EVENT_KEY_DOWN&&!event.key.repeat){
                        if(event.key.scancode==SDL_SCANCODE_F1){toggleTools();continue;}
                        if(event.key.scancode==SDL_SCANCODE_F2){toggleFreeCamera();continue;}
                        if(event.key.scancode==SDL_SCANCODE_F3&&scene.active){hideGameplayHud=!hideGameplayHud;continue;}
                    }
                    if(!showPanel&&!showHelp&&!showHistory&&!showDebugMenu&&scene.active&&
                       (missionPause.opened||scene.game.phase==lp::CampaignPhase::Playing||scene.game.phase==lp::CampaignPhase::Dialogue)){
                        auto nav=DesktopInput::menuKey(event.key.scancode);
                        if((nav==lp::Back)||(nav&&missionPause.opened)){
                            if(event.type==SDL_EVENT_KEY_UP)inputs.key(event.key.scancode,false);
                            else if(!event.key.repeat&&(smoke||(SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS))){
                                if(scene.freeCamera.active&&nav==lp::Back)toggleFreeCamera();
                                else if(!missionPause.opened){missionPause={};missionPause.opened=true;inputs.clear();}
                                else if(returnFromPauseOptions)campaignMenu.pending|=nav;
                                else missionPause.pending|=nav;
                            }continue;
                        }
                    }
                    // Dialogue is a modal, so preserve the same keyboard
                    // recovery key as menus/results, even in controller mode.
                    if((!automated||menuCheck)&&scene.active&&scene.game.phase==lp::CampaignPhase::Dialogue&&online.canControlResults()&&
                       !showPanel&&!showHelp&&!showHistory&&!showDebugMenu&&DesktopInput::menuKey(event.key.scancode)==lp::Confirm){
                        if(event.type==SDL_EVENT_KEY_UP)inputs.key(event.key.scancode,false);
                        else if(!event.key.repeat&&(smoke||(SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS)))campaignMenu.radioConfirmPending=true;
                        continue;
                    }
                    if(showHelp&&!showPanel&&!showHistory&&!showDebugMenu){auto key=DesktopInput::menuKey(event.key.scancode);
                        if(key){if(event.type==SDL_EVENT_KEY_DOWN&&!event.key.repeat&&(smoke||(SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS)))helpPanel.navigation.pending|=key;continue;}}
                    if((!scene.active||(lp::ResultNavigation::active(scene.game.phase)&&online.canControlResults()))&&!showPanel&&!showHelp&&!showHistory&&!showDebugMenu){auto menuKey=DesktopInput::menuKey(event.key.scancode);
                        if(menuKey){if(event.type==SDL_EVENT_KEY_UP)inputs.key(event.key.scancode,false);else if(!event.key.repeat&&(smoke||(SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS))){if(scene.active)campaignMenu.results.pending|=menuKey;else campaignMenu.pending|=menuKey;}continue;}}
                    if(event.type==SDL_EVENT_KEY_DOWN&&!event.key.repeat&&!showPanel){
                        if(event.key.scancode==SDL_SCANCODE_PAGEUP)config.fieldOfView=std::min(120.f,config.fieldOfView+2);
                        if(event.key.scancode==SDL_SCANCODE_PAGEDOWN)config.fieldOfView=std::max(30.f,config.fieldOfView-2);}
                    if(event.type==SDL_EVENT_KEY_UP)inputs.key(event.key.scancode,false);
                    else if(!event.key.repeat&&(!showPanel||!io.WantCaptureKeyboard||event.key.scancode==SDL_SCANCODE_ESCAPE))inputs.key(event.key.scancode,true);
                }
                if(event.type==SDL_EVENT_GAMEPAD_ADDED){auto selected=lp::preferredGamepad(config.input,gamepad?SDL_GetGamepadID(gamepad):0);
                    if(selected&&(!gamepad||selected!=SDL_GetGamepadID(gamepad))){
                        haptics.stop(gamepad);hapticStatus.clear();if(gamepad)SDL_CloseGamepad(gamepad);
                        gamepad=SDL_OpenGamepad(selected);toolsButtons=toolsChords=0;inputs.clear();inputPanel.cancel();}}
                if(event.type==SDL_EVENT_GAMEPAD_REMOVED&&gamepad&&SDL_GetGamepadID(gamepad)==event.gdevice.which){
                    haptics.stop(gamepad);hapticStatus.clear();SDL_CloseGamepad(gamepad);gamepad=nullptr;toolsButtons=toolsChords=0;inputs.clear();campaignMenu.results.pending=0;campaignMenu.results.analogReady=false;}
                if((event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN||event.type==SDL_EVENT_GAMEPAD_BUTTON_UP)&&gamepad&&event.gbutton.which==SDL_GetGamepadID(gamepad)){
                    auto button=static_cast<SDL_GamepadButton>(event.gbutton.button);bool down=event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN;
                    std::uint32_t bit=button==SDL_GAMEPAD_BUTTON_LEFT_STICK?1:button==SDL_GAMEPAD_BUTTON_RIGHT_STICK?2:button==SDL_GAMEPAD_BUTTON_DPAD_UP?4:button==SDL_GAMEPAD_BUTTON_DPAD_DOWN?8:0;
                    if(down)toolsButtons|=bit;else toolsButtons&=~bit;
                    std::uint32_t chords=(toolsButtons&3)==3?1u:(toolsButtons&5)==5?2u:(toolsButtons&10)==10?4u:0u;
                    if(chords!=toolsChords&&chords){if(chords==1)toggleTools();if(chords==2)toggleFreeCamera();if(chords==4&&scene.active)hideGameplayHud=!hideGameplayHud;inputs.clear();}
                    toolsChords=chords;
                    if(!down||!bit||!chords)inputs.button(button,down);
                    if(down&&config.input.value("device",std::string("keyboard"))=="keyboard"&&!showPanel&&!showHistory&&!showHelp&&(!scene.active||gamePage!=GamePage::None)){
                        campaignMenu.pending|=button==SDL_GAMEPAD_BUTTON_EAST?lp::Back:
                            button==SDL_GAMEPAD_BUTTON_SOUTH?lp::Confirm:DesktopInput::controllerAction(button);
                    }
                }
                if(event.type==SDL_EVENT_GAMEPAD_AXIS_MOTION&&gamepad&&event.gaxis.which==SDL_GetGamepadID(gamepad)){
                    if(event.gaxis.axis==SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)inputs.trigger(event.gaxis.value,1);
                    if(event.gaxis.axis==SDL_GAMEPAD_AXIS_LEFT_TRIGGER)inputs.trigger(event.gaxis.value,0);}
            }
            if(local.ready())seatRecoveryOffered=false;
            if(scene.active&&local.engaged()&&!local.ready()&&!seatRecoveryOffered&&gamePage!=GamePage::Seats&&
               !lp::ResultNavigation::active(scene.game.phase)){
                seatRecoveryOffered=true;missionPause.opened=true;seatsBack=GamePage::None;pageTo(GamePage::Seats);local.clear();
            }
            double padForward=0,padRight=0,padTurn=0,padPitch=0;
            if(fovCheck){
                auto keys=[&](SDL_Scancode key,int count){for(int index=0;index<count;index++){
                    SDL_Event press{};press.type=SDL_EVENT_KEY_DOWN;press.key.windowID=SDL_GetWindowID(window);press.key.scancode=key;press.key.down=true;
                    if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot queue isolated FOV key");
                    press.type=SDL_EVENT_KEY_UP;press.key.down=false;if(!SDL_PushEvent(&press))throw std::runtime_error("Cannot release isolated FOV key");}};
                if(totalFrames==10)keys(SDL_SCANCODE_PAGEUP,100);
                if(totalFrames==11){if(config.fieldOfView!=120)throw std::runtime_error("Page Up did not stop at 120 degrees");fovStages[0]=true;}
                if(totalFrames==40)keys(SDL_SCANCODE_PAGEDOWN,100);
                if(totalFrames==41){if(config.fieldOfView!=30)throw std::runtime_error("Page Down did not stop at 30 degrees");fovStages[1]=true;}
                if(totalFrames==70){config.fieldOfView=56;keys(SDL_SCANCODE_PAGEUP,1);}
                if(totalFrames==71){if(config.fieldOfView!=58)throw std::runtime_error("FOV key step differs from two degrees");fovStages[2]=true;keys(SDL_SCANCODE_PAGEDOWN,1);}
                if(totalFrames==72){if(config.fieldOfView!=56)throw std::runtime_error("FOV key step did not return to default");
                    auto path=data/"fov-config.json";config.save(path);if(lp::Config::load(path).fieldOfView!=56)throw std::runtime_error("FOV did not persist");fovStages[3]=true;}
            }
            if(SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS){
                if(gamepad&&(scene.freeCamera.active||config.input.value("device",std::string("keyboard"))=="controller")){auto axis=[&](SDL_GamepadAxis which){double v=SDL_GetGamepadAxis(gamepad,which)/32767.0;double zone=std::clamp(config.input.value("deadZone",.2),0.0,.8);
                        return std::abs(v)<zone?0.0:std::copysign(std::min(1.0,(std::abs(v)-zone)/(1-zone)),v);};
                    padRight=axis(SDL_GAMEPAD_AXIS_LEFTX);padForward=-axis(SDL_GAMEPAD_AXIS_LEFTY);padTurn=axis(SDL_GAMEPAD_AXIS_RIGHTX);padPitch=-axis(SDL_GAMEPAD_AXIS_RIGHTY);}
            }
            const bool freeControl=!pauseCheck&&scene.active&&scene.freeCamera.active&&!showPanel&&!showHelp&&!showHistory&&!showDebugMenu&&
                (SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS);
            if(SDL_GetWindowRelativeMouseMode(window)!=freeControl)SDL_SetWindowRelativeMouseMode(window,freeControl);
            if(freeControl){float mx=0,my=0;SDL_GetRelativeMouseState(&mx,&my);const bool* keys=SDL_GetKeyboardState(nullptr);
                double rise=(keys[SDL_SCANCODE_E]?1.:0.)-(keys[SDL_SCANCODE_Q]?1.:0.);
                if(gamepad)rise+=(SDL_GetGamepadButton(gamepad,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)?1.:0.)-(SDL_GetGamepadButton(gamepad,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)?1.:0.);
                scene.freeCamera.move(dt,padForward+keys[SDL_SCANCODE_W]-keys[SDL_SCANCODE_S],padRight+keys[SDL_SCANCODE_D]-keys[SDL_SCANCODE_A],rise,
                    -mx*.003-padTurn*2*dt,-my*.003+padPitch*2*dt,keys[SDL_SCANCODE_LSHIFT]||keys[SDL_SCANCODE_RSHIFT]);}
            if(startupCheck&&std::chrono::duration<double>(Time::now()-sessionStart).count()>=3)running=false;
            auto peerNow=lp::networkSeconds();
            auto localFailure=[&](const std::string& reason){inlineLocalPending=inlineGuestWaiting=false;localStartup.cancel();disconnectOnline();
                campaignMenu.navigation.page=CampaignMenu::Page::LocalCoop;showPanel=false;localStatus=reason;
                log<<"Local co-op startup: "<<reason<<'\n';log.flush();inputs.clear();};
            auto connectionLost=[&](std::string reason){
                if(inlineLocalPending||inlineGuestWaiting){localFailure(reason);return;}
                if(inlineLocalSession()){
                    if(scene.active&&scene.game.duel.enabled&&scene.game.phase==lp::CampaignPhase::Success){
                        // Each player may read their score after the other leaves.
                        disconnectOnline();detachedDuelResult=true;showPanel=false;missionPause={};returnFromPauseOptions.reset();inputs.clear();
                    }else returnFromLocalMatch();
                    log<<"Local session closed: "<<reason<<'\n';log.flush();return;
                }
                if(nativeOnline){transport.close();pageTo(GamePage::Online);pageStatus=reason;showPanel=false;inputs.clear();return;}
                error=reason;showPanel=true;inputs.clear();transport.close();log<<"Online stopped: "<<error<<'\n';log.flush();
            };
            localStartup.tick(peerNow);if(auto message=localStartup.takeMessage()){
                error=*message;
                if(inlineLocalPending&&!message->starts_with("Two profiles launched"))localFailure(*message);
            }
            if((inlineLocalPending||inlineGuestWaiting)&&peerNow>=localDeadline&&online.phase()!=lp::SessionPhase::Lobby)
                localFailure(lp::tr("The second window did not connect. Select Back to retry."));
            if(lobbyCheck&&online.phase()==lp::SessionPhase::Lobby)++lobbyFrames;
            if(online.active()){
                for(const auto& message:transport.poll())online.receive(message,peerNow);
                online.update(peerNow);
                if(recoveringWorld&&online.host()&&online.phase()==lp::SessionPhase::Lobby)
                    online.startMission(scene.missionNumber,scene.game.friendlyFire,peerNow);
                if(networkSmoke&&!menuLocalCheck&&online.host()&&online.phase()==lp::SessionPhase::Lobby)online.startMission(onlineGameMode=="versus"?37:1,false,peerNow);
                if(!transport.error().empty())online.close("Transport: "+transport.error());
                if(auto start=online.takeStart()){
                    inlineGuestWaiting=false;publishedSelector.reset();
                    if(versusRematchCheck)versusStarts.push_back(start->serial);
                    receivedMissionSnapshot=false;
                    selectedMission=start->mission;trainingMode=false;
                    if(!(recoveringWorld&&online.host())){
                        auto retainedRecord=recordSession;auto retainedHistorySaved=historySaved;
                        loadScene();
                        if(recoveringWorld){recordSession=retainedRecord;historySaved=retainedHistorySaved;}
                    }
                    inputs.clear();prediction.clear();onlinePress=0;
                    if(scene.active){if(!recoveringWorld||!online.host())scene.game.enableCoop(scene.collision);scene.game.friendlyFire=scene.game.duel.enabled||start->friendlyFire;
                        if(online.host()&&resumeCheckpoint){if(resumeCheckpoint->mission!=selectedMission)throw std::runtime_error("Select the checkpoint's mission to resume");
                            lp::restoreCampaignState(scene.game,resumeCheckpoint->state);resumeCheckpoint.reset();requestResume=false;}
                        scene.localActor=online.host()?0:1;online.loaded(start->serial,peerNow);snapshotTime=peerNow;
                        if(localVersusLaunchCheck&&scene.game.duel.enabled){
                            ++localDuelLoads;
                            if(online.host()){
                                scene.game.duel.limitTicks=105;
                                scene.game.duel.points=scene.game.duel.displayedPoints={830,590};
                            }
                        }
                        if(recoveringWorld&&online.host()){
                            if(reconnectCheck&&lp::campaignState(scene.game)!=retainedReconnectState)throw std::runtime_error("Reconnect changed the host's paused world");
                            reconnectVerified=true;recoveringWorld=false;showPanel=false;log<<"Reconnect retained authoritative world at tick "<<scene.game.ticks<<'\n';}
                        log<<"Native co-op mission "<<selectedMission<<" loaded; serial="<<start->serial<<'\n';}
                    else online.close("Mission loading failed: "+error);
                }
                if(auto snapshot=online.takeSnapshot()){
                    try{
                        if((!scene.active&&snapshot->state.at("phase")!=lp::Json(lp::CampaignPhase::Menu))||snapshot->state.at("missionKey")!=(scene.missionNumber==37?std::string("arena"):lp::missionId(scene.missionNumber).key()))throw std::runtime_error("Snapshot mission does not match loaded geometry");
                        int receivedTicks=snapshot->state.at("ticks").get<int>();int advanced=receivedMissionSnapshot?std::max(0,receivedTicks-scene.game.ticks):0;
                        receivedMissionSnapshot=true;activeTicks+=advanced;totalActiveTicks+=advanced;
                        prediction.reconcile(scene.game,scene.collision,*snapshot);snapshotTime=peerNow;
                        if(recoveringWorld){reconnectVerified=true;recoveringWorld=false;showPanel=false;log<<"Reconnect received retained authoritative world at tick "<<scene.game.ticks<<'\n';}
                        scene.seconds=scene.game.seconds;scene.walking=scene.game.actor(1).walking;scene.walkFrames=scene.game.actor(1).walkFrames;
                    }catch(const std::exception& failure){online.close(failure.what());}
                }
                auto remoteCues=online.takeCues();scene.game.cues.insert(scene.game.cues.end(),remoteCues.begin(),remoteCues.end());
                if(reconnectCheck&&online.host()&&!reconnectCut&&scene.active&&scene.game.ticks>=60&&online.phase()==lp::SessionPhase::Playing){
                    retainedReconnectState=lp::campaignState(scene.game);reconnectCut=true;transport.close();online.close("Controlled TCP interruption for reconnect acceptance");
                }
                if(!online.active())connectionLost(online.error());
            }
            if(inlineGuestWaiting&&online.phase()==lp::SessionPhase::Lobby)localStatus=onlineGameMode=="versus"?lp::tr("Connected. Starting Points Duel..."):lp::tr("Connected. The host chooses the mission.");
            if(mirrorLocalSelector()){
                showPanel=false;
                if(const auto& selector=online.selector()){
                    selectedChapter=selector->chapter;campaignMenu.stage=selector->stage;
                    campaignMenu.navigation.page=selectorPage(selector->page);
                }
            }
            if(inlineLocalPending&&online.host()&&online.phase()==lp::SessionPhase::Lobby){
                inlineLocalPending=false;campaignMenu.pending=0;showPanel=false;inputs.clear();
                if(onlineGameMode=="versus"){localStatus=lp::tr("Connected. Starting Points Duel...");playMission();}
                else{campaignMenu.navigation.page=CampaignMenu::Page::Areas;campaignMenu.navigation.row=0;}
            }
            if(reconnectCheck&&!reconnectVerified&&online.recoverable()&&scene.active){
                if(online.phase()==lp::SessionPhase::Disconnected){
                    if(disconnectedReadOnlyState.is_null())disconnectedReadOnlyState=lp::campaignState(scene.game);
                    if(!disconnectedUiRequestsChecked){playMission();connectOnline(!online.host());disconnectedUiRequestsChecked=true;}
                    if(online.offline()||online.ownsWorld()||online.canControlResults()||online.canStartMission()||lp::campaignState(scene.game)!=disconnectedReadOnlyState)
                        throw std::runtime_error("Disconnected UI requests changed retained authority/world");
                    ++disconnectedReadOnlyFrames;
                }
                if(!reconnectAt)reconnectAt=peerNow+(online.host()?1:2);
                if(peerNow>=reconnectAt){reconnectAt=peerNow+5;reconnectOnline();}
            }
            // A local two-window test must continue simulating the host while
            // focus is on Player2. Focus loss still clears held inputs above.
            scene.paused=weatherCheck||(recoveringWorld&&!online.host())||(online.phase()==lp::SessionPhase::Disconnected&&scene.game.coop)||
                (online.active()?online.phase()!=lp::SessionPhase::Playing:(missionPause.opened||(local.engaged()&&!local.ready())||scene.freeCamera.active||showPanel||showHelp||showHistory||showDebugMenu||(!smoke&&!(SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS))));
            gameAudio.pause(scene.active&&scene.paused&&!online.active());
            diagnostics.beat("simulation");
            // Catch up in bounded batches so a long driver/OS stall cannot
            // starve window events or overflow online queues. Pending unpaused
            // time remains in Clock; explicitly paused time is not simulated.
            int steps=clock.advance(scene.paused?std::min(dt,lp::tickSeconds):dt,8);ticks+=steps;totalTicks+=steps;
            for(int step=0;step<steps;step++){previous=current;
                campaignMenu.results.sync(scene.active?scene.game.phase:lp::CampaignPhase::Menu,scene.missionNumber);auto input=inputs.consume();
                lp::ButtonFrame localGuest{};std::array<double,4> guestAxes{};
                if(local.engaged()){
                    input=local.seats[0].input.consume();localGuest=local.seats[1].input.consume();
                    auto axes=local.seats[0].axes();padForward=axes[0];padRight=axes[1];padTurn=axes[2];padPitch=axes[3];guestAxes=local.seats[1].axes();
                    if(scene.active&&!missionPause.opened&&gamePage==GamePage::None&&
                        !lp::ResultNavigation::active(scene.game.phase)&&
                        ((input.pressed|localGuest.pressed)&lp::Pause)){
                        missionPause={};missionPause.opened=true;scene.paused=true;local.clear();input={};localGuest={};
                    }
                }
                bool nativeMenu=!scene.active&&!showPanel&&!showHelp&&!showHistory&&!showDebugMenu;
                if(gamePage!=GamePage::None&&!showHistory&&!showHelp){if(bindingCapture<0&&!addressEditing&&local.claim<0){
                    const std::uint32_t direction=padRight>.5?2:padRight<-.5?1:padForward>.5?4:padForward<-.5?8:0;
                    if(gamePage==GamePage::Seats){
                        if(direction&&direction!=menuAnalogDirection)seatMenuKeys.push_back(direction);
                        if(input.pressed)seatMenuKeys.push_back(input.pressed);
                    }else{campaignMenu.pending|=input.pressed;if(direction!=menuAnalogDirection)campaignMenu.pending|=direction;}
                    menuAnalogDirection=direction;
                }}
                else if(nativeMenu){campaignMenu.pending|=input.pressed;
                    std::uint32_t direction=padRight>.5?2:padRight<-.5?1:padForward>.5?4:padForward<-.5?8:0;
                    if(direction!=menuAnalogDirection)campaignMenu.pending|=direction;menuAnalogDirection=direction;
                }else if(scene.active&&missionPause.opened&&!showPanel&&!showHelp&&!showHistory&&!showDebugMenu){
                    std::uint32_t direction=padRight>.5?2:padRight<-.5?1:padForward>.5?4:padForward<-.5?8:0;
                    auto buttons=input.pressed&~lp::Pause;if(input.pressed&lp::Pause)buttons|=lp::Back;
                    if(direction!=menuAnalogDirection)buttons|=direction;menuAnalogDirection=direction;
                    if(returnFromPauseOptions)campaignMenu.pending|=buttons;else missionPause.pending|=buttons;
                }else if(scene.active&&lp::ResultNavigation::active(scene.game.phase)&&online.canControlResults()&&!showPanel&&!showHelp&&!showHistory&&!showDebugMenu){
                    campaignMenu.results.pending|=input.pressed;
                    campaignMenu.results.analog(padRight>.5?2:padRight<-.5?1:padForward>.5?4:padForward<-.5?8:0);
                }else if(showHelp&&!showPanel&&!showHistory&&!showDebugMenu){helpPanel.navigation.pending|=input.pressed;
                    std::uint32_t direction=padRight>.5?2:padRight<-.5?1:padForward>.5?4:padForward<-.5?8:0;
                    if(direction!=menuAnalogDirection)helpPanel.navigation.pending|=direction;menuAnalogDirection=direction;
                }else if(showHistory&&!showPanel&&!showHelp&&!showDebugMenu){historyPanel.navigation.pending|=input.pressed;
                    std::uint32_t direction=padRight>.5?2:padRight<-.5?1:padForward>.5?4:padForward<-.5?8:0;
                    if(direction!=menuAnalogDirection)historyPanel.navigation.pending|=direction;menuAnalogDirection=direction;
                }else{menuAnalogDirection=0;if((input.pressed&lp::Pause)||((input.pressed&lp::Back)&&(showHelp||showHistory||showDebugMenu||showPanel||scene.freeCamera.active))){if(showHelp)showHelp=false;else if(showHistory)showHistory=false;else if(showDebugMenu)showDebugMenu=false;else if(showPanel)showPanel=false;
                    else if(scene.freeCamera.active)toggleFreeCamera();else if(scene.active){missionPause={};missionPause.opened=true;}
                    inputs.clear();if(!online.active())scene.paused=missionPause.opened||scene.freeCamera.active||showPanel||showHelp||showHistory||showDebugMenu;}}
                input.held&=~lp::Pause;input.pressed&=~lp::Pause;
                localGuest.held&=~lp::Pause;localGuest.pressed&=~lp::Pause;
                current.y+=(turntable?0.3:0)*lp::tickSeconds;
                if(input.held&1)current.y-=lp::tickSeconds;if(input.held&2)current.y+=lp::tickSeconds;
                current.y+=padRight*lp::tickSeconds;
                auto controls=input.held|input.pressed;
                if(sceneSmoke){controls=4;padForward=padRight=padTurn=0;}
                lp::CampaignInput command{std::clamp(((controls&4)?1.0:0)-((controls&8)?1.0:0)+padForward,-1.0,1.0),
                    std::clamp(((controls&2)?1.0:0)-((controls&1)?1.0:0)+padRight,-1.0,1.0),
                    std::clamp(((controls&32)?1.0:0)-((controls&16)?1.0:0)+padTurn,-1.0,1.0),controls,input.pressed,padPitch};
                if(trainingCheck){command={};if(scene.game.phase==lp::CampaignPhase::Success&&resultsFrames>=12)command.pressed=lp::Confirm;}
                if(combatSmoke||pilotSmoke){command={};if(scene.game.phase==lp::CampaignPhase::Playing||scene.game.phase==lp::CampaignPhase::Dialogue)command=scene.game.testPilot();}
                if(mission2Smoke){command={};
                    if(scene.game.phase==lp::CampaignPhase::Dialogue)command.pressed=lp::Confirm;
                    else if(scene.game.phase==lp::CampaignPhase::Playing&&scene.game.postAction<0){
                        for(size_t i=0;i<scene.game.posts.size();i++)if(scene.game.mission.objects[i].type==1&&!scene.game.posts[i].active&&!scene.game.posts[i].rising){
                            auto point=scene.game.mission.objects[i].position;point.z+=150;scene.player.position=scene.player.previous=point;
                            command.pressed=lp::Attack;break;}
                    }}
                if(reloadCheck){command={};int tick=scene.game.ticks;command.forward=(tick<6||tick>=12)?1:0;if(tick==0)command.pressed=lp::Reload;}
                if(effectsCheck){command={};if(scene.game.phase==lp::CampaignPhase::Dialogue)command.pressed=lp::Confirm;
                    else{
                        if(scene.game.ticks==65&&scene.game.weaponType==2)scene.game.equip(scene.game.activeSlot^1);
                        if(scene.game.ticks<54||scene.game.ticks==66)command.held=lp::Attack;
                        if(scene.game.ticks<14){command.held|=lp::MoveCamera;command.pitch=1;}
                        else command.held|=lp::MoveCamera; // Keep corpse/stage targets from overriding the firing direction.
                    }}
                if(grenadeCheck){command={};if(scene.game.phase==lp::CampaignPhase::Dialogue)command.pressed=lp::Confirm;
                    else if(scene.player.grounded&&scene.game.shotSequence==0&&!scene.game.grenadeTicks)command.pressed=lp::Grenade;}
                if(anchorCheck){command={};if(scene.game.phase==lp::CampaignPhase::Dialogue)command.pressed=lp::Confirm;
                    else if(!anchorFixturePressed&&scene.game.phase==lp::CampaignPhase::Playing&&scene.player.grounded){command.pressed=lp::Anchor;anchorFixturePressed=true;}}
                if(humanPoseCheck){command={};if(scene.game.phase==lp::CampaignPhase::Dialogue)command.pressed=lp::Confirm;
                    else if(scene.game.phase==lp::CampaignPhase::Playing&&scene.player.grounded){
                        if(humanPoseInputTicks<25){command.held=lp::MoveCamera;command.right=-1;}
                        else if(humanPoseInputTicks<48){command.held=lp::Attack;command.forward=-1;}
                        else if(humanPoseInputTicks==48)command.pressed=lp::Anchor;
                        ++humanPoseInputTicks;}}
                if(startupVehicleCheck)command={};
                if(equipmentCheck)command={};
                if(vehicleCheck){command={};command.forward=1;if(scene.game.ticks==2)command.pressed=lp::Attack;
                    if(scene.game.ticks==40)command.pressed=lp::Grenade;}
                if(chapterSmoke){command={};
                    if(scene.game.phase==lp::CampaignPhase::Dialogue)command.pressed=lp::Confirm;
                    else if(scene.game.phase==lp::CampaignPhase::Playing&&scene.game.ticks>=120){
                        for(size_t index=0;index<scene.game.enemies.size();index++)scene.game.damageEnemy(index,50000);
                        if(selectedMission==4&&scene.game.mission.objects[4].enabled){auto goal=scene.game.mission.objects[4].position;
                            if(auto floor=scene.collision.ground(goal,32767))goal.y=*floor;scene.player.position=scene.player.previous=goal;}
                    }}
                bool typeB=config.input.value("controlScheme",std::string("A"))=="B";
                if(online.ownsWorld()){scene.game.testing=scene.game.duel.enabled&&!scene.game.duel.training?lp::TestingOptions{}:config.testing;scene.game.controlTypeB=typeB;}
                lp::CampaignInput guestCommand;
                if(local.engaged()&&scene.active){
                    auto& game=scene.game;game.controlTypeB=local.seats[0].typeB();game.actor(1).controlTypeB=local.seats[1].typeB();
                    game.testing=game.duel.enabled?lp::TestingOptions{}:local.seats[0].settings.testing;
                    game.actor(1).testing=game.duel.enabled?lp::TestingOptions{}:local.seats[1].settings.testing;
                    if(game.phase==lp::CampaignPhase::Playing&&local.ready())guestCommand=lp::LocalSeats::command(localGuest,guestAxes);
                    if(!local.ready()||missionPause.opened||gamePage!=GamePage::None){command={};guestCommand={};}
                    if(splitCheck=="coop"&&game.phase==lp::CampaignPhase::Playing&&!scene.paused){
                        if(!splitDown){game.actor(1).player.position=game.player.position;game.actor(1).health=0;command.pressed=lp::Pickup;splitDown=true;}
                        else if(game.actor(1).health>0){splitRevived=true;lp::Campaign::ActorScope guest(game,1);guestCommand=game.testPilot();}
                    }else if(splitCheck=="coop"&&game.phase==lp::CampaignPhase::Dialogue)command.pressed=lp::Confirm;
                }
                if(coopSmoke){command={};if(scene.game.phase==lp::CampaignPhase::Playing||scene.game.phase==lp::CampaignPhase::Dialogue){lp::Campaign::ActorScope guest(scene.game,1);guestCommand=scene.game.testPilot();}}
                if(coopFailureCheck&&scene.active&&scene.game.phase==lp::CampaignPhase::Dialogue){command={};if(!online.host())command.pressed=lp::Confirm;}
                if(networkSmoke&&!coopFailureCheck){command={};if(!online.host()&&scene.active&&(scene.game.phase==lp::CampaignPhase::Playing||scene.game.phase==lp::CampaignPhase::Dialogue)){
                    if(scene.game.duel.enabled)command=scene.game.duelTestPilot(scene.collision);else {lp::Campaign::ActorScope guest(scene.game,1);command=scene.game.testPilot();}}
                    else if(!versusRematchCheck&&scene.active&&(scene.game.phase==lp::CampaignPhase::Success||scene.game.phase==lp::CampaignPhase::Failed)){
                        if(scene.game.duel.enabled&&!online.host())command.pressed=lp::Confirm;
                        if(!scene.game.duel.enabled&&online.host()&&resultsFrames>=(scene.game.coopDebrief?45:12))command.pressed=lp::Confirm;
                    }}
                if(reviveCheck){command={};if(scene.game.ticks==0)command.pressed=lp::Pickup;if(scene.game.ticks>90)guestCommand.forward=1;}
                bool consumeReplay=!replayInput.empty()&&scene.active&&!scene.paused&&replayIndex<replayTape.size();
                if(!replayInput.empty()){
                    command={};guestCommand={};
                    if(consumeReplay)command=replayTape[replayIndex];
                    else if(replayCompared&&resultsFrames>=3&&!replayKeyboard)command.pressed=lp::Confirm;
                }
                campaignMenu.syncMessage(scene.game);
                if((!automated||menuCheck)&&!missionPause.opened&&scene.game.phase==lp::CampaignPhase::Dialogue){
                    const double radioNow=ImGui::GetTime();
                    if(std::exchange(campaignMenu.radioConfirmPending,false)||(command.pressed&(lp::Confirm|lp::Attack)))campaignMenu.message.confirm(radioNow);
                    command.pressed&=~(lp::Confirm|lp::Attack);
                    if(!showPanel&&!showHelp&&!showHistory&&!showDebugMenu&&online.canControlResults()&&campaignMenu.message.takeClosed(radioNow)){
                        command.pressed|=lp::Confirm;
                        if(menuCheck)menuRadioAcknowledged=true;
                    }
                }
                if(scene.active&&!missionPause.opened&&lp::ResultNavigation::active(scene.game.phase)&&online.canControlResults()&&!showPanel&&!showHelp&&!showHistory&&!showDebugMenu){campaignMenu.results.pending|=command.pressed;command={};}
                int beforeTick=scene.game.ticks;size_t beforeCues=scene.game.cues.size();
                if(online.active()){
                    if((missionPause.opened||showPanel||showHelp||showHistory||showDebugMenu)&&!networkSmoke)command={};
                    command.pressed|=std::exchange(onlinePress,0u);
                    if(online.phase()==lp::SessionPhase::Playing&&scene.active){
                        if(online.host()){
                            auto remote=online.consumeInput(peerNow);auto& game=scene.game;game.actor(1).controlTypeB=remote.typeB;
                            if(coopFailureCheck&&game.phase==lp::CampaignPhase::Playing){
                                if(fixtureDownTick<0){fixtureDownTick=game.ticks;game.damagePlayer(game.health);}
                                else if(fixtureRecovered&&fixtureGuestDownTick<0&&game.hurtTicks==0&&game.actor(1).hurtTicks==0){
                                    fixtureGuestDownTick=game.ticks;lp::Campaign::ActorScope guest(game,1);game.damagePlayer(game.health);
                                }else if(fixtureGuestDownTick>=0&&game.ticks>=fixtureGuestDownTick+30&&game.actor(1).health==0)game.damagePlayer(game.health);
                            }
                            const int guestHeat=game.actor(1).heat,guestRevive=game.actor(1).reviveTicks;
                            scene.tick(command,remote.input);
                            if(coopFailureCheck&&!guestRevive&&game.actor(1).reviveTicks>0){
                                if(!(remote.input.pressed&lp::Pickup)||game.actor(1).heat<guestHeat-450)
                                    throw std::runtime_error("Guest revival did not use a single Pickup or charged the reviver");
                            }
                            online.publish(game,std::span<const lp::SoundCue>(game.cues).subspan(beforeCues));
                        }
                        else {auto sequence=online.submitInput(command,typeB);prediction.advance(scene.game,scene.collision,sequence,command,typeB);}
                    }
                }else if(online.offline())scene.tick(command,guestCommand);
                if(trainingCheck){for(const auto& enemy:scene.game.enemies)if(enemy.definition.type==23)trainingActions.insert(enemy.action);
                    if(trainingFinalState.is_null()&&scene.game.phase==lp::CampaignPhase::Success)trainingFinalState=lp::comparableReplayState(lp::campaignState(scene.game));}
                if(consumeReplay&&++replayIndex==replayTape.size()){
                    auto actual=lp::comparableReplayState(lp::campaignState(scene.game));auto expected=lp::comparableReplayState(replayResult.at("world"));
                    auto difference=lp::Json::diff(expected,actual);
                    if(!difference.empty()){lp::writeJson(replayReport,{{"passed",false},{"stateDifference",difference},{"inputsConsumed",replayIndex}});throw std::runtime_error("Rendered input replay differs from headless simulation; see replay report");}
                    if(scene.game.phase!=lp::CampaignPhase::Success)throw std::runtime_error("Input replay did not reach normal mission results");
                    replayCompared=true;log<<"Recorded input state matches: "<<replayIndex<<" rows; ordinary result confirmation pending\n";log.flush();
                }
                if(anchorCheck&&anchorFixturePressed){auto phase=scene.game.anchorPhase;
                    anchorStages[0]|=phase==lp::AnchorPhase::Extending;anchorStages[1]|=phase==lp::AnchorPhase::Retracting||phase==lp::AnchorPhase::Pulling;
                    anchorStages[2]|=phase==lp::AnchorPhase::Recovering||phase==lp::AnchorPhase::Jumping;anchorStages[3]|=scene.game.anchorTicks==0;}
                int actual=std::max(0,scene.game.ticks-beforeTick);activeTicks+=actual;totalActiveTicks+=actual;
                if(effectsCheck&&actual>0&&scene.game.ticks==82)scene.game.damagePlayer(100);
                if(effectsCheck&&scene.game.ticks%30==0){
                    auto point=scene.player.position;double yaw=scene.player.yaw;
                    for(int type=0;type<lp::effectKindCount;type++){
                        double side=(type%7-3)*220,depth=1800+(type/7)*400;
                        lp::Vec3 at{point.x+std::sin(yaw)*depth+std::cos(yaw)*side,point.y+180+(type/7)*250,point.z-std::cos(yaw)*depth+std::sin(yaw)*side};
                        scene.game.effects.spawn(static_cast<lp::EffectKind>(type),at,yaw);
                    }
                }
                if(reloadCheck&&scene.game.reloadTicks>0){auto pose=scene.game.playerAnimation(.5);
                    if(pose.upper.action!=21||pose.lower.action!=(scene.game.walking?12:2))throw std::runtime_error("Incorrect split reload pose");
                    if(scene.game.walking)++movingReloadTicks;else ++idleReloadTicks;
                }}
            const bool vibrationEnabled=config.input.value("vibration",true);
            const int vibrationStrength=config.input.value("vibrationStrength",100);
            const bool vibrateGameplay=config.input.value("device",std::string("keyboard"))=="controller"&&
                scene.active&&!scene.paused&&scene.game.phase!=lp::CampaignPhase::Menu&&
                !showPanel&&!showHelp&&!showHistory&&!showDebugMenu&&(SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS);
            haptics.refresh(gamepad,vibrationEnabled,vibrationStrength,vibrateGameplay,SDL_GetTicks());
            if(scene.active){
                if(localVersusLaunchCheck&&online.phase()==lp::SessionPhase::Playing&&scene.game.duel.enabled&&scene.game.ticks>=30&&!showPanel)
                    localVersusPlayed=true;
                if(versusRematchCheck&&scene.game.phase==lp::CampaignPhase::Success&&versusResults.size()<versusStarts.size()){
                    const auto& game=scene.game;
                    versusResults.push_back({{"serial",versusStarts.back()},{"ticks",game.ticks},{"points",game.duel.points},{"winner",game.duel.winner},
                        {"hostShots",game.shots},{"guestShots",game.actor(1).shots},{"partnerDraws",scene.partnerDraws},{"historyEvent",recordSession}});
                    log<<"Versus result serial="<<versusStarts.back()<<" tick="<<game.ticks<<" winner="<<game.duel.winner<<'\n';log.flush();
                }
                if(!smoke&&online.active()&&online.host()&&!scene.game.duel.enabled&&scene.game.phase!=lp::CampaignPhase::Menu){
                    int down=(scene.game.health<=0?1:0)|(scene.game.actor(1).health<=0?2:0);
                    if(scene.game.ticks!=lastCheckpointTick&&(scene.game.ticks%30==0||down!=lastCheckpointDown||scene.game.phase!=lastCheckpointPhase)){
                        try{lp::saveNativeCheckpoint(lp::nativeCheckpointPath(data),scene.game,scene.missionNumber,engineDigest,gameplayDigest);
                            lastCheckpointTick=scene.game.ticks;lastCheckpointDown=down;lastCheckpointPhase=scene.game.phase;
                        }catch(const std::exception& failure){error=failure.what();log<<"Checkpoint error: "<<error<<'\n';lastCheckpointTick=scene.game.ticks;}
                    }
                }
                if((!smoke||persistenceCheck)&&scene.game.coop&&!historySaved&&(scene.game.missionCompleted||scene.game.pendingFailure||scene.game.phase==lp::CampaignPhase::Failed||(scene.game.duel.enabled&&scene.game.duel.winner>=-1))){
                    try{
                        if(local.engaged()){
                            if(engineDigest.empty())engineDigest=lp::sha256(lp::readBinary(lp::applicationExecutable()));
                            if(gameplayDigest.empty())gameplayDigest=lp::gameplayFingerprint(assets,manifest);
                            for(int seat=0;seat<2;seat++)lp::recordMatch(localProfile(seat)/"match-history-v1.json",scene.game,seat,recordSession,engineDigest,gameplayDigest,-1,true);
                        }else lp::recordMatch(data/"match-history-v1.json",scene.game,scene.localActor,recordSession,engineDigest,gameplayDigest,online.pingMilliseconds());
                        historySaved=true;}
                    catch(const std::exception& failure){error=failure.what();log<<"History error: "<<error<<'\n';}
                }
                if(scene.game.missionCompleted&&!scene.resultSaved){
                    log<<"MISSION "<<scene.missionNumber<<" COMPLETE kills="<<scene.game.kills<<" posts="<<scene.game.activePosts()<<" shots="<<scene.game.shots<<" seconds="<<scene.game.seconds<<'\n';log.flush();
                    try{if(!smoke||persistenceCheck){
                        if(local.engaged()){
                            for(int seat=0;seat<2;seat++)lp::persistCampaignResult(localProfile(seat),scene.game);
                            campaignProgress=lp::loadCampaignProgress(localProfile(0));
                        }else{lp::persistCampaignResult(data,scene.game);campaignProgress=lp::loadCampaignProgress(data);}
                    }}catch(const std::exception& failure){error=failure.what();log<<"Save error: "<<error<<'\n';}
                    scene.resultSaved=true;
                }
                try{
                    int desired=scene.game.duel.enabled?
                        (scene.game.phase==lp::CampaignPhase::Success?lp::pointsDuelResultsMusic:scene.game.mission.music):
                        scene.game.phase==lp::CampaignPhase::Success?7:scene.game.phase==lp::CampaignPhase::Failed?-2:
                        lp::campaignMusic(scene.game.mission.music,lp::missionId(scene.missionNumber).chapter);
                    if(desired!=musicState){musicState=desired;
                        if(desired>=0)gameAudio.music(lp::musicName(desired));else gameAudio.stopMusic();}
                    if(localVersusLaunchCheck&&scene.game.duel.enabled){
                        localDuelBattleMusic|=scene.game.phase==lp::CampaignPhase::Playing&&std::string_view(lp::musicName(musicState))=="bgm5";
                        localDuelResultsMusic|=scene.game.phase==lp::CampaignPhase::Success&&std::string_view(lp::musicName(musicState))=="bgm1";
                    }
                    std::optional<HapticPulse> pulse;
                    auto offer=[&](HapticPulse next){if(!pulse||next.priority>pulse->priority||
                        (next.priority==pulse->priority&&next.milliseconds>pulse->milliseconds))pulse=next;};
                    for(auto cue:scene.game.cues){
                        if(local.engaged()&&cue.actor>=0&&cue.actor<2&&!scene.paused&&gamePage==GamePage::None&&
                           (SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS)){
                            auto& seat=local.seats[cue.actor];
                            std::optional<HapticPulse> localPulse;
                            if(cue.kind==lp::Cue::Shot)localPulse=HapticPulse::shot();
                            if(cue.kind==lp::Cue::Damage)localPulse=HapticPulse::hit(scene.game.actor(cue.actor).hitReactionAction);
                            if(cue.kind==lp::Cue::Grenade)localPulse=HapticPulse::blast();
                            if(localPulse&&seat.pad)seat.haptics.play(seat.pad,*localPulse,seat.settings.input.value("vibration",true),seat.settings.input.value("vibrationStrength",100),SDL_GetTicks());
                        }else if(!local.engaged()&&vibrateGameplay&&cue.actor==scene.localActor){
                            if(cue.kind==lp::Cue::Shot)offer(HapticPulse::shot());
                            if(cue.kind==lp::Cue::Damage)offer(HapticPulse::hit(scene.game.actor(scene.localActor).hitReactionAction));
                            if(cue.kind==lp::Cue::Grenade)offer(HapticPulse::blast());}
                        switch(cue){
                    case lp::Cue::Shot:gameAudio.effect(lp::weaponDefinition(cue.weapon).sound);break;
                    case lp::Cue::Reload:gameAudio.effect("lp_se010");break;
                    case lp::Cue::Damage:gameAudio.effect("lp_se009");break;
                    case lp::Cue::SpiderDeath:gameAudio.effect(lp::sourceEffects[15].name);break;
                    case lp::Cue::Heat:case lp::Cue::Pickup:gameAudio.effect("lp_se003_2");break;
                    case lp::Cue::DataPost:gameAudio.effect("lp_se006");break;
                    case lp::Cue::SourceEffect:gameAudio.effect(lp::sourceEffects.at(cue.weapon).name);break;
                    case lp::Cue::Grenade:gameAudio.effect("lp_se013_1");break;default:break;}}
                    if(pulse&&haptics.play(gamepad,*pulse,vibrationEnabled,vibrationStrength,SDL_GetTicks())==GamepadHaptics::Result::Failed)
                        log<<"Vibration unavailable: "<<SDL_GetError()<<'\n';
                }catch(const std::exception& failure){log<<"Audio error: "<<failure.what()<<'\n';}
                scene.game.cues.clear();
            }else{
                int desired=campaignMenu.navigation.musicIndex(showHelp||showHistory||showPanel);
                gameAudio.pause(false);
                if(musicState!=desired){try{gameAudio.stopMusic();gameAudio.music(lp::musicName(desired));musicState=desired;menuMusicRoutes.insert(desired);}
                    catch(const std::exception& failure){log<<"Menu audio error: "<<failure.what()<<'\n';musicState=desired;}}
            }
            if(pendingDisplay&&now>=displayDeadline){config.restoreDisplayMode(previousConfig);applyDisplay();pendingDisplay=false;proposedW=config.width;proposedH=config.height;proposedRefresh=config.refreshRate;proposedFullscreen=config.fullscreen;proposedMonitor=config.monitor;}
            if(displayCheck){
                if(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN)throw std::runtime_error("Windowed display fixture entered fullscreen");
                if(displayStage==0&&totalFrames>=30){previewDisplay(1280,720,0,false,0);displayTrialStart=Time::now();config.effectsVolume=31;saveSettings();checkSavedDisplay();displayStage=1;}
                else if(displayStage==1){
                    auto flags=SDL_GetWindowFlags(window);if(flags&SDL_WINDOW_MINIMIZED)displayMinimizeObserved=true;
                    if(pendingDisplay&&!displayMinimizeRequested&&std::chrono::duration<double>(now-displayTrialStart).count()>2){
                        if(!SDL_MinimizeWindow(window)||!SDL_SyncWindow(window))throw std::runtime_error("Cannot minimize the display regression window");displayMinimizeRequested=true;}
                    if(!pendingDisplay){if(std::chrono::duration<double>(now-displayTrialStart).count()<14.9)throw std::runtime_error("Display trial rolled back before its 15-second deadline");
                        secondDisplayStart=now;displayStage=2;}}
                else if(displayStage==2&&std::chrono::duration<double>(now-secondDisplayStart).count()>.25){
                    if(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN)throw std::runtime_error("Display timeout did not leave fullscreen");
                    int w,h;SDL_GetWindowSize(window,&w,&h);if(w!=initialDisplay.width||h!=initialDisplay.height)throw std::runtime_error("Display rollback failed to restore windowed size: "+std::to_string(w)+"x"+std::to_string(h));
                    previewDisplay(1000,700,0,false,0);secondDisplayStart=now;displayStage=3;}
                else if(displayStage==3&&std::chrono::duration<double>(now-secondDisplayStart).count()>.25){
                    // Reapply before confirming: the rollback target must remain
                    // the last confirmed mode, not this intermediate preview.
                    previewDisplay(720,1280,0,false,0);secondDisplayStart=Time::now();saveSettings();checkSavedDisplay();displayStage=4;}
                else if(displayStage==4&&!pendingDisplay){secondDisplayStart=now;displayStage=5;}
                else if(displayStage==5&&std::chrono::duration<double>(now-secondDisplayStart).count()>.25){
                    int w,h;SDL_GetWindowSize(window,&w,&h);checkSavedDisplay();
                    if(w!=initialDisplay.width||h!=initialDisplay.height||config.width!=initialDisplay.width||config.height!=initialDisplay.height||(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN))throw std::runtime_error("Repeated display previews lost their confirmed rollback target");
                    if(!displayMinimizeObserved)throw std::runtime_error("Display fixture did not observe minimized window state");
                    displayVerified=true;displayStage=6;log<<"Display trial: windowed-only, 15-second timeout, custom size, repeated preview and safe unrelated save passed\nDisplay trial: minimized windowed rollback passed\n";
                }
            }
            auto pose=lp::interpolate(previous,current,clock.alpha());
            if(resizeCheck){
                if(totalFrames==30){if(!SDL_SetWindowSize(window,1280,720))throw std::runtime_error(SDL_GetError());config.renderScale=1;config.msaa=0;}
                if(totalFrames==90){config.renderScale=3;config.msaa=8;config.sharpenStrength=100;config.textureFilter="bilinear";config.hudFilter="linear";scene.filter(true);}
                if(totalFrames==150){if(!SDL_SetWindowSize(window,480,854))throw std::runtime_error(SDL_GetError());config.orientation="portrait";config.renderScale=2;config.msaa=4;config.fieldOfView=120;}
                if(totalFrames==210){if(!SDL_SetWindowSize(window,854,480))throw std::runtime_error(SDL_GetError());config.orientation="landscape-right";config.renderScale=4;config.msaa=2;config.sharpenStrength=0;config.textureFilter=config.hudFilter="nearest";scene.filter(false);}
            }
            int width,height;SDL_GetWindowSizeInPixels(window,&width,&height);
            // Keep input, simulation, networking and trial deadlines alive while
            // minimized, but do not allocate zero-sized targets or count hidden
            // swap calls as presented frames.
            if(width<1||height<1||(SDL_GetWindowFlags(window)&SDL_WINDOW_MINIMIZED)){SDL_Delay(10);continue;}
            glViewport(0,0,width,height);
            if(scene.active&&local.engaged())glClearColor(0,0,0,1);
            else if(scene.active){auto c=scene.mission.clearColor;glClearColor(((c>>16)&255)/255.f,((c>>8)&255)/255.f,(c&255)/255.f,1);}
            else glClearColor(0.025f,0.035f,0.05f,1);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            auto viewport=lp::letterbox(width,height,config.orientation=="portrait");glViewport(viewport.x,viewport.y,viewport.width,viewport.height);
            float aspect=static_cast<float>(std::max(1,viewport.width))/std::max(1,viewport.height),f=1/std::tan(56.0f*3.14159265f/360);
            std::array<float,16> projection{f/aspect,0,0,0,0,f,0,0,0,0,-1.002f,-1,0,0,-0.2002f,0};
            float co=std::cos(static_cast<float>(pose.y)),si=std::sin(static_cast<float>(pose.y));
            std::array<float,16> transform{co,0,-si,0,0,1,0,0,si,0,co,0,0,0,-zoom,1};
            auto mvp=multiply(projection,transform);
            diagnostics.beat("render");
            if(scene.active&&!scene.paused)scene.advanceSnow(dt);
            if(scene.active&&!local.engaged()){renderTarget.begin(std::max(1,viewport.width),std::max(1,viewport.height),config.renderScale,config.msaa,log);
                if(resizeCheck&&totalFrames>=30){int stage=totalFrames<90?0:totalFrames<150?1:totalFrames<210?2:3;
                    int expectedW=stage<2?1280:stage==2?480:854,expectedH=stage<2?720:stage==2?854:480;
                    const auto& allocation=renderTarget.plan();if(width==expectedW&&height==expectedH&&allocation.width==viewport.width*allocation.scale&&allocation.height==viewport.height*allocation.scale)resizedStages[stage]=true;}
                double alpha=online.active()&&!online.host()?std::clamp((peerNow-snapshotTime)/lp::tickSeconds,0.,1.):clock.alpha();
                scene.draw(p,aspect,alpha,wireframe,config.fieldOfView,config.npcTorsoAiming);renderTarget.finish(viewport,config.sharpenStrength);}
            else if(showPanel&&assetPreview){glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            useProgram(p);uniformMatrix4fv(getUniformLocation(p,"mvp"),1,GL_FALSE,mvp.data());
            uniform1i(getUniformLocation(p,"fogEnabled"),0);
            uniform1i(getUniformLocation(p,"textured"),textured?1:0);uniform1i(getUniformLocation(p,"image"),0);
            glBindTexture(GL_TEXTURE_2D,texture);bindVertexArray(model.vao);glPolygonMode(GL_FRONT_AND_BACK,wireframe?GL_LINE:GL_FILL);
            glDrawArrays(GL_TRIANGLES,0,model.count);glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);glDisable(GL_DEPTH_TEST);}
            ImGui_ImplOpenGL3_NewFrame();ImGui_ImplSDL3_NewFrame();
            // SDL's focused-window fallback reads the real desktop cursor.
            // Keep this isolated fixture's context position at its queued click
            // without moving/capturing the user's OS pointer.
            if(!localPairCheck.empty()&&localPairInputStage>0&&!localPairClicked)io.AddMousePosEvent(localPairMouse.x,localPairMouse.y);
            if(serverPanelCheck&&!serverPanelStopped)serverStopClick.feed();
            if(profileTabsCheck){if(profileTabStep==1||profileTabStep==3)profileSaveClick.feed();else profileTabClick.feed();}
            ImGui::NewFrame();
            campaignMenu.filter(config.hudFilter=="linear");
            const bool classicResults=scene.active&&!scene.game.duel.enabled;
            const bool drawsHud=!hideGameplayHud&&scene.game.phase!=lp::CampaignPhase::Dialogue&&!lp::ResultNavigation::active(scene.game.phase);
            if(scene.active&&local.engaged()&&width>=4&&height>=4){
                const auto views=lp::splitViews(width,height,config.orientation=="portrait",config.splitLayout,config.splitFill);
                // Odd output dimensions give one pane an extra pixel. Reuse
                // the larger target rather than reallocating it twice a frame.
                const int targetWidth=std::max(views[0].width,views[1].width);
                const int targetHeight=std::max(views[0].height,views[1].height);
                std::array<lp::Vec3,2> cameras{};
                const auto color=scene.mission.clearColor;
                glClearColor(((color>>16)&255)/255.f,((color>>8)&255)/255.f,(color&255)/255.f,1);
                for(int id=0;id<2;id++){
                    auto rect=views[id];
                    if(rect.width<1||rect.height<1)continue;
                    scene.localActor=id;
                    renderTarget.begin(targetWidth,targetHeight,config.renderScale,config.msaa,log);
                    scene.draw(p,float(rect.width)/rect.height,clock.alpha(),false,config.fieldOfView,config.npcTorsoAiming);
                    cameras[id]=scene.cameraEye;
                    renderTarget.finish(rect,config.sharpenStrength);
                    if(drawsHud){
                        rect.y=height-rect.y-rect.height;
                        auto hudConfig=config;hudConfig.input=local.seats[id].settings.input;
                        hudConfig.input["device"]=local.seats[id].keyboard?"keyboard":"controller";
                        hudConfig.testing.debugMenu=false;
                        scene.hud(rect,clock.alpha(),hudConfig,local.seats[id].guid,false,config.splitFill);
                    }
                }
                scene.localActor=0;
                if(!splitCheck.empty()&&drawsHud){
                    ++splitViewFrames;splitDistinctViews|=std::hypot(cameras[0].x-cameras[1].x,cameras[0].z-cameras[1].z)>1.;
                    splitFilledViews|=config.splitFill&&views[0].width*views[0].height+views[1].width*views[1].height==width*height;
                }
                if(drawsHud)++gameplayHudFrames;
            }else if(scene.active&&drawsHud){++gameplayHudFrames;scene.hud(viewport,clock.alpha(),config,controllerGuid(gamepad));}
            if(scene.active&&missionPause.opened&&gamePage==GamePage::None&&!showPanel&&!showHelp&&!showHistory&&!showDebugMenu){
                if(returnFromPauseOptions){
                    auto action=campaignMenu.draw(texts,campaignProgress,config,profile,selectedChapter,selectedMission,width,height);
                    if(action==CampaignMenu::Action::SaveOptions){saveSettings();SDL_GL_SetSwapInterval(config.vsync?1:0);scene.filter(config.textureFilter=="bilinear");inputs.clear();}
                    if(campaignMenu.navigation.page==CampaignMenu::Page::Advanced&&!menuCheck)pageTo(GamePage::Advanced);
                    if(campaignMenu.navigation.page==CampaignMenu::Page::Title){campaignMenu.navigation=*returnFromPauseOptions;returnFromPauseOptions.reset();inputs.clear();}
                }else{
                    auto action=campaignMenu.pauseOverlay(missionPause,scene.game,texts,config,scene.missionNumber,width,height,!online.offline());
                    switch(action){
                    case lp::PauseAction::Resume:if(!local.engaged()||local.ready()){missionPause={};inputs.clear();local.clear();}
                        else{seatsBack=GamePage::None;pageTo(GamePage::Seats);}break;
                    case lp::PauseAction::Retry:if(!local.engaged()||local.ready())loadScene();inputs.clear();break;
                    case lp::PauseAction::Options:returnFromPauseOptions=campaignMenu.navigation;campaignMenu.navigation.page=CampaignMenu::Page::Options;campaignMenu.navigation.row=0;campaignMenu.pending=0;inputs.clear();break;
                    case lp::PauseAction::Help:showHelp=true;helpPanel.returnToSettings=false;helpPanel.navigation.reset();inputs.clear();break;
                    case lp::PauseAction::Exit:if(local.engaged()){leaveLocal();pageTo(GamePage::None);}else{disconnectOnline();scene.release();missionPause={};returnFromPauseOptions.reset();campaignMenu.pending=0;gameAudio.stop();musicState=-1;inputs.clear();}
                        campaignMenu.navigation={};campaignMenu.navigation.legacyMultiplayer=legacyMultiplayer;break;
                    default:break;
                    }
                }
            }
            if(scene.active&&!missionPause.opened&&gamePage==GamePage::None&&!showPanel&&scene.game.phase!=lp::CampaignPhase::Playing&&scene.game.phase!=lp::CampaignPhase::Menu){
                if(scene.game.phase==lp::CampaignPhase::Dialogue){
                    ++dialogueFrames;
                    campaignMenu.syncMessage(scene.game);
                    if((!automated||menuCheck)&&!showHelp&&!showHistory&&!showDebugMenu&&campaignMenu.message.takeAlert(ImGui::GetTime())){
                        try{gameAudio.effect(lp::sourceEffects[23].name);menuSoundRoutes.insert(23);}
                        catch(const std::exception& failure){log<<"Radio alert error: "<<failure.what()<<'\n';}
                    }
                }
                auto action=campaignMenu.overlay(scene.game,texts,config,scene.missionNumber,scene.localActor,!detachedDuelResult&&online.canStartMission(),width,height,!showHelp&&!showHistory&&!showDebugMenu&&online.canControlResults(),classicResults,local.engaged());
                if(versusRematchCheck&&action==CampaignMenu::OverlayAction::Retry&&online.host()&&versusStarts.size()==1){
                    rematchSelected=rematchInputStage==2;log<<"Versus Rematch selected on host result menu\n";log.flush();
                }
                if(versusRematchCheck&&action==CampaignMenu::OverlayAction::Confirm&&!online.host()&&versusStarts.size()==2)
                    rematchConfirmed=rematchInputStage==1;
                if(action==CampaignMenu::OverlayAction::Confirm||action==CampaignMenu::OverlayAction::Debrief){
                    if(scene.game.duel.enabled&&local.engaged())leaveLocal();
                    else if(scene.game.duel.enabled&&(inlineLocalSession()||detachedDuelResult))returnFromLocalMatch();
                    else if(online.offline()){if(scene.game.coop)scene.game.tick(scene.collision,{0,0,0,0,lp::Confirm});else scene.game.acknowledge();}
                    else if(online.canControlResults())onlinePress|=lp::Confirm;}
                if(action==CampaignMenu::OverlayAction::End){
                    if(online.offline())scene.game.tick(scene.collision,{0,0,0,0,lp::Back});
                    else if(online.host())onlinePress|=lp::Back;
                }
                if(action==CampaignMenu::OverlayAction::Retry){if(replayCompared)replayCompletedHudDraws=scene.hudAtlasDraws;selectedMission=scene.missionNumber;
                    if(local.engaged()&&!local.ready()){missionPause.opened=true;seatsBack=GamePage::None;pageTo(GamePage::Seats);}
                    else if(classicResults&&online.offline()){auto id=lp::missionId(selectedMission);selectedChapter=id.chapter;campaignMenu.stage=id.stage;campaignMenu.navigation.page=CampaignMenu::Page::Briefing;scene.release();gameAudio.stop();musicState=-1;}
                    else playMission();inputs.clear();}
                if(action==CampaignMenu::OverlayAction::Next){if(replayCompared)replayCompletedHudDraws=scene.hudAtlasDraws;selectedMission=scene.missionNumber+1;playMission();inputs.clear();
                    if(replayKeyboard&&replayCompared&&replayResultAction=="next"&&scene.active&&!scene.game.missionCompleted){replayLaunchedMission=scene.missionNumber;replayTransitionFrame=totalFrames;replayContinued=true;}}
            }
            if(scene.active&&scene.game.phase==lp::CampaignPhase::Menu&&online.canControlResults()){
                if(scene.game.returnToArea){
                    selectedChapter=lp::missionId(scene.missionNumber).chapter;campaignMenu.stage=1;
                    campaignMenu.navigation.page=CampaignMenu::Page::Areas;campaignMenu.navigation.row=0;
                }else if(scene.missionNumber!=37)campaignMenu.navigation.finishMission(lp::missionId(scene.missionNumber),scene.game.missionCompleted,selectedChapter,campaignMenu.stage);
                else if(nativeOnline)pageTo(GamePage::Online);else campaignMenu.navigation.page=CampaignMenu::Page::Online;
                if(replayCompared){replayCompletedHudDraws=scene.hudAtlasDraws;if(replayResultAction=="confirm")replayContinued=true;}
                scene.release();showPanel=false;inputs.clear();gameAudio.stop();musicState=-1;
            }
            if(!scene.active&&!showPanel&&gamePage==GamePage::None){
                campaignMenu.navigation.legacyMultiplayer=legacyMultiplayer;
                campaignMenu.navigation.separateBriefing=online.offline()||onlineGameMode=="coop";
                const auto* hostRanks=mirrorLocalSelector()&&online.selector()?&online.selector()->ranks:nullptr;
                if(networkSmoke&&hostRanks)campaignMenu.pending|=lp::Confirm|lp::Back|2;
                auto selectorConfig=config;
                if(local.engaged())selectorConfig.testing=local.seats[0].settings.testing;
                auto action=campaignMenu.draw(texts,campaignProgress,local.engaged()?selectorConfig:config,profile,selectedChapter,selectedMission,width,height,!inlineGuestWaiting&&!mirrorLocalSelector()&&!showHelp&&!showHistory&&!showDebugMenu,localStatus,hostRanks,onlineGameMode=="versus");
                if(!menuCheck&&campaignMenu.navigation.page==CampaignMenu::Page::Advanced)pageTo(GamePage::Advanced);
                if(local.engaged()&&campaignMenu.navigation.page==CampaignMenu::Page::Title){local.leave();campaignProgress=lp::loadCampaignProgress(data);pageTo(GamePage::Local);}
                if(action==CampaignMenu::Action::Multiplayer)pageTo(GamePage::Multiplayer);
                if(networkSmoke&&hostRanks){
                    const auto& selector=*online.selector();
                    auto page=selectorPage(selector.page);
                    if(action!=CampaignMenu::Action::None||selectedChapter!=selector.chapter||campaignMenu.stage!=selector.stage||campaignMenu.navigation.page!=page)
                        throw std::runtime_error("Guest input changed the mirrored campaign selector");
                    mirroredArea|=page==CampaignMenu::Page::Areas&&selector.chapter==2;
                    mirroredMission|=page==CampaignMenu::Page::Missions&&selector.chapter==1;
                    mirroredBriefing|=page==CampaignMenu::Page::Briefing&&selector.chapter==1&&selector.stage==1;
                }
                if(inlineLocalPending&&campaignMenu.navigation.page!=CampaignMenu::Page::LocalCoop){inlineLocalPending=false;localStartup.cancel();disconnectOnline();}
                if(privateLocalPort&&online.host()&&onlineGameMode=="coop"&&
                    (online.phase()==lp::SessionPhase::Lobby||online.phase()==lp::SessionPhase::Playing)){
                    auto page=campaignMenu.navigation.page;
                    if(page==CampaignMenu::Page::Areas||page==CampaignMenu::Page::Missions||page==CampaignMenu::Page::Briefing){
                        auto remotePage=page==CampaignMenu::Page::Areas?lp::SelectorPage::Areas:
                            page==CampaignMenu::Page::Missions?lp::SelectorPage::Missions:lp::SelectorPage::Briefing;
                        lp::SessionSelector selector{selectedChapter,campaignMenu.stage,remotePage};
                        for(int i=1;i<=lp::chapterMissionCounts[selectedChapter-1];++i){
                            lp::MissionId id{selectedChapter,i};
                            selector.ranks[i-1]=lp::missionAvailable(campaignProgress,config.testing,id)?lp::displayedRank(campaignProgress,config.testing,id):-1;
                        }
                        if(publishedSelector!=selector){online.publishSelector(selector);publishedSelector=selector;}
                    }
                }
                if(action==CampaignMenu::Action::LocalCoop||action==CampaignMenu::Action::LocalVersus){
                    if(!online.offline()||localStartup.active())localStatus=lp::tr("Leave the current match before starting a new local session.");
                    else try{onlineGameMode=action==CampaignMenu::Action::LocalVersus?"versus":"coop";
                        privateLocalPort=lp::findLoopbackPortPair();localStartup.begin(onlineGameMode,*privateLocalPort,peerNow);inlineLocalPending=true;localDeadline=peerNow+25;
                        localStatus=lp::tr("Starting a private loopback server...");
                        log<<"Local multiplayer menu picked private loopback port "<<*privateLocalPort<<'\n';log.flush();
                    }catch(const std::exception& failure){localFailure(failure.what());}
                    campaignMenu.navigation.page=CampaignMenu::Page::LocalCoop;inputs.clear();
                }
                if(int sound=campaignMenu.navigation.takeSound();sound>=0){try{gameAudio.effect(lp::sourceEffects.at(sound).name);menuSoundRoutes.insert(sound);}
                    catch(const std::exception& failure){log<<"Menu effect error: "<<failure.what()<<'\n';}}
                if(menuCheck){checkedMenuPages.insert(static_cast<int>(campaignMenu.navigation.page));if(campaignMenu.imageDraws<(campaignMenu.navigation.page==CampaignMenu::Page::Briefing?1:2))throw std::runtime_error("Original menu artwork was not submitted");}
                if(action==CampaignMenu::Action::Play){trainingMode=false;
                    if(local.engaged()&&!local.ready()){seatsBack=GamePage::Local;pageTo(GamePage::Seats);}
                    else playMission();sceneStart=scene.player.position;inputs.clear();
                    if(replayKeyboard&&replayCompared&&replayResultAction!="confirm"&&scene.active){replayLaunchedMission=scene.missionNumber;replayTransitionFrame=totalFrames;replayContinued=true;}}
                if(action==CampaignMenu::Action::Training&&!online.active()){trainingMode=true;selectedMission=37;loadScene();inputs.clear();}
                if(action==CampaignMenu::Action::History){try{history=lp::loadMatchHistory(data/"match-history-v1.json");showHistory=true;historyPanel.navigation.reset();inputs.clear();
                    if(historyCheck)historyReadDigest=lp::sha256(lp::readBinary(data/"match-history-v1.json"));}catch(const std::exception& failure){error=failure.what();showPanel=true;}}
                if(action==CampaignMenu::Action::Help){showHelp=true;helpPanel.returnToSettings=false;helpPanel.navigation.reset();inputs.clear();}
                if(action==CampaignMenu::Action::Settings)showPanel=true;
                if(action==CampaignMenu::Action::ResetMissions){
                    try{
                        if(!online.offline())throw std::runtime_error("Leave the current match before resetting mission progress");
                        campaignProgress=lp::resetCampaignProgress(data);
                        selectedChapter=selectedMission=campaignMenu.stage=1;
                        campaignMenu.navigation.page=CampaignMenu::Page::MissionResetDone;
                        inputs.clear();
                    }catch(const std::exception& failure){error=failure.what();showPanel=true;}
                }
                if(action==CampaignMenu::Action::SaveOptions){saveSettings();SDL_GL_SetSwapInterval(config.vsync?1:0);inputs.clear();}
                if(action==CampaignMenu::Action::Versus||action==CampaignMenu::Action::Coop){
                    auto mode=action==CampaignMenu::Action::Versus?"versus":"coop";
                    if(!online.active()){onlineGameMode=mode;showPanel=true;}
                    else if(onlineGameMode!=mode){error="Disconnect the current match before changing game mode";showPanel=true;}
                    else if(online.host()){if(onlineGameMode=="versus")playMission();else campaignMenu.navigation.page=CampaignMenu::Page::Areas;}
                    else{error="The host selects the mission or starts Points Duel";showPanel=true;}
                }
                if(action==CampaignMenu::Action::Quit)running=false;
                std::string selected=action==CampaignMenu::Action::Player1?"Player1":action==CampaignMenu::Action::Player2?"Player2":profile;
                if(selected!=profile&&!online.active()&&!localStartup.active()){
                    if(pendingDisplay)config.restoreDisplayMode(previousConfig);if(!smoke&&!safeMode)saveSettings();
                    inputs.clear();haptics.stop(gamepad);hapticStatus.clear();profile=selected;data=dataOverride.empty()?profileRoot(profile):dataOverride/profile;
                    if(!smoke)importProfile(profile,data);config=safeMode?lp::Config{}:loadSettings(data/"config.json");lp::ensureProfileIdentity(config,data);restoreOnlinePreferences();
                    campaignProgress=lp::loadCampaignProgress(data);inputPanel.capture=-1;discoverPacks();campaignMenu.release();campaignMenu.load(assets,manifest);selectTexture();
                    proposedW=config.width;proposedH=config.height;proposedRefresh=config.refreshRate;proposedFullscreen=config.fullscreen;proposedMonitor=config.monitor;applyDisplay();SDL_GL_SetSwapInterval(config.vsync?1:0);pendingDisplay=false;
                }
            }
            if(packReloadPending&&!scene.active){
                discoverPacks();campaignMenu.release();campaignMenu.load(assets,manifest);selectTexture();packReloadPending=false;
            }
            if(gamePage!=GamePage::None&&!showPanel&&!showHistory&&!showHelp){
                using GP=GamePage;
                auto menuInput=0u;
                if(gamePage==GP::Seats&&!seatMenuKeys.empty()){menuInput=seatMenuKeys.front();seatMenuKeys.pop_front();}
                else menuInput=std::exchange(campaignMenu.pending,0u);
                auto screen=[&](const char* heading,std::vector<std::string> rows,std::string hint={}){
                    return campaignMenu.desktopPage(config,width,height,heading,rows,pageRow,pageStatus.empty()?hint:pageStatus,menuInput);
                };
                auto onOff=[](bool value){return value?lp::tr("On"):lp::tr("Off");};
                auto option=[](const char* label,const auto& value){return std::string(label)+": "+value;};
                auto number=[&](const char* label,int value){return option(label,std::to_string(value));};
                auto update=[&](){if(!safeMode)saveSettings();};
                auto profileSettings=[&]() -> lp::Config& {return local.engaged()?local.seats[settingsSeat].settings:config;};
                auto updateInput=[&](){if(local.engaged())saveSeat(settingsSeat);else update();};
                auto layoutLabel=[&](){return config.splitLayout=="side-by-side"?lp::tr("Side by Side"):config.splitLayout=="top-and-bottom"?lp::tr("Top and Bottom"):lp::tr("Auto");};
                auto fitLabel=[&](){return config.splitFill?lp::tr("Fill window"):lp::tr("Original aspect ratio");};
                if(gamePage==GP::Multiplayer){
                    auto c=screen(lp::tr("Multiplayer"),{lp::tr("Local Play"),lp::tr("Online Play"),lp::tr("Training"),lp::tr("Records")},lp::tr("Local Play is split-screen. Online Play connects separate PCs."));
                    if(c.back)pageTo(GP::None);
                    else if(c.row==0&&online.offline())pageTo(GP::Local);
                    else if(c.row==1){nativeOnline=true;pageTo(GP::Online);}
                    else if(c.row==2&&online.offline()){trainingMode=true;selectedMission=37;loadScene();inputs.clear();}
                    else if(c.row==3){history=lp::loadMatchHistory(data/"match-history-v1.json");showHistory=true;historyPanel.navigation.reset();}
                }else if(gamePage==GP::Local){
                    auto c=screen(lp::tr("Local Play"),{lp::tr("Campaign Co-op"),lp::tr("Points Duel"),option(lp::tr("Split layout"),layoutLabel()),
                        option(lp::tr("Split view"),fitLabel())},lp::tr("Play on this PC with two controllers, or one controller and a keyboard."));
                    if(c.back)pageTo(GP::Multiplayer);
                    else if(c.row==0||c.row==1){
                        if(!online.offline()||localStartup.active())pageStatus=lp::tr("Leave the current network session first.");
                        else{
                            if(!smoke)for(auto name:{"Player1","Player2"})importProfile(name,dataOverride.empty()?profileRoot(name):dataOverride/name);
                            local.initialize(localProfile(0)==data?config:loadSettings(localProfile(0)/"config.json"),
                                             localProfile(1)==data?config:loadSettings(localProfile(1)/"config.json"));
                            local.mode=c.row==0?lp::LocalSeats::Mode::Coop:lp::LocalSeats::Mode::Duel;local.friendlyFire=false;seatsBack=GP::Local;pageTo(GP::Seats);
                            if(splitPad){local.keyboard(0);if(!local.controller(1,splitPad))throw std::runtime_error("Virtual controller assignment failed");}
                        }
                    }else if(c.row==2){
                        int current=config.splitLayout=="side-by-side"?1:config.splitLayout=="top-and-bottom"?2:0;
                        config.splitLayout=std::array{"auto","side-by-side","top-and-bottom"}[lp::MenuNavigation::wrap(current+(c.delta?c.delta:1),3)];update();
                    }else if(c.row==3){config.splitFill=!config.splitFill;update();}
                }else if(gamePage==GP::Seats){
                    auto hint=local.claim>=0?lp::uiFormat("Press a button on Player %d's controller.",local.claim+1):
                        lp::uiFormat("P1: %s  |  P2: %s",local.seats[0].label().c_str(),local.seats[1].label().c_str());
                    auto c=screen(lp::tr("Local player setup"),{lp::tr("Player 1: use keyboard"),lp::tr("Player 1: claim controller"),
                        lp::tr("Player 2: use keyboard"),lp::tr("Player 2: claim controller"),option(lp::tr("Friendly Fire"),onOff(local.friendlyFire)),
                        lp::tr("Controls"),scene.active?lp::tr("Return to Pause"):lp::tr("Continue")},hint);
                    if(c.back){if(local.claim>=0)local.claim=-1;else if(!scene.active&&seatsBack==GP::Local)leaveLocal();else pageTo(seatsBack);}
                    else if(c.row==0||c.row==2){const int id=c.row/2;local.keyboard(id);local.seats[id].settings.input["device"]="keyboard";saveSeat(id);pageStatus.clear();}
                    else if(c.row==1||c.row==3){local.claim=c.row/2;local.clear();pageStatus.clear();}
                    else if(c.row==4&&local.mode==lp::LocalSeats::Mode::Coop&&!scene.active)local.friendlyFire=!local.friendlyFire;
                    else if(c.row==5){controlsBack=GP::Seats;pageTo(GP::Controls);}
                    else if(c.row==6){
                        if(!local.ready())pageStatus=lp::tr("Assign a separate device to each player first.");
                        else if(scene.active){local.clear();pageTo(GP::None);}
                        else if(local.mode==lp::LocalSeats::Mode::Duel){trainingMode=false;selectedMission=37;loadScene();}
                        else{campaignProgress=lp::loadCampaignProgress(localProfile(0));campaignMenu.navigation.page=CampaignMenu::Page::Areas;campaignMenu.navigation.row=0;local.clear();pageTo(GP::None);}
                    }
                }else if(gamePage==GP::Online){
                    const char* phases[]{lp::tr("Offline"),lp::tr("Waiting for peer"),lp::tr("Connected"),lp::tr("Loading"),lp::tr("In session"),lp::tr("Disconnected")};
                    auto hint=std::string(phases[static_cast<int>(online.phase())]);
                    if(online.pingMilliseconds()>=0)hint+=" | "+lp::uiFormat("%.0f ms",online.pingMilliseconds());
                    if(!online.error().empty())hint+=" | "+online.error();
                    auto c=screen(lp::tr("Online Play"),{option(lp::tr("IP address / port"),std::string(addressText.data())+(addressEditing?"|":"")),
                        option(lp::tr("UPnP when hosting"),onOff(onlineUpnp)),option(lp::tr("Friendly Fire"),onOff(friendlyFire)),
                        lp::tr("Host Points Duel"),lp::tr("Join Points Duel"),lp::tr("Host Campaign Co-op"),lp::tr("Join Campaign Co-op"),
                        lp::tr("Host: start or select mission"),lp::tr("Disconnect"),lp::tr("Reconnect retained match"),
                        lp::tr("Server status"),lp::tr("Stop local server"),lp::tr("Host saved co-op checkpoint")},hint);
                    if(c.back&&!addressEditing){if(!online.offline()&&scene.active)pageTo(GP::None);else pageTo(GP::Multiplayer);}
                    else if(c.row==0&&online.offline()&&!addressEditing){addressEditing=SDL_StartTextInput(window);pageStatus=lp::tr("Type or paste an IP address and optional port. Enter finishes.");}
                    else if((c.row==1||c.row==2)&&online.offline()){if(c.row==1)onlineUpnp=!onlineUpnp;else friendlyFire=!friendlyFire;}
                    else if(((c.row>=3&&c.row<=6)||c.row==12)&&online.offline()){
                        try{
                            lp::parsePeerAddress(addressText.data());config.onlineAddress=addressText.data();config.onlineUpnp=onlineUpnp;config.friendlyFire=friendlyFire;update();
                            onlineGameMode=c.row<5?"versus":"coop";requestResume=c.row==12;nativeOnline=true;inputs.clear();
                            connectOnline(c.row==3||c.row==5||c.row==12);showPanel=false;pageStatus=error;
                        }catch(const std::exception& failure){pageStatus=failure.what();}
                    }else if(c.row==7&&online.host()&&(online.phase()==lp::SessionPhase::Lobby||(!scene.active&&online.phase()==lp::SessionPhase::Playing))){
                        if(onlineGameMode=="versus"||resumeCheckpoint){if(resumeCheckpoint)selectedMission=resumeCheckpoint->mission;playMission();}
                        else{campaignMenu.navigation.page=CampaignMenu::Page::Areas;pageTo(GP::None);}
                    }else if(c.row==8){disconnectOnline();scene.release();gameAudio.stop();musicState=-1;inputs.clear();pageStatus.clear();}
                    else if(c.row==9&&online.recoverable()){reconnectOnline();showPanel=false;pageStatus=error;}
                    else if(c.row==10){serverStatus.poll(server.owned()?server.managementPort():27021,peerNow,true);
                        if(serverStatus.value().is_object()){auto status=lp::describeServerStatus(serverStatus.value(),server.owned()?server.managementPort()-1:27020);
                            pageStatus=status.listener+" | LAN: "+status.lan+" | WAN: "+status.external+" | UPnP: "+status.mapping;}
                        else pageStatus=lp::tr("Checking local server. Select again to refresh.");}
                    else if(c.row==11){try{disconnectOnline();if(server.owned())server.stop();pageStatus=lp::tr("Local server stopped.");}catch(const std::exception& failure){pageStatus=failure.what();}}
                }else if(gamePage==GP::Advanced){
                    auto c=screen(lp::tr("Advanced Options"),{lp::tr("Display"),lp::tr("Graphics"),lp::tr("Controls"),lp::tr("Texture Packs"),lp::tr("Testing & Diagnostics"),lp::tr("Local player setup")});
                    if(c.back){campaignMenu.navigation.page=CampaignMenu::Page::Options;campaignMenu.navigation.row=7;pageTo(GP::None);}
                    else if(c.row>=0&&c.row<5){controlsBack=GP::Advanced;pageTo(std::array{GP::Display,GP::Graphics,GP::Controls,GP::Packs,GP::Testing}[c.row]);}
                    else if(c.row==5&&local.engaged()){seatsBack=GP::Advanced;pageTo(GP::Seats);}
                }else if(gamePage==GP::Display){
                    auto c=screen(lp::tr("Display"),{lp::tr("Resolution preset"),number(lp::tr("Width"),proposedW),number(lp::tr("Height"),proposedH),
                        option(lp::tr("Fullscreen on apply"),onOff(proposedFullscreen)),option(lp::tr("Orientation"),config.orientation),
                        option(lp::tr("Display FPS"),config.fps?std::to_string(config.fps):std::string(lp::tr("Unlimited"))),
                        option(lp::tr("VSync"),onOff(config.vsync)),option(lp::tr("Split layout"),layoutLabel()),lp::tr("Apply window size"),
                        lp::tr("Keep display settings"),lp::tr("Revert display settings"),option(lp::tr("Split view"),fitLabel()),
                        lp::tr("Apply Original Phone preset")},pendingDisplay?lp::uiFormat("Reverting in %d seconds",std::max(0,int(std::ceil(std::chrono::duration<double>(displayDeadline-now).count())))):lp::tr("Left/Right adjusts the selected setting."));
                    if(c.back)pageTo(GP::Advanced);
                    else if(c.row>=0){const int delta=c.delta?c.delta:1;
                        switch(c.row){
                        case 0:{constexpr std::array<std::array<int,2>,7> presets{{{854,480},{1280,720},{1920,1080},{2560,1440},{480,854},{720,1280},{1080,1920}}};
                            auto at=std::find(presets.begin(),presets.end(),std::array{proposedW,proposedH});auto size=presets[lp::MenuNavigation::wrap(at==presets.end()?0:int(at-presets.begin())+delta,int(presets.size()))];proposedW=size[0];proposedH=size[1];break;}
                        case 1:proposedW=std::clamp(proposedW+delta,320,8192);break;
                        case 2:proposedH=std::clamp(proposedH+delta,240,8192);break;
                        case 3:proposedFullscreen=!proposedFullscreen;break;
                        case 4:{int old=config.orientation=="portrait"?2:config.orientation=="landscape-right"?1:0;
                            config.orientation=std::array{"landscape-left","landscape-right","portrait"}[lp::MenuNavigation::wrap(old+delta,3)];update();break;}
                        case 5:{int old=int(std::find(lp::presentationRates.begin(),lp::presentationRates.end(),config.fps)-lp::presentationRates.begin());
                            config.fps=lp::presentationRates[lp::MenuNavigation::wrap(old+delta,int(lp::presentationRates.size()))];update();break;}
                        case 6:config.vsync=!config.vsync;SDL_GL_SetSwapInterval(config.vsync?1:0);update();break;
                        case 7:{int old=config.splitLayout=="side-by-side"?1:config.splitLayout=="top-and-bottom"?2:0;
                            config.splitLayout=std::array{"auto","side-by-side","top-and-bottom"}[lp::MenuNavigation::wrap(old+delta,3)];update();break;}
                        case 8:try{previewDisplay(proposedW,proposedH,proposedRefresh,proposedFullscreen,proposedMonitor);pageStatus.clear();}
                            catch(const std::exception& failure){pageStatus=failure.what();}break;
                        case 9:if(pendingDisplay){pendingDisplay=false;update();pageStatus.clear();}break;
                        case 10:if(pendingDisplay)displayDeadline=now;break;
                        case 11:config.splitFill=!config.splitFill;update();break;
                        case 12:if(!c.delta)try{
                            auto preset=config;preset.applyOriginalPhonePreset();
                            if(config.width!=preset.width||config.height!=preset.height||config.fullscreen)
                                previewDisplay(preset.width,preset.height,preset.refreshRate,false,preset.monitor);
                            const bool reload=config.texturePacks!=preset.texturePacks;
                            config=std::move(preset);proposedW=config.width;proposedH=config.height;proposedFullscreen=false;
                            packReloadPending|=reload;if(scene.active)scene.filter(false);update();
                            pageStatus=pendingDisplay?lp::tr("Original Phone preset applied. Select Keep display settings to keep the new window size."):
                                reload&&scene.active?lp::tr("Original Phone preset applied. Texture packs clear after the mission."):
                                lp::tr("Original Phone preset applied. For the original frame target, select 10 FPS.");
                        }catch(const std::exception& failure){pageStatus=failure.what();}break;
                        }
                    }
                }else if(gamePage==GP::Graphics){
                    auto c=screen(lp::tr("Graphics"),{number(lp::tr("Internal Render Scale"),config.renderScale),number(lp::tr("MSAA"),config.msaa),
                        number(lp::tr("Field of View (Default: 56)"),int(config.fieldOfView)),number(lp::tr("Output sharpening"),config.sharpenStrength),
                        option(lp::tr("World textures"),config.textureFilter),option(lp::tr("HUD filtering"),config.hudFilter),
                        option(lp::tr("Native NPC torso aiming"),onOff(config.npcTorsoAiming))});
                    if(c.back)pageTo(GP::Advanced);
                    else if(c.row>=0){const int delta=c.delta?c.delta:1;switch(c.row){
                        case 0:config.renderScale=lp::MenuNavigation::wrap(config.renderScale-1+delta,4)+1;break;
                        case 1:config.msaa=std::array{0,2,4,8}[lp::MenuNavigation::wrap((config.msaa==8?3:config.msaa==4?2:config.msaa==2?1:0)+delta,4)];break;
                        case 2:config.fieldOfView=std::clamp(config.fieldOfView+2*delta,30.f,120.f);break;
                        case 3:config.sharpenStrength=std::clamp(config.sharpenStrength+5*delta,0,100);break;
                        case 4:config.textureFilter=config.textureFilter=="nearest"?"bilinear":"nearest";if(scene.active)scene.filter(config.textureFilter=="bilinear");break;
                        case 5:config.hudFilter=config.hudFilter=="nearest"?"linear":"nearest";break;
                        case 6:config.npcTorsoAiming=!config.npcTorsoAiming;break;
                    }update();}
                }else if(gamePage==GP::Controls||gamePage==GP::Bindings){
                    auto& settings=profileSettings();
                    auto& mapping=settings.input;
                    auto* pad=local.engaged()?local.seats[settingsSeat].pad:gamepad;
                    const bool keyboard=local.engaged()?local.seats[settingsSeat].keyboard:mapping.value("device",std::string("keyboard"))=="keyboard";
                    if(gamePage==GP::Bindings){
                        auto bindings=DesktopInput::forController(mapping,controllerGuid(pad)).value(keyboard?"keyboard":"controller",lp::Json(keyboard?DesktopInput::defaultKeyboard():DesktopInput::defaultController()));
                        std::vector<std::string> rows;
                        for(int i=0;i<19;i++){
                            int code=i<int(bindings.size())&&bindings[i].is_number_integer()?bindings[i].get<int>():-1;const char* name=nullptr;
                            if(code>=0)name=keyboard?SDL_GetScancodeName(static_cast<SDL_Scancode>(code)):code==32?"L2 / LT":code==33?"R2 / RT":SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(code));
                            rows.push_back(option(DesktopInput::actionLabel(i),name&&*name?name:lp::tr("Unbound")));
                        }
                        auto c=screen(lp::tr("Remap controls"),std::move(rows),bindingCapture<0?lp::tr("Confirm an action to change its binding."):lp::tr("Press a new key or button. Escape cancels."));
                        if(c.back){if(bindingCapture>=0)bindingCapture=-1;else pageTo(GP::Controls);}
                        else if(c.row>=0&&!c.delta)bindingCapture=c.row;
                    }else{
                        auto c=screen(lp::tr("Controls"),{option(lp::tr("Profile"),local.engaged()?(settingsSeat?"Player 2":"Player 1"):profile),
                            option(lp::tr("Device"),local.engaged()?local.seats[settingsSeat].label():keyboard?std::string(lp::tr("Keyboard")):pad?std::string(SDL_GetGamepadName(pad)):std::string(lp::tr("Controller disconnected"))),
                            option(lp::tr("Control Type"),mapping.value("controlScheme",std::string("A"))),
                            number(lp::tr("Dead zone %"),int(std::round(100*mapping.value("deadZone",.2)))),
                            option(lp::tr("Vibration"),onOff(mapping.value("vibration",true))),number(lp::tr("Vibration strength"),mapping.value("vibrationStrength",100)),
                            lp::tr("Test vibration"),lp::tr("Remap controls"),lp::tr("Local player setup")});
                        if(c.back)pageTo(controlsBack);
                        else if(c.row>=0){const int delta=c.delta?c.delta:1;bool save=false;switch(c.row){
                            case 0:if(local.engaged())settingsSeat^=1;break;
                            case 1:if(local.engaged()){if(controlsBack!=GP::Seats)seatsBack=GP::Controls;pageTo(GP::Seats);}
                                else{mapping["device"]=keyboard?"controller":"keyboard";save=true;}break;
                            case 2:mapping["controlScheme"]=mapping.value("controlScheme",std::string("A"))=="A"?"B":"A";save=true;break;
                            case 3:mapping["deadZone"]=std::clamp(mapping.value("deadZone",.2)+.05*delta,0.,.8);save=true;break;
                            case 4:mapping["vibration"]=!mapping.value("vibration",true);save=true;break;
                            case 5:mapping["vibrationStrength"]=std::clamp(mapping.value("vibrationStrength",100)+5*delta,0,100);save=true;break;
                            case 6:{auto& motor=local.engaged()?local.seats[settingsSeat].haptics:haptics;
                                auto result=motor.play(pad,HapticPulse::sample(),mapping.value("vibration",true),mapping.value("vibrationStrength",100),SDL_GetTicks(),true);
                                pageStatus=result==GamepadHaptics::Result::Sent?lp::tr("Vibration test sent."):lp::tr("Vibration unavailable: check controller and vibration settings.");break;}
                            case 7:pageTo(GP::Bindings);break;
                            case 8:if(local.engaged()){if(controlsBack!=GP::Seats)seatsBack=GP::Controls;pageTo(GP::Seats);}break;
                        }if(save)updateInput();}
                    }
                }else if(gamePage==GP::Packs){
                    std::vector<std::string> rows{lp::tr("Rescan texture packs")};
                    for(const auto& pack:texturePacks.available()){
                        const auto enabled=std::find(config.texturePacks.begin(),config.texturePacks.end(),pack.id);
                        rows.push_back((enabled==config.texturePacks.end()?std::string("[ ] "):"["+std::to_string(enabled-config.texturePacks.begin()+1)+"] ")+pack.name);
                    }
                    auto c=screen(lp::tr("Texture Packs"),std::move(rows),scene.active?lp::tr("Changes take effect after the match."):lp::tr("Confirm toggles a pack. Left/Right changes its priority."));
                    if(c.back)pageTo(GP::Advanced);
                    else if(c.row==0){if(scene.active)packReloadPending=true;else discoverPacks();}
                    else if(c.row>0){
                        auto id=texturePacks.available().at(c.row-1).id;auto& enabled=config.texturePacks;auto found=std::find(enabled.begin(),enabled.end(),id);
                        if(!c.delta){if(found==enabled.end())enabled.push_back(id);else enabled.erase(found);}
                        else if(found!=enabled.end()){auto where=int(found-enabled.begin()),to=std::clamp(where+c.delta,0,int(enabled.size())-1);std::swap(enabled[where],enabled[to]);}
                        update();packReloadPending=true;
                    }
                }else if(gamePage==GP::Testing){
                    auto& target=profileSettings();auto& testing=target.testing;const int index=testingMission-1;
                    auto c=screen(lp::tr("Testing & Diagnostics"),{option(lp::tr("Invincibility"),onOff(testing.invincible)),option(lp::tr("Unlimited T-ENG"),onOff(testing.unlimitedHeat)),
                        option(lp::tr("Unlimited ammo"),onOff(testing.unlimitedAmmo)),option(lp::tr("Mission"),lp::missionId(testingMission).key()),
                        number(lp::tr("Mission availability override"),testing.availability[index]),number(lp::tr("Mission rank override"),testing.ranks[index]),lp::tr("Export diagnostics")},
                        lp::tr("Overrides: -1 follows the save. Gameplay cheats are disabled in Points Duel."));
                    if(c.back)pageTo(GP::Advanced);
                    else if(c.row>=0){const int delta=c.delta?c.delta:1;switch(c.row){
                        case 0:testing.invincible=!testing.invincible;break;
                        case 1:testing.unlimitedHeat=!testing.unlimitedHeat;break;
                        case 2:testing.unlimitedAmmo=!testing.unlimitedAmmo;break;
                        case 3:testingMission=lp::MenuNavigation::wrap(index+delta,36)+1;break;
                        case 4:testing.availability[index]=lp::MenuNavigation::wrap(testing.availability[index]+1+delta,3)-1;break;
                        case 5:testing.ranks[index]=lp::MenuNavigation::wrap(testing.ranks[index]+1+delta,6)-1;break;
                        case 6:try{pageStatus=exportDiagnostics().string();}catch(const std::exception& failure){pageStatus=failure.what();}break;
                    }
                    if(c.row<6){if(local.engaged()&&localProfile(settingsSeat)!=data){if(!safeMode)target.save(localProfile(settingsSeat)/"config.json");}
                        else{config.testing=testing;update();}}}
                }
            }
            if(showPanel){
            ImGui::SetNextWindowPos(ImVec2(width*.5f,height*.5f),ImGuiCond_FirstUseEver,ImVec2(.5f,.5f));
            ImGui::SetNextWindowSize(ImVec2(std::min(760.f,width-24.f),std::max(150.f,height-24.f)),ImGuiCond_FirstUseEver);ImGui::Begin(lp::tr("Lost Planet SH - Settings"));
            if(ImGui::Button(lp::tr("Help"))){showHelp=true;showPanel=false;helpPanel.returnToSettings=true;helpPanel.navigation.reset();inputs.clear();}ImGui::SameLine();
            ImGui::BeginDisabled(scene.active&&online.phase()==lp::SessionPhase::Disconnected);
            if(ImGui::Button(scene.active?lp::tr("Resume game"):lp::tr("Return to campaign"))){showPanel=false;inputs.clear();}ImGui::EndDisabled();
            if(!error.empty())ImGui::TextWrapped(lp::tr("%s"),error.c_str());
            if(ImGui::CollapsingHeader(lp::tr("Online campaign co-op"),ImGuiTreeNodeFlags_DefaultOpen)){
                ImGui::BeginDisabled(online.active());ImGui::BeginDisabled(localStartup.active());ImGui::InputText(lp::tr("IP address / port"),addressText.data(),addressText.size());
                ImGui::Checkbox(lp::tr("UPnP when hosting"),&onlineUpnp);ImGui::Checkbox(lp::tr("Loopback-only local test"),&onlineLocalOnly);
                ImGui::Checkbox(lp::tr("Friendly Fire"),&friendlyFire);
                ImGui::EndDisabled();
                config.onlineAddress=addressText.data();config.onlineUpnp=onlineUpnp;config.onlineLocalOnly=onlineLocalOnly;config.friendlyFire=friendlyFire;
                ImGui::BeginDisabled(localStartup.active());
                auto launchLocal=[&](const std::string& mode){try{
                    auto address=lp::parsePeerAddress(addressText.data());if(address.port==65535)throw std::runtime_error("Leave a port available for loopback management");
                    server.selectManagementPort(static_cast<std::uint16_t>(address.port+1));localLaunchPort=address.port;
                    if(!safeMode)saveSettings();
                    localStartup.begin(mode,address.port,peerNow);error=lp::tr("Checking local server and starting profiles...");
                }catch(const std::exception& failure){error=failure.what();}};
                auto queueLocalClick=[&](const std::string& mode){
                    if(localPairCheck!=mode||localPairInputStage>=3||totalFrames<10||totalFrames%5)return;
                    auto low=ImGui::GetItemRectMin(),high=ImGui::GetItemRectMax();float x=(low.x+high.x)*.5f,y=(low.y+high.y)*.5f;localPairMouse=ImVec2(x,y);SDL_Event click{};
                    if(localPairInputStage==0){click.type=SDL_EVENT_MOUSE_MOTION;click.motion.windowID=SDL_GetWindowID(window);click.motion.x=x;click.motion.y=y;}
                    else{click.type=localPairInputStage==1?SDL_EVENT_MOUSE_BUTTON_DOWN:SDL_EVENT_MOUSE_BUTTON_UP;click.button.windowID=SDL_GetWindowID(window);click.button.button=SDL_BUTTON_LEFT;click.button.down=localPairInputStage==1;click.button.x=x;click.button.y=y;}
                    if(!SDL_PushEvent(&click))throw std::runtime_error("Cannot queue isolated local launcher click");++localPairInputStage;
                };
                if(ImGui::Button(lp::tr("Test Local Co-op"))){if(localPairCheck=="coop")localPairClicked=true;launchLocal("coop");}queueLocalClick("coop");ImGui::SameLine();
                if(ImGui::Button(lp::tr("Test Local Versus"))){if(localPairCheck=="versus")localPairClicked=true;launchLocal("versus");}queueLocalClick("versus");
                ImGui::EndDisabled();
                if(localStartup.active()){
                    auto label=lp::tr("Stop waiting for profiles");auto& style=ImGui::GetStyle();
                    float right=ImGui::GetCursorScreenPos().x+ImGui::GetContentRegionAvail().x;
                    if(ImGui::GetItemRectMax().x+style.ItemSpacing.x+ImGui::CalcTextSize(label).x+2*style.FramePadding.x<right)ImGui::SameLine();
                    if(ImGui::Button(label))localStartup.cancel();
                }
                ImGui::BeginDisabled(localStartup.active());
                if(ImGui::Button(lp::tr("Host co-op"))){requestResume=false;onlineGameMode="coop";inputs.clear();connectOnline(true);}ImGui::SameLine();
                if(ImGui::Button(lp::tr("Join co-op"))){requestResume=false;onlineGameMode="coop";inputs.clear();connectOnline(false);}
                ImGui::BeginDisabled(!fs::is_regular_file(lp::nativeCheckpointPath(data)));
                if(ImGui::Button(lp::tr("Rehost saved co-op checkpoint"))){requestResume=true;onlineGameMode="coop";inputs.clear();connectOnline(true);}ImGui::EndDisabled();
                if(ImGui::Button(lp::tr("Host Points Duel"))){onlineGameMode="versus";inputs.clear();connectOnline(true);}ImGui::SameLine();
                if(ImGui::Button(lp::tr("Join Points Duel"))){onlineGameMode="versus";inputs.clear();connectOnline(false);}ImGui::EndDisabled();ImGui::EndDisabled();
                const char* phases[]{lp::tr("Offline"),lp::tr("Waiting for peer"),lp::tr("Connected - select a mission"),lp::tr("Loading shared mission"),lp::tr("In session"),lp::tr("Disconnected")};
                ImGui::TextUnformatted(phases[static_cast<int>(online.phase())]);
                if(online.pingMilliseconds()>=0)ImGui::Text(lp::tr("Peer round trip: %.0f ms"),online.pingMilliseconds());
                if(!online.error().empty())ImGui::TextWrapped(lp::tr("%s"),online.error().c_str());
                if(scene.active&&scene.game.coop&&online.recoverable()){
                    if(ImGui::Button(lp::tr("Reconnect retained match")))reconnectOnline();
                    ImGui::TextWrapped(lp::tr("Host reconnects first, then the same partner reconnects. The host's paused world is retained, including downed players. Restarted applications must use a saved co-op checkpoint instead."));
                }
                if(!online.offline()){
                    if(ImGui::Button(lp::tr("Disconnect"))){disconnectOnline();scene.release();inputs.clear();gameAudio.stop();musicState=-1;}
                    if(online.host()&&online.phase()==lp::SessionPhase::Lobby){ImGui::SameLine();if(onlineGameMode=="versus"){if(ImGui::Button(lp::tr("Start Points Duel")))playMission();}
                        else if(resumeCheckpoint){if(ImGui::Button(lp::tr("Resume saved mission"))){selectedMission=resumeCheckpoint->mission;playMission();}}
                        else if(ImGui::Button(lp::tr("Select campaign mission")))showPanel=false;}
                }
                try{auto address=privateLocalPort?lp::parsePeerAddress("127.0.0.1:"+std::to_string(*privateLocalPort)):lp::parsePeerAddress(addressText.data());if(address.port==65535)throw std::runtime_error("Leave a port available for loopback management");
                    auto managementPort=privateLocalPort?privateLocalServer.managementPort():server.owned()?server.managementPort():static_cast<std::uint16_t>(address.port+1);
                    bool refresh=ImGui::Button(lp::tr("Refresh local server status"));serverStatus.poll(managementPort,peerNow,refresh);
                    ImGui::SameLine();if(ImGui::Button(lp::tr("Stop local server"))){bool privateSession=privateLocalPort.has_value();localStartup.cancel();disconnectOnline();if(!privateSession){if(!server.owned())server.selectManagementPort(static_cast<std::uint16_t>(address.port+1));server.stop();}serverStatus.invalidate();scene.release();inputs.clear();if(serverPanelCheck)serverPanelStopped=true;}
                    if(serverPanelCheck&&!serverPanelStopped&&serverPanelFrames>=15)serverStopClick.queue(window,totalFrames);
                    if(serverStatus.value().is_object()){
                        auto status=lp::describeServerStatus(serverStatus.value(),static_cast<std::uint16_t>(managementPort-1));
                        if(!localPairCheck.empty()&&status.peers==2&&status.loopbackOnly&&serverStatus.value().value("gameMode",std::string{})=="windows-"+localPairCheck)++localPairConnectedFrames;
                        ImGui::Text(lp::tr("Local server: %s | %d / 2 peers"),status.registered?lp::tr("Registered"):lp::tr("Idle"),status.peers);
                        ImGui::Text(lp::tr("Listener: %s"),status.listener.c_str());ImGui::Text(lp::tr("LAN address: %s"),status.lan.empty()?lp::tr("Unknown - use ipconfig"):status.lan.c_str());
                        if(serverPanelCheck){++serverPanelFrames;serverPanelLocal=status.loopbackOnly;ImGui::SetScrollHereY(.5f);}
                        ImGui::Text(lp::tr("External address: %s"),status.externalKnown?status.external.c_str():lp::tr("Unknown (not detected)"));
                        ImGui::TextWrapped(lp::tr("UPnP: %s"),status.mapping.empty()?lp::tr("Unknown"):status.mapping.c_str());
                        if(status.loopbackOnly)ImGui::TextWrapped(lp::tr("Loopback-only listener: only this computer can connect. Stop the server and disable Local test before hosting over LAN/Internet."));
                        else{
                            if(ImGui::Button(lp::tr("Copy LAN address"))&&!status.lan.empty())SDL_SetClipboardText(status.lan.c_str());ImGui::SameLine();
                            ImGui::BeginDisabled(!status.externalKnown);if(ImGui::Button(lp::tr("Copy external address")))SDL_SetClipboardText(status.external.c_str());ImGui::EndDisabled();
                            ImGui::TextWrapped(lp::tr("%s"),status.forwarding.c_str());
                            ImGui::TextWrapped(lp::tr("Firewall: allow lpsh-server.exe on your trusted Private network, or run this PowerShell command as administrator. Review it first; it is never executed automatically."));
                            ImGui::TextWrapped(lp::tr("%s"),status.firewall.c_str());if(ImGui::Button(lp::tr("Copy firewall command")))SDL_SetClipboardText(status.firewall.c_str());
                            ImGui::TextWrapped(lp::tr("If Windows marks this trusted home network Public, change it to Private or explicitly review a Public-profile rule. Never forward the loopback management port."));
                            if(status.cgnat)ImGui::TextWrapped(lp::tr("Probable CGNAT/private WAN: direct hosting needs a public IPv4 address or router/ISP change. A port mapping does not bypass CGNAT."));
                            else ImGui::TextWrapped(status.externalKnown?lp::tr("No private WAN was reported. Internet reachability is not verified by this status."):lp::tr("CGNAT status unknown: no router WAN address was detected. If forwarding fails, ask the ISP whether you have public IPv4."));
                        }
                    }else ImGui::TextWrapped(lp::tr("No local server status: %s"),serverStatus.error().empty()?lp::tr("Checking..."):serverStatus.error().c_str());
                    ImGui::TextWrapped(lp::tr("Status queries only this PC's loopback management service, never the remote guest/host address. No relay fallback is included."));
                }catch(const std::exception& failure){error=failure.what();}
            }
            if(ImGui::CollapsingHeader(lp::tr("Testing options"))){
                ImGui::Checkbox(lp::tr("Invincibility"),&config.testing.invincible);
                ImGui::Checkbox(lp::tr("Unlimited T-ENG (999)"),&config.testing.unlimitedHeat);
                ImGui::Checkbox(lp::tr("Unlimited ammo / grenades / suit missiles"),&config.testing.unlimitedAmmo);
                ImGui::Checkbox(lp::tr("Enable original debug navigation"),&config.testing.debugMenu);
                if(config.testing.debugMenu&&ImGui::Button(lp::tr("Open original Debug Menu")))showDebugMenu=true;
                ImGui::TextWrapped(lp::tr("Assisted results are stored separately from normal campaign ranks. Overrides never modify original saves."));
                if(ImGui::Button(lp::tr("Unlock all for testing")))config.testing.availability.fill(1);
                ImGui::SameLine();if(ImGui::Button(lp::tr("Clear mission overrides"))){config.testing.availability.fill(-1);config.testing.ranks.fill(-1);}
                if(ImGui::BeginTable("Mission testing overrides",3,ImGuiTableFlags_Borders|ImGuiTableFlags_ScrollY,ImVec2(0,200))){
                    ImGui::TableSetupColumn(lp::tr("Mission"));ImGui::TableSetupColumn(lp::tr("Availability"));ImGui::TableSetupColumn(lp::tr("Rank"));ImGui::TableHeadersRow();
                    for(int i=0;i<36;i++){auto id=lp::missionId(i+1);ImGui::PushID(i);ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::TextUnformatted(id.key().c_str());ImGui::TableNextColumn();
                        const char* availability[]{lp::tr("Saved"),lp::tr("Locked"),lp::tr("Unlocked")};int availabilityIndex=config.testing.availability[i]+1;
                        ImGui::SetNextItemWidth(-1);if(ImGui::Combo("##availability",&availabilityIndex,availability,3))config.testing.availability[i]=availabilityIndex-1;
                        ImGui::TableNextColumn();const char* ranks[]{lp::tr("Saved"),lp::tr("None"),"C","B","A","S"};int rankIndex=config.testing.ranks[i]+1;
                        ImGui::SetNextItemWidth(-1);if(ImGui::Combo("##rank",&rankIndex,ranks,6))config.testing.ranks[i]=rankIndex-1;ImGui::PopID();}
                    ImGui::EndTable();}
                if(ImGui::Button(lp::tr("Save testing options")))saveSettings();
            }
            if(scene.active){
                ImGui::SameLine();if(ImGui::Button(lp::tr("Return to asset viewer"))){disconnectOnline();scene.release();assetPreview=true;}
                ImGui::TextWrapped(lp::tr("WASD/arrows move, Q/E turn. Space/R2 fires, R/Square reloads, F/Cross interacts, G/R1 throws grenades. Enter/Cross confirms; Circle goes back. Escape/Options pauses; F1 or L3 + R3 opens desktop tools."));
                ImGui::Text(lp::tr("Position %.1f / %.1f / %.1f"),scene.player.position.x,scene.player.position.y,scene.player.position.z);
                ImGui::Checkbox(lp::tr("Show player model"),&scene.showPlayer);
                ImGui::Checkbox(lp::tr("Falling snow (original effect)"),&scene.showSnow);
                if(ImGui::Button(lp::tr("Restart mission"))){selectedMission=scene.missionNumber;playMission();inputs.clear();}
                if(ImGui::TreeNode(lp::tr("Recovered mission events"))){
                    for(const auto& record:scene.mission.events){ImGui::Text(lp::tr("Event %d type %d next %d"),record.number,record.type,record.next);if(!record.text.empty())ImGui::TextWrapped(lp::tr("%s"),record.text.c_str());}ImGui::TreePop();}
            }
            ImGui::BeginDisabled(online.active()||localStartup.active());
            profileTabs.begin(profile);
            if(ImGui::BeginTabBar("profiles")){for(int i=0;i<2;i++){const char* label=i==0?lp::tr("Player 1"):lp::tr("Player 2");
                std::string selected=i==0?"Player1":"Player2";
                bool activeTab=ImGui::BeginTabItem(label,nullptr,profileTabs.force(selected,profile)?ImGuiTabItemFlags_SetSelected:0);
                if(profileTabsCheck&&profileTabStep<7&&profileTabStep%2==0&&selected==(profileTabStep==0||profileTabStep==4?"Player2":"Player1"))profileTabClick.queue(window,totalFrames);
                if(activeTab){
                    if(profileTabs.activate(selected,profile)){
                        if(pendingDisplay)config.restoreDisplayMode(previousConfig);
                        if(!smoke&&!safeMode)saveSettings();
                        scene.release();inputs.clear();gameAudio.stop();musicState=-1;
                        haptics.stop(gamepad);hapticStatus.clear();profile=selected;data=dataOverride.empty()?profileRoot(profile):dataOverride/profile;
                        if(!smoke)importProfile(profile,data);config=safeMode?lp::Config{}:loadSettings(data/"config.json");lp::ensureProfileIdentity(config,data);restoreOnlinePreferences();proposedW=config.width;proposedH=config.height;
                        campaignProgress=lp::loadCampaignProgress(data);inputPanel.capture=-1;discoverPacks();campaignMenu.release();campaignMenu.load(assets,manifest);selectTexture();
                        proposedRefresh=config.refreshRate;proposedFullscreen=config.fullscreen;proposedMonitor=config.monitor;applyDisplay();SDL_GL_SetSwapInterval(config.vsync?1:0);pendingDisplay=false;}
                    if(profileTabsCheck&&profileTabStep%2==0&&profileTabStep<7&&profileTabClick.stage==3&&profile==(profileTabStep==0||profileTabStep==4?"Player2":"Player1")){
                        bool second=profile=="Player2";float expected=second?(profileTabStep==0?78.f:80.f):(profileTabStep==2?56.f:58.f);
                        if(config.fieldOfView!=expected||config.input.value("controlScheme",std::string{})!=(second?"B":"A")||config.fullscreen)throw std::runtime_error("Profile tab loaded the wrong independent settings");
                        ++profileTabClicks;profileTabClick.reset();profileSaveClick.reset();
                        if(profileTabStep<4)config.fieldOfView=expected+2;
                        profileTabStep+=profileTabStep==4?2:1;
                    }
                    ImGui::Text(lp::tr("Active process: %s"),profile.c_str());
                    ImGui::TextUnformatted(lp::tr("Profiles are stored independently under AppData."));ImGui::EndTabItem();}}ImGui::EndTabBar();profileTabs.end(profile);}
            ImGui::EndDisabled();ImGui::TextWrapped(lp::tr("Switching profiles returns to the menu; disconnect before switching an online profile."));
            inputPanel.draw(config,controllerGuid(gamepad),[&](bool enabled,int strength){
                using Result=GamepadHaptics::Result;
                if(ImGui::Button(lp::tr("Test vibration"))){
                    switch(haptics.play(gamepad,HapticPulse::sample(),enabled,strength,SDL_GetTicks(),true)){
                    case Result::Sent:hapticStatus=lp::tr("Driver accepted the test. Check that you feel the vibration.");break;
                    case Result::Disabled:hapticStatus=lp::tr("Enable vibration to run the test.");break;
                    case Result::ZeroStrength:hapticStatus=lp::tr("Raise vibration strength above zero to run the test.");break;
                    case Result::NoController:hapticStatus=lp::tr("No controller connected.");break;
                    case Result::Unsupported:hapticStatus=lp::tr("The selected controller does not report vibration support.");break;
                    case Result::Failed:hapticStatus=std::string(lp::tr("Controller vibration failed:"))+" "+SDL_GetError();break;
                    case Result::Suppressed:break;
                    }
                }
                if(!hapticStatus.empty())ImGui::TextWrapped("%s",hapticStatus.c_str());
            });if(inputPanel.saveRequested){saveSettings();inputPanel.saveRequested=false;}
            if(config.input.value("device",std::string("keyboard"))=="controller"){
                int count=0;auto ids=SDL_GetGamepads(&count);auto currentName=gamepad?SDL_GetGamepadName(gamepad):"No controller connected";
                if(ImGui::BeginCombo(lp::tr("Active controller"),currentName)){
                    for(int i=0;i<count;i++){auto name=SDL_GetGamepadNameForID(ids[i]);bool selected=gamepad&&SDL_GetGamepadID(gamepad)==ids[i];
                        ImGui::PushID(static_cast<int>(ids[i]));if(ImGui::Selectable(name?name:"Unknown controller",selected)&&!selected){
                            haptics.stop(gamepad);hapticStatus.clear();if(gamepad)SDL_CloseGamepad(gamepad);gamepad=SDL_OpenGamepad(ids[i]);inputs.clear();inputPanel.capture=-1;
                            config.input["preferredController"]=controllerGuid(gamepad);}ImGui::PopID();}ImGui::EndCombo();}SDL_free(ids);
            }
            if(ImGui::CollapsingHeader(lp::tr("Display"),ImGuiTreeNodeFlags_DefaultOpen)){
                const char* fpsNames[]={lp::tr("10 FPS"),lp::tr("20 FPS"),lp::tr("30 FPS"),lp::tr("60 FPS"),lp::tr("120 FPS"),lp::tr("144 FPS"),lp::tr("Unlimited")};
                int cap=static_cast<int>(std::find(lp::presentationRates.begin(),lp::presentationRates.end(),config.fps)-lp::presentationRates.begin());
                if(ImGui::Combo(lp::tr("Presentation"),&cap,fpsNames,int(std::size(fpsNames))))config.fps=lp::presentationRates[cap];
                if(ImGui::Checkbox(lp::tr("VSync"),&config.vsync))SDL_GL_SetSwapInterval(config.vsync?1:0);
                ImGui::SliderFloat(lp::tr("Field of View (Default: 56)"),&config.fieldOfView,30,120,"%.0f");
                ImGui::Checkbox(lp::tr("Native NPC torso aiming"),&config.npcTorsoAiming);
                ImGui::SliderInt(lp::tr("Internal Render Scale"),&config.renderScale,1,4,"%dx");
                const char* msaaNames[]{lp::tr("Off"),"2x","4x","8x"};int msaa=config.msaa==0?0:config.msaa==2?1:config.msaa==4?2:3;
                if(ImGui::Combo(lp::tr("MSAA"),&msaa,msaaNames,4))config.msaa=msaa==0?0:msaa==1?2:msaa==2?4:8;
                ImGui::SliderInt(lp::tr("Output sharpening"),&config.sharpenStrength,0,100);
                bool linear=config.textureFilter=="bilinear";if(ImGui::Checkbox(lp::tr("Bilinear world textures"),&linear)){config.textureFilter=linear?"bilinear":"nearest";if(scene.active)scene.filter(linear);}
                bool hudLinear=config.hudFilter=="linear";if(ImGui::Checkbox(lp::tr("Linear HUD artwork"),&hudLinear))config.hudFilter=hudLinear?"linear":"nearest";
                if(scene.active)ImGui::Text(lp::tr("Internal: %d x %d / effective %dx / MSAA %d"),renderTarget.plan().width,renderTarget.plan().height,renderTarget.plan().scale,renderTarget.plan().samples);
                const char* orientations[]={"landscape-left","landscape-right","portrait"};
                const char* orientationNames[]{lp::tr("Landscape - rotated left"),lp::tr("Landscape - rotated right"),lp::tr("Portrait")};
                int orientation=config.orientation=="portrait"?2:config.orientation=="landscape-right"?1:0;
                if(ImGui::Combo(lp::tr("Orientation"),&orientation,orientationNames,3))config.orientation=orientations[orientation];
                const char* resolutions[]={"854x480","1280x720","1920x1080","2560x1440","480x854","720x1280","1080x1920"};
                static int resolution=0;if(ImGui::Combo(lp::tr("Preset"),&resolution,resolutions,7)){
                    std::string value=resolutions[resolution];auto separator=value.find('x');proposedW=std::stoi(value.substr(0,separator));proposedH=std::stoi(value.substr(separator+1));}
                ImGui::InputInt(lp::tr("Width"),&proposedW);ImGui::InputInt(lp::tr("Height"),&proposedH);
                ImGui::Checkbox(lp::tr("Fullscreen on apply"),&proposedFullscreen);
                int displayCount=0;auto displayIds=SDL_GetDisplays(&displayCount);
                if(displayIds&&displayCount>0&&ImGui::BeginCombo(lp::tr("Monitor"),SDL_GetDisplayName(displayIds[std::clamp(proposedMonitor,0,displayCount-1)]))){
                    for(int i=0;i<displayCount;i++)if(ImGui::Selectable(SDL_GetDisplayName(displayIds[i]),proposedMonitor==i))proposedMonitor=i;ImGui::EndCombo();}
                if(displayIds&&displayCount>0){int modeCount=0;auto modes=SDL_GetFullscreenDisplayModes(displayIds[std::clamp(proposedMonitor,0,displayCount-1)],&modeCount);
                    if(ImGui::BeginCombo(lp::tr("Monitor modes"),lp::tr("Select a resolution / refresh rate"))){
                        for(int i=0;i<modeCount;i++){auto mode=modes[i];auto label=std::to_string(mode->w)+" x "+std::to_string(mode->h)+" @ "+std::to_string(static_cast<int>(mode->refresh_rate))+" Hz";ImGui::PushID(i);
                            if(ImGui::Selectable(label.c_str())){proposedW=mode->w;proposedH=mode->h;proposedRefresh=mode->refresh_rate;}ImGui::PopID();}ImGui::EndCombo();}SDL_free(modes);}
                SDL_free(displayIds);
                if(ImGui::Button(lp::tr("Apply size"))&&proposedW>0&&proposedH>0){GLint limit;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
                    if(proposedW<=limit&&proposedH<=limit){try{previewDisplay(proposedW,proposedH,proposedRefresh,proposedFullscreen,proposedMonitor);}catch(const std::exception& failure){error=failure.what();}}}
                if(pendingDisplay){ImGui::SameLine();if(ImGui::Button(lp::tr("Keep display settings")))pendingDisplay=false;
                    if(pendingDisplay){ImGui::SameLine();if(ImGui::Button(lp::tr("Revert display settings")))displayDeadline=now;
                        ImGui::Text(lp::tr("Reverting in %d seconds"),std::max(0,static_cast<int>(std::ceil(std::chrono::duration<double>(displayDeadline-now).count()))));}}
                if(ImGui::Button(lp::tr("Save active profile"))){saveSettings();if(profileTabsCheck&&(profileTabStep==1||profileTabStep==3)){++profileSaveClicks;++profileTabStep;profileTabClick.reset();profileSaveClick.reset();}}
                if(profileTabsCheck&&(profileTabStep==1||profileTabStep==3))profileSaveClick.queue(window,totalFrames);
                ImGui::Checkbox(lp::tr("Wireframe"),&wireframe);ImGui::Checkbox(lp::tr("Rotate preview"),&turntable);ImGui::SliderFloat(lp::tr("Zoom"),&zoom,1.2f,8.0f);
            }
            if(ImGui::CollapsingHeader(lp::tr("Models"),ImGuiTreeNodeFlags_DefaultOpen)){
                ImGui::Checkbox(lp::tr("Show asset preview behind settings"),&assetPreview);
                ImGui::TextWrapped(lp::tr("%s"),model.key.c_str());
                if(ImGui::BeginListBox("##models",ImVec2(-1,150))){for(int i=0;i<static_cast<int>(manifest["models"].size());i++){
                    auto name=manifest["models"][i]["key"].get<std::string>();if(ImGui::Selectable(name.c_str(),i==modelIndex)){modelIndex=i;loadModel();}}
                    ImGui::EndListBox();}
            }
            if(ImGui::CollapsingHeader(lp::tr("English textures"))){
                ImGui::TextWrapped(lp::tr("Packs: texture-packs beside the EXE, shared AppData/LostPlanetSH/texture-packs, or this profile's texture-packs. Later enabled packs win."));
                if(ImGui::Button(lp::tr("Rescan texture packs")))discoverPacks();
                for(const auto& pack:texturePacks.available()){
                    auto found=std::find(config.texturePacks.begin(),config.texturePacks.end(),pack.id);bool enabled=found!=config.texturePacks.end();
                    ImGui::PushID(pack.id.c_str());if(ImGui::Checkbox(pack.name.c_str(),&enabled)){if(enabled)config.texturePacks.push_back(pack.id);else config.texturePacks.erase(found);}ImGui::PopID();}
                for(size_t i=0;i<config.texturePacks.size();i++){ImGui::PushID(static_cast<int>(i));ImGui::Text(lp::tr("%zu: %s"),i+1,config.texturePacks[i].c_str());
                    if(i){ImGui::SameLine();if(ImGui::SmallButton(lp::tr("Move earlier")))std::swap(config.texturePacks[i],config.texturePacks[i-1]);}ImGui::PopID();}
                ImGui::BeginDisabled(online.active());
                if(ImGui::Button(lp::tr("Apply packs (restarts active mission)"))){discoverPacks();campaignMenu.release();campaignMenu.load(assets,manifest);selectTexture();if(scene.active)loadScene();saveSettings();}
                ImGui::EndDisabled();
                ImGui::Checkbox(lp::tr("Apply selected texture to model"),&textured);
                if(ImGui::BeginListBox("##textures",ImVec2(-1,140))){for(int i=0;i<static_cast<int>(manifest["textures"].size());i++){
                    auto name=manifest["textures"][i]["key"].get<std::string>();if(ImGui::Selectable(name.c_str(),i==textureIndex)){textureIndex=i;selectTexture();}}
                    ImGui::EndListBox();}
                if(texture)ImGui::Image(static_cast<ImTextureID>(texture),ImVec2(240,240));
            }
            if(ImGui::CollapsingHeader(lp::tr("Translated resources"))){
                for(auto it=texts.begin();it!=texts.end();++it)if(ImGui::TreeNode(it.key().c_str())){
                    ImGui::TextWrapped(lp::tr("%s"),it.value().get<std::string>().c_str());ImGui::TreePop();}
                ImGui::Text(lp::tr("UTF-8 catalog entries: %zu"),strings.size());
            }
            if(ImGui::CollapsingHeader(lp::tr("Audio / Controller"))){
                ImGui::Checkbox(lp::tr("Mute audio"),&config.muteAudio);ImGui::SliderInt(lp::tr("Music volume"),&config.musicVolume,0,100,"%d%%");ImGui::SliderInt(lp::tr("Effects volume"),&config.effectsVolume,0,100,"%d%%");
                if(ImGui::BeginCombo(lp::tr("Sound"),manifest["sounds"].empty()?"none":manifest["sounds"][soundIndex]["key"].get<std::string>().c_str())){
                    for(int i=0;i<static_cast<int>(manifest["sounds"].size());i++)if(ImGui::Selectable(manifest["sounds"][i]["key"].get<std::string>().c_str(),i==soundIndex))soundIndex=i;
                    ImGui::EndCombo();}
                if(ImGui::Button(lp::tr("Play converted audio"))&&!manifest["sounds"].empty()){
                    if(audio){SDL_DestroyAudioStream(audio);audio=nullptr;}SDL_AudioSpec spec;Uint8* samples=nullptr;Uint32 length=0;
                    auto path=assets/manifest["sounds"][soundIndex]["file"].get<std::string>();
                    if(SDL_LoadWAV(path.string().c_str(),&spec,&samples,&length)){
                        audio=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
                        if(audio){SDL_PutAudioStreamData(audio,samples,static_cast<int>(length));SDL_ResumeAudioStreamDevice(audio);}SDL_free(samples);}}
                ImGui::SameLine();if(ImGui::Button(lp::tr("Stop audio"))&&audio){SDL_DestroyAudioStream(audio);audio=nullptr;}
            }
            ImGui::TextWrapped(lp::tr("Development build. Native networking integration, Training/Versus, full campaign routes and original-behavior fidelity remain under verification."));
            if(ImGui::Button(lp::tr("Reset native settings...")))ImGui::OpenPopup(lp::tr("Reset native settings?"));
            if(ImGui::BeginPopupModal(lp::tr("Reset native settings?"),nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
                ImGui::TextWrapped(lp::tr("Reset this profile's settings and testing overrides? The current config is backed up. Campaign progress and original saves are not changed."));
                if(ImGui::Button(lp::tr("Reset and keep backup"))){try{config=lp::Config::reset(data/"config.json");lp::ensureProfileIdentity(config,data);restoreOnlinePreferences();safeMode=false;
                    inputs.clear();inputPanel.capture=-1;proposedW=config.width;proposedH=config.height;proposedRefresh=config.refreshRate;proposedFullscreen=config.fullscreen;proposedMonitor=config.monitor;pendingDisplay=false;
                    applyDisplay();SDL_GL_SetSwapInterval(config.vsync?1:0);discoverPacks();if(scene.active)scene.filter(false);ImGui::CloseCurrentPopup();}catch(const std::exception& failure){error=failure.what();}}
                ImGui::SameLine();if(ImGui::Button(lp::tr("Cancel")))ImGui::CloseCurrentPopup();ImGui::EndPopup();}
            if(ImGui::Button(lp::tr("Export shareable diagnostics"))){try{
                auto path=exportDiagnostics();
                error="Shareable diagnostics exported: "+path.string();
            }catch(const std::exception& failure){error=failure.what();}}
            if(ImGui::Button(lp::tr("Exit")))running=false;ImGui::End();}
            if(showDebugMenu&&config.testing.debugMenu){
                ImGui::Begin(lp::tr("---DEBUG MENU----"),&showDebugMenu,ImGuiWindowFlags_AlwaysAutoResize);
                ImGui::TextWrapped(lp::tr("Recovered SceneMG debugMenu: TITLE and SC_MAIN both route to scene 128 (the main screen). It contains no mission/cheat editor."));
                if(ImGui::Button(lp::tr("TITLE"),ImVec2(180,30))||ImGui::Button(lp::tr("SC_MAIN"),ImVec2(180,30))){disconnectOnline();scene.release();inputs.clear();showPanel=showDebugMenu=false;gameAudio.stop();musicState=-1;}
                ImGui::End();
            }
            if(showHelp){helpPanel.draw(campaignMenu,showHelp,texts,config,controllerGuid(gamepad),width,height,!showPanel&&!showHistory&&!showDebugMenu);if(!showHelp){inputs.clear();showPanel=helpPanel.returnToSettings;}}
            if(showHistory){historyPanel.draw(campaignMenu,showHistory,history,config,width,height,!showPanel&&!showHelp&&!showDebugMenu);if(!showHistory)inputs.clear();}
            bool editHistory=showHistory&&!showPanel&&!showHelp&&!showDebugMenu&&historyPanel.navigation.editing&&(smoke||(SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS));
            if(editHistory){if(!SDL_TextInputActive(window)&&!SDL_StartTextInput(window))throw std::runtime_error(SDL_GetError());}
            else if(historyTextInput)SDL_StopTextInput(window);historyTextInput=editHistory;
            if(online.active())for(const auto& message:online.drain())if(!transport.send(message)){online.close("Native transport send queue failed");connectionLost(online.error());break;}
            ImGui::Render();glViewport(0,0,width,height);ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());collectUiTextures();
            // Diagnostic-only capture: never read back ordinary gameplay frames.
            if(scene.active&&(scene.game.phase==lp::CampaignPhase::Success||(scene.game.coop&&scene.game.phase==lp::CampaignPhase::Failed)))++resultsFrames;else resultsFrames=0;
            auto captureFrame=capture;
            const bool automaticSplitCapture=!splitCheck.empty()&&!splitCapture&&splitViewFrames>=40&&splitDistinctViews&&drawsHud;
            if(automaticSplitCapture){captureFrame=data/"split-screen.bmp";splitCapture=true;}
            const bool automaticDuelCapture=localVersusLaunchCheck&&scene.active&&scene.game.duel.enabled&&scene.game.phase==lp::CampaignPhase::Success&&
                campaignMenu.duelResultStarted>=0&&ImGui::GetTime()-campaignMenu.duelResultStarted>=2.1&&localDuelCapture<localDuelLoads;
            if(automaticDuelCapture){
                captureFrame=data/("local-duel-results-"+std::to_string(++localDuelCapture)+(localDuelGuestCloses?"-guest-closes":"")+".bmp");
            }
            localDuelDetached|=localVersusLaunchCheck&&detachedDuelResult;
            const bool automaticPartnerCapture=networkSmoke&&!capturedPartnerHud&&scene.active&&scene.game.coop&&scene.partnerHudFrames>0;
            if(automaticPartnerCapture){captureFrame=data/"partner-hud.bmp";capturedPartnerHud=true;}
            const bool automaticCoopResultCapture=networkSmoke&&scene.active&&scene.game.coop&&!scene.game.duel.enabled&&resultsFrames>0&&
                (scene.game.coopDebrief?!capturedCoopDebrief:!capturedCoopScore);
            if(automaticCoopResultCapture){if(scene.game.coopDebrief){captureFrame=data/"coop-debrief.bmp";capturedCoopDebrief=true;}
                else {captureFrame=data/"coop-score.bmp";capturedCoopScore=true;}}
            bool automaticJumpCapture=false;
            bool automaticTorsoCapture=false;
            bool automaticMuzzleCapture=false;
            bool automaticCpuPoseCapture=false;
            bool automaticHumanPoseCapture=false;
            if(humanPoseCheck&&!capturedHumanPose&&scene.humanBackwardDraws>0){captureFrame=data/"human-pose.bmp";automaticHumanPoseCapture=capturedHumanPose=true;}
            if(trainingCheck&&!capturedCpuPose&&scene.active&&scene.game.phase==lp::CampaignPhase::Playing&&scene.presentedCpuPosePosition){
                auto position=*scene.presentedCpuPosePosition;position.y+=150;
                if(auto point=scene.screen(position,viewport);point&&point->x>=viewport.x&&point->x<viewport.x+viewport.width&&point->y>=viewport.y&&point->y<viewport.y+viewport.height){
                    captureFrame=data/"cpu-pose.bmp";automaticCpuPoseCapture=capturedCpuPose=true;}}
            if(captureMuzzle&&!capturedMuzzle&&scene.active&&scene.game.phase==lp::CampaignPhase::Playing&&scene.presentedMuzzlePosition){
                if(auto point=scene.screen(*scene.presentedMuzzlePosition,viewport);point&&point->x>=viewport.x&&point->x<viewport.x+viewport.width&&point->y>=viewport.y&&point->y<viewport.y+viewport.height){
                    captureFrame=data/"muzzle.bmp";automaticMuzzleCapture=capturedMuzzle=true;}}
            if(!replayInput.empty()&&!capture.empty()&&!capturedTorsoAim&&scene.active&&scene.game.phase==lp::CampaignPhase::Playing&&scene.aimedTorsoPosition){
                auto position=*scene.aimedTorsoPosition;position.y+=150;
                if(auto point=scene.screen(position,viewport);point&&point->x>=viewport.x&&point->x<viewport.x+viewport.width&&point->y>=viewport.y&&point->y<viewport.y+viewport.height){
                    captureFrame=data/"torso-aim.bmp";automaticTorsoCapture=capturedTorsoAim=true;}
            }
            if(!replayInput.empty()&&!capture.empty()&&!capturedSuitJump&&scene.active&&scene.game.phase==lp::CampaignPhase::Playing){
                for(const auto& enemy:scene.game.enemies)if(enemy.definition.type==22&&enemy.definition.enabled&&!enemy.dead&&enemy.action==909&&enemy.suit.jumpFrame>=10&&enemy.suit.jumpFrame<=13){
                    if(auto point=scene.screen(lp::enemyCenter(22,enemy.position),viewport);point&&point->x>=viewport.x&&point->x<viewport.x+viewport.width&&point->y>=viewport.y&&point->y<viewport.y+viewport.height){
                        captureFrame=data/"suit-jump.bmp";automaticJumpCapture=capturedSuitJump=true;break;}}
            }
            if(menuCheck&&!scene.active&&capturedMenuPages.insert(static_cast<int>(campaignMenu.navigation.page)).second)
                captureFrame=data/("menu-page-"+std::to_string(static_cast<int>(campaignMenu.navigation.page))+".bmp");
            if(menuCheck&&scene.active&&scene.game.phase==lp::CampaignPhase::Dialogue){
                auto count=campaignMenu.message.visible(ImGui::GetTime());const auto& full=campaignMenu.message.current();
                using RadioPhase=lp::DialoguePresentation::Phase;
                const auto phase=campaignMenu.message.phase(ImGui::GetTime());
                const char* stage=phase==RadioPhase::Alert?"alert":phase==RadioPhase::Opening?"opening":phase==RadioPhase::Closing?"closing":
                    count>=16?(count==full.size()?"full":"partial"):nullptr;
                if(stage&&capturedDialogueStages.insert(stage).second)captureFrame=data/(std::string("dialogue-")+stage+".bmp");
            }
            if(helpReaderCheck&&showHelp&&capturedHelpSections.insert(helpPanel.navigation.section).second)
                captureFrame=data/("help-topic-"+std::to_string(helpPanel.navigation.section)+".bmp");
            if(historyCheck&&showHistory){const auto& nav=historyPanel.navigation;auto rows=nav.filtered(history.at("records"));
                std::string view=rows.empty()?"empty":nav.details?(nav.detailPage?"detail-page":"details"):nav.mode?"filtered":nav.selection?"list-page":"list";
                if(capturedHistoryViews.insert(view).second)captureFrame=data/("history-"+view+".bmp");}
            bool automaticMenuCapture=menuCheck&&captureFrame!=capture;
            bool automaticHelpCapture=helpReaderCheck&&captureFrame!=capture;
            bool automaticHistoryCapture=historyCheck&&captureFrame!=capture;
            bool automaticDebriefCapture=!replayInput.empty()&&captureResults&&scene.active&&campaignMenu.results.debrief&&!capturedDebrief;
            if(automaticDebriefCapture)captureFrame=data/"mission-debrief.bmp";
            bool localPairCapture=!localPairCheck.empty()&&localPairConnectedFrames==3;
            if(!captureFrame.empty()&&(automaticSplitCapture||automaticDuelCapture||automaticCoopResultCapture||automaticPartnerCapture||automaticHumanPoseCapture||automaticCpuPoseCapture||automaticMuzzleCapture||automaticTorsoCapture||automaticJumpCapture||automaticMenuCapture||automaticHelpCapture||automaticHistoryCapture||automaticDebriefCapture||localPairCapture||(localPairCheck.empty()&&!captureResults&&totalFrames==(pauseCheck?25:reloadCheck?15:anchorCheck?30:60))||(captureResults&&resultsFrames==3))){
                std::vector<unsigned char> pixels(static_cast<size_t>(width)*height*4),flipped(pixels.size());
                glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
                for(int y=0;y<height;y++)std::copy_n(pixels.data()+static_cast<size_t>(height-1-y)*width*4,width*4,flipped.data()+static_cast<size_t>(y)*width*4);
                auto surface=SDL_CreateSurfaceFrom(width,height,SDL_PIXELFORMAT_RGBA32,flipped.data(),width*4);
                if(!surface||!SDL_SaveBMP(surface,captureFrame.string().c_str()))throw std::runtime_error(SDL_GetError());
                SDL_DestroySurface(surface);log<<"Diagnostic frame exported to "<<captureFrame.string()<<'\n';
                if(!replayInput.empty()&&captureResults&&resultsFrames==3)capturedReplayResults=true;
                if(automaticDebriefCapture)capturedDebrief=true;
                // Automatic actor captures must not consume the separately
                // requested result image later in the same diagnostic replay.
                if(!automaticHumanPoseCapture&&!automaticCpuPoseCapture&&!automaticMuzzleCapture&&!automaticTorsoCapture&&!automaticJumpCapture&&!automaticMenuCapture&&!automaticHelpCapture&&!automaticHistoryCapture)capture.clear();
            }
            diagnostics.beat("present");
            if(!SDL_GL_SwapWindow(window))throw std::runtime_error(SDL_GetError());
            if(smoke){auto glError=glGetError();if(glError!=GL_NO_ERROR)throw std::runtime_error("OpenGL render error "+std::to_string(glError));}
            ++presented;++totalFrames;
            if(replayContinued&&(!replayLaunchedMission||totalFrames>=replayTransitionFrame+2))running=false;
            if(reconnectCheck&&online.phase()==lp::SessionPhase::Disconnected&&scene.active&&!disconnectedReadOnlyState.is_null()&&lp::campaignState(scene.game)!=disconnectedReadOnlyState)
                throw std::runtime_error("Disconnected frame mutated the retained world");
            if(displayCheck&&displayVerified)running=false;
            if(profileTabsCheck&&profileTabStep==7)running=false;
            if(localPairRematch&&fs::exists(data/"network-verification.json")&&fs::exists(data.parent_path()/"Player2"/"network-verification.json"))running=false;
            auto presentedTime=Time::now();auto elapsed=std::chrono::duration<double>(presentedTime-rateStart).count();if(elapsed>=0.5){
                std::string connection=local.engaged()?(local.mode==lp::LocalSeats::Mode::Coop?"LOCAL CO-OP":"LOCAL POINTS DUEL"):
                    online.active()?std::string(onlineGameMode=="coop"?"CO-OP ":"VERSUS ")+(online.host()?"HOST":"JOIN"):"Offline";
                if(online.active()&&online.pingMilliseconds()>=0)connection+=" - "+std::to_string(static_cast<int>(online.pingMilliseconds()))+" ms";
                std::string title=productTitle+(scene.active?(scene.missionNumber==37?" - Arena":" - Mission "+lp::missionId(scene.missionNumber).key()):std::string{})+
                    " - "+std::to_string(static_cast<int>(presented/elapsed))+" FPS - "+std::to_string(static_cast<int>(activeTicks/elapsed))+" Hz - "+connection;
                SDL_SetWindowTitle(window,title.c_str());presented=0;ticks=0;activeTicks=0;rateStart=presentedTime;}
            if(smoke&&totalFrames>=(resizeCheck?240:120)&&std::chrono::duration<double>(now-sessionStart).count()>=smokeDuration)running=false;
            if(splitEnded)running=false;
            if(!onlineMenuCheck.empty()){
                if(!onlineMenuPlayed&&scene.active&&scene.game.duel.enabled&&online.phase()==lp::SessionPhase::Playing&&!local.engaged()&&scene.game.ticks>=45){
                    onlineMenuPlayed=true;
                    lp::writeJson(data/"online-menu-ready.json",{{"role",onlineMenuCheck},{"ticks",scene.game.ticks}});
                }
                if(onlineMenuPlayed&&fs::is_regular_file(data.parent_path()/(onlineMenuCheck=="host"?"Player2":"Player1")/"online-menu-ready.json"))
                    running=false;
            }
            if(localVersusLaunchCheck&&!scene.active&&online.offline()&&localDuelConfirm==(menuLocalVersusCheck?2:1))running=false;
            if(running&&config.fps){
                if(previousCap!=config.fps){presentationDeadline=Time::now();previousCap=config.fps;}
                presentationDeadline+=std::chrono::duration_cast<Time::duration>(std::chrono::duration<double>(1.0/config.fps));
                auto wait=std::chrono::duration_cast<std::chrono::nanoseconds>(presentationDeadline-Time::now()).count();
                if(wait>0)SDL_DelayPrecise(static_cast<Uint64>(wait));
                else if(wait < -1000000000LL/config.fps)presentationDeadline=Time::now();
            }
        }
        const auto sessionEnd=Time::now();
        if(!onlineMenuCheck.empty()){
            lp::writeJson(data/"online-menu-verification.json",{{"passed",onlineMenuPlayed},{"role",onlineMenuCheck},{"splitScreen",local.engaged()}});
            if(!onlineMenuPlayed)throw std::runtime_error("The native Online Play menu did not reach Points Duel");
        }
        if(!splitCheck.empty()){
            bool saved=true;
            if(splitCheck!="settings")for(int seat=0;seat<2;seat++){
                const auto history=lp::loadMatchHistory(localProfile(seat)/"match-history-v1.json");
                const auto& matches=history.at("records");
                const auto needed=splitCheck=="duel"?2u:1u;
                saved&=matches.size()==needed&&std::all_of(matches.begin(),matches.end(),[&](const auto& row){
                    return row.value("playStyle",std::string{})=="split-screen"&&row.value("localActor",-1)==seat;
                });
                if(splitCheck=="coop"){
                    auto path=localProfile(seat)/"campaign-coop-v1.json";
                    saved&=fs::is_regular_file(path)&&lp::readJson(path).at("missions").at("1-1").at("completed").get<bool>()&&
                        lp::loadCampaignProgress(localProfile(seat)).at("missions").at("1-2").at("unlocked").get<bool>();
                }
            }
            const bool isolated=online.offline()&&!privateLocalServer.owned()&&!server.owned()&&!localStartup.active();
            const bool passed=splitEnded&&isolated&&!config.fullscreen&&saved&&
                (splitCheck=="settings"||(splitDistinctViews&&splitCapture&&(splitCheck=="duel"?splitLoads==2:splitBriefing&&splitRevived)));
            lp::writeJson(data/"split-verification.json",{{"passed",passed},{"mode",splitCheck},{"views",splitViewFrames},
                {"distinctCameras",splitDistinctViews},{"briefing",splitBriefing},{"revival",splitRevived},{"loads",splitLoads},
                {"bothProfilesSaved",saved},{"networkInactive",isolated},{"windowed",!config.fullscreen},{"fillCoveredWindow",splitFilledViews}});
            if(!passed)throw std::runtime_error("Split-screen acceptance did not complete");
        }
        if(localVersusLaunchCheck){
            const bool passed=localVersusPlayed&&localDuelBattleMusic&&localDuelResultsMusic&&
                localDuelCapture==(menuLocalVersusCheck?2:1)&&
                (localDuelGuestCloses||(localDuelDetached&&localDuelConfirm==(menuLocalVersusCheck?2:1)&&online.offline()&&!scene.active));
            auto report=data/(localDuelGuestCloses?"local-duel-guest-closed-verification.json":"local-duel-launch-verification.json");
            lp::writeJson(report,{{"passed",passed},{"role",menuLocalVersusCheck?"host":"join"},{"windowedOnly",!config.fullscreen},
                {"resultsScreens",localDuelCapture},{"detachedResults",localDuelDetached},{"confirmed",localDuelConfirm},{"battleMusic",localDuelBattleMusic},{"resultsMusic",localDuelResultsMusic}});
            if(!passed)throw std::runtime_error("Local Points Duel did not complete the results/exit/relaunch fixture");
        }
        if(networkSmoke){
            if(persistenceCheck)config.save(data/"config.json");
            bool complete=scene.game.duel.enabled?scene.game.duel.winner>=-1:scene.game.missionCompleted;
            lp::Json report{{"complete",complete},{"mode",onlineGameMode},{"role",menuLocalCheck?"host":onlineMode},{"resultContinued",scene.game.phase==lp::CampaignPhase::Menu},{"kills",scene.game.kills},{"hostShots",scene.game.shots},
                {"guestShots",scene.game.coop?scene.game.actor(1).shots:0},{"partnerDraws",scene.partnerDraws},{"peerRttMs",online.pingMilliseconds()},
                {"sessionActive",online.active()},{"sessionError",online.error()},{"engineSha256",engineDigest},{"gameplaySha256",gameplayDigest},
                {"clockTicks",totalTicks},{"worldTicks",scene.game.ticks},{"frames",totalFrames},{"points",scene.game.duel.points},{"winner",scene.game.duel.winner},
                {"reconnectTest",reconnectCheck},{"reconnectVerified",reconnectVerified},{"controlledTcpInterruption",reconnectCut},
                {"disconnectedReadOnlyFrames",disconnectedReadOnlyFrames},{"disconnectedUiRequestsChecked",disconnectedUiRequestsChecked}};
            if(coopFailureCheck)report["failureFixture"]={{"revivedFullHealth300Teng",fixtureRevived},{"recoveryFinished",fixtureRecovered},
                {"oneDownContinued",fixtureSawGuestDown},{"bothDownFailed",fixtureSawFailure},{"sentPickupKey",fixturePickup},{"sentResultKey",fixtureResultKey},
                {"controlledDamage",true},{"windowed",!config.fullscreen}};
            if(versusRematchCheck)report["rematch"]={{"starts",versusStarts},{"matches",versusResults},
                {"hostMenuRematch",rematchSelected},{"guestMenuOk",rematchConfirmed},{"windowed",!config.fullscreen}};
            if(menuLocalGuest&&onlineGameMode=="coop")report["selectorMirror"]={{"area2",mirroredArea},{"mission1",mirroredMission},{"briefing",mirroredBriefing},{"guestToolsKey",guestToolsAttempt}};
            lp::writeJson(data/"network-verification.json",report);
            if(menuLocalGuest&&onlineGameMode=="coop"&&(!mirroredArea||!mirroredMission||!mirroredBriefing||!guestToolsAttempt))throw std::runtime_error("Guest did not render the mirrored selectors and briefing");
            if(menuLocalCheck&&(localMenuStep!=11||!capturedCoopScore||!capturedCoopDebrief||scene.game.personalKills!=0||scene.game.actor(1).personalKills!=scene.game.kills))
                throw std::runtime_error("Local menu, debrief or guest kill attribution did not complete");
            if(reconnectCheck&&(!reconnectVerified||!disconnectedUiRequestsChecked||disconnectedReadOnlyFrames<2))throw std::runtime_error("Two-client reconnect/read-only acceptance failed");
            if(coopFailureCheck&&(!fixtureRevived||!fixtureRecovered||!fixtureSawGuestDown||!fixtureSawFailure||
               (!online.host()&&!fixturePickup)||(online.host()&&!fixtureResultKey)||complete||scene.game.phase!=lp::CampaignPhase::Menu||scene.partnerDraws==0||config.fullscreen))
                throw std::runtime_error("Two-client co-op revive/failure fixture failed: "+online.error());
            if(versusRematchCheck&&(versusStarts.size()!=2||versusStarts[1]!=versusStarts[0]+1||versusResults.size()!=2||
                (online.host()?!rematchSelected:!rematchConfirmed)||config.fullscreen))
                throw std::runtime_error("Two-client Versus rematch did not complete through the result menu: "+online.error());
            if(!coopFailureCheck&&(!complete||scene.game.phase!=lp::CampaignPhase::Menu||(!scene.game.duel.enabled&&scene.game.kills!=4)||scene.game.shots!=0||scene.game.actor(1).shots==0||scene.partnerDraws==0||online.pingMilliseconds()<0))
                throw std::runtime_error("Two-client native guest-only combat fixture failed: "+online.error());
        }
        if(lobbyCheck){config.save(data/"config.json");lp::writeJson(data/"local-lobby-verification.json",{{"passed",lobbyFrames>=30},{"lobbyFrames",lobbyFrames},{"role",onlineMode},{"mode",onlineGameMode},{"windowedOnly",true},{"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))}});
            if(lobbyFrames<30)throw std::runtime_error("Owned local client did not sustain its authenticated lobby: "+online.error());}
        if(!localPairCheck.empty()){bool passed=localPairClicked&&localPairInputStage==3&&localPairConnectedFrames>=30;
            lp::Json clients=lp::Json::array();
            if(localPairGameplay)for(const auto& player:{"Player1","Player2"}){
                auto report=lp::readJson(data.parent_path()/player/"network-verification.json");
                passed=passed&&report.value("complete",false)&&report.value("resultContinued",false)&&report.value("mode",std::string{})==localPairCheck;
                clients.push_back(std::move(report));
            }
            lp::writeJson(data/"local-pair-verification.json",{{"passed",passed},{"mode",localPairCheck},{"realButtonClick",localPairClicked},{"inputEvents",localPairInputStage},{"twoPeerFrames",localPairConnectedFrames},{"windowedOnly",true},{"gameplayForced",false},{"gameplayTest",localPairGameplay},{"clients",clients},{"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))}});
            if(!passed)throw std::runtime_error("Local launcher button did not start both profiles: "+error);}
        local.leave();if(splitPad)SDL_DetachVirtualJoystick(splitPad);disconnectOnline();
        if(historyCheck){bool unchanged=!historyReadDigest.empty()&&historyReadDigest==lp::sha256(lp::readBinary(data/"match-history-v1.json"));
            bool passed=historyCheckStep==22&&!showHistory&&!scene.active&&historyPanel.renderedList&&historyPanel.renderedDetails&&historyPanel.renderedEmpty&&historyPanel.searched&&historyPanel.filteredMode&&historyPanel.pagedList&&historyPanel.pagedDetails&&unchanged;
            lp::writeJson(data/"history-verification.json",{{"passed",passed},{"inputSteps",historyCheckStep},{"views",capturedHistoryViews},{"historyUnchanged",unchanged},{"windowedOnly",true},{"widgetNavigation",false},{"keyboardRecoveryInControllerMode",true},{"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))}});
            if(!passed)throw std::runtime_error("Native history filtering/search/paging/Back acceptance failed");}
        if(helpReaderCheck){bool passed=helpReaderStep==8&&helpPanel.visited.size()==4&&!showHelp&&!scene.active&&helpPanel.renderedSections>0&&helpPanel.advancedPage;
            lp::writeJson(data/"help-verification.json",{{"passed",passed},{"sections",helpPanel.visited},{"pagesPerSection",helpPanel.pageCounts},{"advancedPage",helpPanel.advancedPage},{"inputSteps",helpReaderStep},{"windowedOnly",true},{"widgetNavigation",false},{"keyboardRecoveryInControllerMode",true},{"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))}});
            if(!passed)throw std::runtime_error("Native Help paging/category/Back acceptance failed");}
        if(profileTabsCheck){bool passed=profileTabStep==7&&profileTabClicks==4&&profileSaveClicks==2&&profile=="Player1";
            lp::writeJson(data/"profile-tabs-verification.json",{{"passed",passed},{"tabClicks",profileTabClicks},{"saveClicks",profileSaveClicks},{"windowedOnly",true},{"desktopPointerMoved",false},{"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))}});
            if(!passed)throw std::runtime_error("Profile tab/save/reload fixture did not complete");}
        if(serverPanelCheck){bool passed=serverPanelFrames>0&&serverPanelLocal&&serverPanelStopped;
            lp::writeJson(data/"server-panel-verification.json",{{"passed",passed},{"stopButtonClicked",serverPanelStopped},{"renderedStatusFrames",serverPanelFrames},{"loopbackOnly",serverPanelLocal},{"windowedOnly",true},{"internetTest",false},{"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))}});
            if(!passed)throw std::runtime_error("Local server status did not reach the rendered launcher");}
        if(menuCheck){auto saved=lp::Config::load(data/"config.json");bool passed=menuCheckStep==38&&checkedMenuPages.size()==9&&scene.active&&scene.missionNumber==1&&config.musicVolume==90&&menuMusicRoutes.contains(0)&&menuMusicRoutes.contains(6)&&menuSoundRoutes.contains(3)&&menuSoundRoutes.contains(5)&&
                saved.musicVolume==90&&saved.input.value("device",std::string{})=="controller"&&saved.input.value("controlScheme",std::string{})=="B"&&dialogueFrames>0&&
                capturedDialogueStages.contains("alert")&&capturedDialogueStages.contains("opening")&&capturedDialogueStages.contains("partial")&&
                capturedDialogueStages.contains("full")&&capturedDialogueStages.contains("closing")&&menuSoundRoutes.contains(23)&&menuRadioAcknowledged;
            lp::writeJson(data/"menu-verification.json",{{"passed",passed},{"pages",checkedMenuPages},{"inputSteps",menuCheckStep},{"startedMission",scene.missionNumber},{"musicVolume",config.musicVolume},
                {"multiplayerSelectedDraws",campaignMenu.multiplayerSelectedDraws},
                {"dialogueFrames",dialogueFrames},{"dialogueStages",capturedDialogueStages},{"radioAcknowledged",menuRadioAcknowledged},{"menuMusicRoutes",menuMusicRoutes},{"menuSoundRoutes",menuSoundRoutes},{"audioRoutingOnly",true},{"windowedOnly",true},{"widgetNavigation",false},{"drawingBackend","ImGui draw lists / OpenGL"},{"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))}});
            if(!passed)throw std::runtime_error("Native artwork menus failed actual input/start acceptance");}
        if(trainingCheck){
            bool passed=!trainingFinalState.is_null()&&scene.game.phase==lp::CampaignPhase::Menu&&scene.game.duel.enabled&&scene.game.duel.training&&
                scene.game.ticks==scene.game.duel.limitTicks&&scene.game.duel.cpu.releases>0&&scene.hudAtlasDraws>0&&!scene.game.missionCompleted;
            lp::writeJson(data/"training-verification.json",{{"passed",passed},{"ticks",scene.game.ticks},{"limitTicks",scene.game.duel.limitTicks},
                {"resultContinued",scene.game.phase==lp::CampaignPhase::Menu},{"cpuShots",scene.game.actor(1).shots},{"winner",scene.game.duel.winner},
                {"cpuGrenades",scene.game.duel.cpu.releases},{"cpuAction",scene.game.duel.cpu.action},{"cpuSourceClock",scene.game.duel.cpu.clock},
                {"cpuPoseDraws",scene.cpuPoseDraws},{"cpuSplitYawDraws",scene.cpuSplitYawDraws},{"capturedCpuPose",capturedCpuPose},
                {"points",scene.game.duel.points},{"deaths",scene.game.duel.deaths},{"cyclopsActions",trainingActions},{"world",trainingFinalState},
                {"forcedStateEdits",false},{"internetTest",false},{"windowedOnly",true},{"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))}});
            if(!passed)throw std::runtime_error("Ordinary offline CPU Training/result continuation failed");
            log<<"CPU Training: full timed duel, real CPU controls, rendered results and normal Confirm/menu continuation passed\n";
        }
        if(smoke&&!startMission&&!settingsCheck&&!networkSmoke&&config.height>=480){log<<"Campaign briefing available pixels="<<campaignMenu.briefingAvailable<<'\n';if(campaignMenu.briefingAvailable<60)throw std::runtime_error("Campaign menu hides the translated briefing");}
        if(!smoke&&!safeMode&&!launchedProfiles)saveSettings();
        if(audio)SDL_DestroyAudioStream(audio);haptics.stop(gamepad);if(gamepad)SDL_CloseGamepad(gamepad);gameAudio.close();
        if(smoke&&startMission&&!scene.active&&!replayContinued&&!trainingCheck&&!pauseCheck)throw std::runtime_error("Mission scene failed: "+error);
        if(pauseCheck)log<<"Windowed pause/resume, Freecam HUD toggle, frozen clock, and return to Title passed\n";
        if(sceneSmoke){double distance=std::hypot(scene.player.position.x-sceneStart.x,scene.player.position.z-sceneStart.z);
            log<<"Scene smoke movement="<<distance<<" units; position="<<scene.player.position.x<<","<<scene.player.position.y<<","<<scene.player.position.z<<'\n';
            if(distance<1)throw std::runtime_error("Mission scene walking smoke test did not move");}
        if(resizeCheck){if(!std::all_of(resizedStages.begin(),resizedStages.end(),[](bool passed){return passed;}))throw std::runtime_error("Live GPU reconfiguration did not render all four stages");
            log<<"Live GPU reconfiguration: resize, scale, MSAA, filtering, sharpening and portrait/landscape stages passed\n";}
        if(displayCheck&&!displayVerified)throw std::runtime_error("Display trial did not complete every rollback stage");
        if(fovCheck){if(!std::all_of(fovStages.begin(),fovStages.end(),[](bool value){return value;}))throw std::runtime_error("FOV check incomplete");
            auto report=lp::readJson(exportDiagnostics());if(report.at("events").empty()||report["gpu"].at("renderer")=="unavailable"||report["display"].at("fieldOfView")!=56)throw std::runtime_error("Application diagnostic export lost GPU/display/event evidence");
            log<<"FOV keys: Page Up/Down, 30/120 limits, two-degree steps and persisted default 56 passed; orientation="<<config.orientation<<'\n';}
        if(combatSmoke){bool passed=scene.game.missionCompleted&&scene.game.kills==4&&scene.spiderFreezeDraws>0&&scene.spiderTexturedDeathDraws>0&&scene.enemyHitFlashDraws>0&&
                (!captureMuzzle||(capturedMuzzle&&scene.muzzleDraws>0&&scene.muzzleAtlasErrors==0));
            lp::writeJson(data/"combat-verification.json",{{"passed",passed},{"mission",scene.game.missionKey},{"kills",scene.game.kills},{"shots",scene.game.shots},{"ticks",scene.game.ticks},
                {"frames",totalFrames},{"spiderFreezeDraws",scene.spiderFreezeDraws},{"spiderTexturedDeathDraws",scene.spiderTexturedDeathDraws},
                {"muzzleDraws",scene.muzzleDraws},{"muzzleAtlasErrors",scene.muzzleAtlasErrors},{"capturedMuzzle",capturedMuzzle},
                {"enemyHitFlashDraws",scene.enemyHitFlashDraws},
                {"spiderHitSplashDraws",scene.effectDraws[static_cast<int>(lp::EffectKind::AkridSplash)]},{"spiderDissolveDraws",scene.effectDraws[static_cast<int>(lp::EffectKind::AkridDissolve)]},
                {"spiderTiltDraws",scene.spiderTiltDraws},
                {"neutralAimDraws",scene.neutralAimDraws},{"redAimDraws",scene.redAimDraws},{"orientation",config.orientation},
                {"forcedStateEdits",false},{"ordinaryInputPilot",true},{"windowedOnly",true},{"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))}});
            if(!passed)throw std::runtime_error("Mission 1 GPU combat smoke test did not complete");}
        if(!replayInput.empty()){
            auto expectedSelection=lp::resultMenuSelection(lp::missionId(replayMission),true);
            int expectedDestination=lp::resultMenuDestination(lp::missionId(replayMission),true);
            auto expectedPage=expectedDestination==2?CampaignMenu::Page::Title:expectedDestination==1?CampaignMenu::Page::Areas:CampaignMenu::Page::Missions;
            bool destinationPassed=replayResultAction=="confirm"?(selectedChapter==expectedSelection.chapter&&campaignMenu.stage==expectedSelection.stage&&campaignMenu.navigation.page==expectedPage):
                (replayLaunchedMission==replayMission+(replayResultAction=="next"?1:0)&&scene.active&&!scene.game.missionCompleted&&scene.fogGeometryPasses>0&&replayCompletedHudDraws>0);
            bool passed=replayCompared&&replayContinued&&replayIndex==replayTape.size()&&destinationPassed&&(!replayKeyboard||resultKeyStage>=(replayResultAction=="confirm"?2:3));
            lp::writeJson(replayReport,{{"passed",passed},{"mission",replayResult.at("mission")},{"inputRows",replayTape.size()},{"inputsConsumed",replayIndex},
                {"fullSimulationStateMatches",replayCompared},{"resultContinued",replayContinued},{"menuSelection",{selectedChapter,campaignMenu.stage}},{"menuDestination",replayResultAction=="confirm"?expectedDestination:-1},
                {"resultAction",replayResultAction},{"keyboardResultInput",replayKeyboard},{"launchedMission",replayLaunchedMission},{"postResultGeometryPasses",replayLaunchedMission?scene.fogGeometryPasses:0},{"previousMissionHudDraws",replayCompletedHudDraws},
                {"presentationOnlyExclusions",{"mission.music","mission.events[].text"}},{"originalGameComparison",false},{"forcedStateEdits",false},
                {"queenTexturedDeathDraws",scene.queenTexturedDeathDraws},{"queenFreezeDraws",scene.queenFreezeDraws},{"queenDeadLifeDraws",scene.queenDeadLifeDraws},{"queenHiddenDeadLifeFrames",scene.queenHiddenDeadLifeFrames},
                {"wormTexturedDeathDraws",scene.wormTexturedDeathDraws},{"wormFreezeDraws",scene.wormFreezeDraws},
                {"newSuitJumpDraws",scene.newSuitJumpDraws},{"capturedSuitJump",capturedSuitJump},
                {"npcTorsoAiming",config.npcTorsoAiming},{"torsoAimDraws",scene.torsoAimDraws},{"capturedTorsoAim",capturedTorsoAim},
                {"capturedResults",capturedReplayResults},
                {"nativeStateVersion",lp::nativeStateVersion},{"gameplaySha256",lp::gameplayFingerprint(assets,manifest)},{"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))}});
            if(!passed)throw std::runtime_error("Rendered recorded-input replay timed out before result/menu continuation");
        }
        if(startupVehicleCheck){auto report=lp::readJson(data/"vehicle-startup-verification.json");
            if(scene.vehicleDraws<1)throw std::runtime_error("Authored startup vehicle never rendered");
            report["passed"]=true;report["vehicleDraws"]=scene.vehicleDraws;report["engineSha256"]=lp::sha256(lp::readBinary(lp::applicationExecutable()));
            lp::writeJson(data/"vehicle-startup-verification.json",report);log<<"Authored mounted startup rendered: "<<scene.game.missionKey<<'\n';}
        if(mission2Smoke||postBeaconArenaCheck){
            bool passed=mission2Smoke?scene.game.missionCompleted&&scene.game.activePosts()==3&&scene.postBeaconIndices.size()==3&&scene.postBeaconDraws>0&&scene.opposingBeaconDraws==0:
                scene.postBeaconIndices.size()==2&&scene.postBeaconDraws>scene.opposingBeaconDraws&&scene.opposingBeaconDraws>0&&
                scene.duelScoreDraws>0&&scene.duelTimerDraws>0&&scene.duelLocalPostDraws>0&&scene.duelRivalPostDraws>0&&
                scene.duelComboDraws>0&&scene.duelBonusDraws>0;
            lp::writeJson(data/"post-beacon-verification.json",{{"passed",passed},{"arena",postBeaconArenaCheck},
                {"beaconDraws",scene.postBeaconDraws},{"opposingBeaconDraws",scene.opposingBeaconDraws},{"postsDrawn",scene.postBeaconIndices.size()},
                {"scorePanelDraws",scene.duelScoreDraws},{"timerPanelDraws",scene.duelTimerDraws},
                {"comboDraws",scene.duelComboDraws},{"bonusDraws",scene.duelBonusDraws},
                {"localPostIconDraws",scene.duelLocalPostDraws},{"rivalPostIconDraws",scene.duelRivalPostDraws},{"orientation",config.orientation},
                {"forcedStateEdits",true},{"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))}});
            if(!passed)throw std::runtime_error("Data Post beacon GPU smoke test did not complete");
        }
        if(chapterSmoke&&!scene.game.missionCompleted)throw std::runtime_error("Chapter script GPU fixture did not complete");
        if(humanPoseCheck){bool passed=scene.humanDirectionalDraws>0&&scene.humanBackwardDraws>0&&capturedHumanPose&&humanPoseInputTicks>48;
            lp::writeJson(data/"human-pose-render-verification.json",{{"passed",passed},{"directionalDraws",scene.humanDirectionalDraws},{"backwardDraws",scene.humanBackwardDraws},
                {"captured",capturedHumanPose},{"inputTicks",humanPoseInputTicks},{"forcedStateEdits",false},{"originalGpuComparison",false},{"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))}});
            if(!passed)throw std::runtime_error("Human directional/backward render check failed; see human-pose-render-verification.json");}
        if(grenadeCheck){
            log<<"Grenade rendering: flight="<<scene.grenadeFlightDraws<<" blast="<<scene.grenadeBlastDraws
                <<" shots="<<scene.game.shotSequence<<" ammo="<<scene.game.grenades<<'\n';
            if(scene.game.grenades!=1||scene.game.grenadeTicks!=0||scene.game.shotSequence!=1||!scene.grenadeFlightDraws||!scene.grenadeBlastDraws)
                throw std::runtime_error("Grenade release or flight/blast rendering failed");
        }
        if(anchorCheck){if(!std::all_of(anchorStages.begin(),anchorStages.end(),[](bool value){return value;})||scene.anchorLineDraws==0){
                lp::writeJson(data/"anchor-render-verification.json",{{"passed",false},{"stages",anchorStages},{"cableDraws",scene.anchorLineDraws},{"inputSent",anchorFixturePressed},{"ticks",scene.game.ticks},{"grounded",scene.player.grounded},{"phase",static_cast<int>(scene.game.anchorPhase)}});
                throw std::runtime_error("Rendered anchor extension/return/recovery fixture failed; see anchor-render-verification.json");}
            log<<"Rendered anchor phases and textured cable passed: draws="<<scene.anchorLineDraws<<'\n';
            lp::writeJson(data/"anchor-render-verification.json",{{"passed",true},{"cableDraws",scene.anchorLineDraws},{"stages",anchorStages},
                {"trianglesPerCable",2},{"logicalAtlasRect",{240,240,243,243}},{"originalGameComparison",false},
                {"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))},{"nativeStateVersion",lp::nativeStateVersion}});}
        if(vehicleCheck&&(scene.game.mountedVehicle<0||scene.game.vehicles[scene.game.mountedVehicle].missiles!=std::array<int,2>{4,4}))throw std::runtime_error("Suit movement/fire runtime fixture failed");
        if(fogCheck){
            if(!scene.active||scene.fogGeometryPasses<1||scene.fogGeometryPasses!=scene.fogEffectPasses)throw std::runtime_error("Mission did not exercise both fog passes");
            auto report=lp::readJson(data/"fog-verification.json");report["geometryPasses"]=scene.fogGeometryPasses;report["effectPasses"]=scene.fogEffectPasses;
            report["spriteDraws"]=scene.spriteDraws;report["snowDraws"]=scene.snowDraws;lp::writeJson(data/"fog-verification.json",report);
        }
        if(scene.active){
            if(scene.mission.lens&&scene.showSnow&&scene.snowDraws==0)throw std::runtime_error("Original snowfall did not render");
            if(effectsCheck){
                for(int i=0;i<lp::effectKindCount;i++)if(scene.game.effects.emitted[i]==0||scene.effectDraws[i]==0)throw std::runtime_error("World effect fixture not emitted/drawn");
                if(scene.weaponMarkerDraws<1||scene.grenadeMarkerDraws<1)
                    throw std::runtime_error("Weapon and grenade pickup marker batches were not both submitted");
                if(scene.heatDropDraws<1||scene.heatCollectionDraws<1||scene.game.lastHeatPickupTick<0)
                    throw std::runtime_error("T-ENG drop and collection glow were not both submitted");
                if(scene.hudLifeTrailDraws<1||scene.hudHeatHighlightDraws<1)
                    throw std::runtime_error("LIFE subtraction and T-ENG highlight HUD artwork were not both submitted");
                log<<"Weapon submissions: charge mask="<<scene.energyChargeFrameMask<<", pulses="<<scene.energyPulseDraws
                    <<", release="<<scene.energyReleaseDraws<<", shots="<<scene.game.shots<<", remaining charge="<<scene.game.chargeTicks
                    <<", energy quads="<<scene.energyFlightDraws<<", plasma quads="<<scene.plasmaFlightDraws<<'\n';log.flush();
                if(scene.energyChargeFrameMask!=15||scene.energyPulseDraws<1||scene.energyReleaseDraws<1||scene.game.shots!=2||scene.game.chargeTicks!=0||
                    scene.energyFlightDraws<1||scene.plasmaFlightDraws<2||scene.plasmaFlightDraws%2)
                    throw std::runtime_error("Weapon input sequence did not submit original charge/release and both projectile forms");
                if(scene.enemyResources.contains(15)&&(scene.soldierFreezeDraws<1||scene.soldierTexturedDeathDraws<1))throw std::runtime_error("Soldier death did not submit textured and untextured body/weapon states");
                lp::writeJson(data/"effects-verification.json",{{"passed",true},{"emitted",scene.game.effects.emitted},{"draws",scene.effectDraws},
                    {"soldierTexturedDeathDraws",scene.soldierTexturedDeathDraws},{"soldierFreezeDraws",scene.soldierFreezeDraws},
                    {"effectKinds",lp::effectKindCount},{"forcedStateEdits",true},{"originalGameComparison",false},
                    {"energyChargeDraws",scene.energyChargeDraws},{"energyChargeFrameMask",scene.energyChargeFrameMask},
                    {"energyPulseDraws",scene.energyPulseDraws},{"energyReleaseDraws",scene.energyReleaseDraws},{"totalShots",scene.game.shots},
                    {"energyFlightDraws",scene.energyFlightDraws},{"plasmaFlightDraws",scene.plasmaFlightDraws},
                    {"weaponMarkerDraws",scene.weaponMarkerDraws},{"grenadeMarkerDraws",scene.grenadeMarkerDraws},
                    {"heatDropDraws",scene.heatDropDraws},{"heatCollectionDraws",scene.heatCollectionDraws},
                    {"hudLifeTrailDraws",scene.hudLifeTrailDraws},{"hudHeatHighlightDraws",scene.hudHeatHighlightDraws},
                    {"engineSha256",lp::sha256(lp::readBinary(lp::applicationExecutable()))},{"nativeStateVersion",lp::nativeStateVersion}});
            }
            log<<"Simulation clocks: activeTicks="<<scene.game.ticks<<" weaponTicks="<<scene.game.armClockTicks<<'\n';
            log<<"World effects: snowDraws="<<scene.snowDraws<<" spriteDraws="<<scene.spriteDraws<<" emitted=";
            for(int count:scene.game.effects.emitted)log<<count<<",";log<<'\n';
            log<<"Attached enemy-suit muzzle draws="<<scene.suitMuzzleDraws<<'\n';
            log<<"Source spider body-angle draws="<<scene.spiderTiltDraws<<'\n';
        }
        if(reloadCheck){
            if(movingReloadTicks<10||idleReloadTicks<5||scene.game.reloadTicks!=0||scene.game.magazine!=20)
                throw std::runtime_error("Moving/stationary reload regression failed");
            log<<"Split reload verified: movingTicks="<<movingReloadTicks<<" idleTicks="<<idleReloadTicks<<" magazine="<<scene.game.magazine<<'\n';
        }
        gameAudio.close();log<<"Audio mixedFrames="<<gameAudio.mixedFrames()<<" completedEffects="<<gameAudio.completedEffects()<<" loops="<<gameAudio.loops()<<'\n';
        if(coopSmoke){log<<"Co-op combat: hostShots="<<scene.game.shots<<" guestShots="<<scene.game.actor(1).shots<<" kills="<<scene.game.kills<<" complete="<<scene.game.missionCompleted<<" partnerDraws="<<scene.partnerDraws<<'\n';
            if(!scene.game.missionCompleted||scene.game.shots!=0||scene.game.actor(1).shots==0||scene.partnerDraws==0)throw std::runtime_error("Guest-only rendered campaign combat did not complete");}
        if(reviveCheck){log<<"Co-op revive: health="<<scene.game.actor(1).health<<" recoveryTicks="<<scene.game.actor(1).recoverTicks<<" kneelTicks="<<scene.game.reviveTicks<<" partnerDraws="<<scene.partnerDraws<<'\n';
            if(scene.game.actor(1).health!=lp::PlayerState::maximumHealth||scene.game.actor(1).recoverTicks||scene.game.reviveTicks||scene.partnerDraws==0)throw std::runtime_error("Rendered revival did not finish both body states");}
        if(audioSmoke&&(gameAudio.mixedFrames()<48000||gameAudio.completedEffects()==0))throw std::runtime_error("Audio mixer smoke test did not advance");
        if(audioSmoke&&smokeDuration>=35&&gameAudio.loops()==0)throw std::runtime_error("Music did not loop during audio smoke test");
        if(scene.active){log<<"HUD atlas quads="<<scene.hudAtlasDraws<<" gameplayHudFrames="<<gameplayHudFrames<<" dialogueFrames="<<dialogueFrames<<'\n';if(smoke&&gameplayHudFrames>0&&scene.hudAtlasDraws==0)throw std::runtime_error("Recovered HUD atlas was not drawn");}
        scene.release();campaignMenu.release();collectUiTextures();renderTarget.release();model.release();if(texture)glDeleteTextures(1,&texture);deleteProgram(p);
        ImGui_ImplOpenGL3_Shutdown();ImGui_ImplSDL3_Shutdown();ImGui::DestroyContext();
        double seconds=std::chrono::duration<double>(sessionEnd-sessionStart).count();
        log<<"frames="<<totalFrames<<" ticks="<<totalTicks<<" seconds="<<seconds
            <<" measuredFPS="<<totalFrames/seconds<<" simulationHz="<<totalActiveTicks/seconds<<" clockHz="<<totalTicks/seconds<<'\n';
        log<<"SESSION END\n";SDL_GL_DestroyContext(context);SDL_DestroyWindow(window);SDL_Quit();return 0;
    }catch(const std::exception& error){
        std::cerr<<error.what()<<'\n';
        if(!diagnostic.empty()){std::ofstream log(diagnostic,std::ios::app);log<<"FATAL: "<<error.what()<<'\n';}
        if(!automated)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Lost Planet SH Windows",error.what(),window);
        if(context)SDL_GL_DestroyContext(context);if(window)SDL_DestroyWindow(window);SDL_Quit();return 1;
    }
}
