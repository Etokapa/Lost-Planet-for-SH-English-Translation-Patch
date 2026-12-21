#include "core.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace lp {
Vec3 interpolate(Vec3 a, Vec3 b, double t) {
    return {a.x+(b.x-a.x)*t, a.y+(b.y-a.y)*t, a.z+(b.z-a.z)*t};
}
double interpolateAngle(double previous,double current,double alpha){
    return previous+alpha*std::remainder(current-previous,2*3.141592653589793);
}
double originalDecisionDistance(Vec3 first,Vec3 second){
    // Verified by executing the untouched original JAR: SubVector2D writes X/Y
    // but getLength2D reads X/Z. Point.Z stays zero. Preserve float arithmetic
    // and Java's saturating float-to-int conversion before the square root.
    float dx=static_cast<float>(first.x)-static_cast<float>(second.x),square=dx*dx;
    int value=std::isnan(square)?0:square>=static_cast<float>(std::numeric_limits<int>::max())?std::numeric_limits<int>::max():static_cast<int>(square);
    return static_cast<float>(std::sqrt(static_cast<double>(value)));
}
double originalPlanarDistance(Vec3 first,Vec3 second){
    float x=static_cast<float>(first.x)-static_cast<float>(second.x),z=static_cast<float>(first.z)-static_cast<float>(second.z),square=x*x+z*z;
    int value=std::isnan(square)?0:square>=static_cast<float>(std::numeric_limits<int>::max())?std::numeric_limits<int>::max():static_cast<int>(square);
    return static_cast<float>(std::sqrt(static_cast<double>(value)));
}
std::int32_t javaAdd(std::int32_t a, std::int32_t b) {
    return std::bit_cast<std::int32_t>(std::bit_cast<std::uint32_t>(a) + std::bit_cast<std::uint32_t>(b));
}
int Clock::advance(double elapsed,int maximumSteps) {
    if (!std::isfinite(elapsed) || elapsed < 0||maximumSteps<1||!std::isfinite(accumulator_+elapsed)) throw std::invalid_argument("invalid clock delta/step budget");
    accumulator_ += elapsed;
    int ticks = static_cast<int>(std::min(static_cast<double>(maximumSteps),std::floor((accumulator_ + 1e-10) / tickSeconds)));
    accumulator_ = std::max(0.0, accumulator_ - ticks * tickSeconds);
    return ticks;
}
void InputQueue::submit(std::uint32_t held) {
    auto rising = held & ~held_;
    for (unsigned i=0; i<32; ++i) if (rising & (1u << i)) ++pending_[i];
    released_ |= held_ & ~held;
    held_ = held;
}
ButtonFrame InputQueue::consume() {
    std::uint32_t pressed{};
    for (unsigned i=0; i<32; ++i) if (pending_[i]) { --pending_[i]; pressed |= 1u << i; }
    ButtonFrame frame{held_ | pressed, pressed, released_};
    released_=0;
    return frame;
}
void InputQueue::clear() { pending_.fill(0); released_=held_; held_=0; }
void Player::damage(int amount) {
    if (!down && amount>0) { health=std::max(0,health-amount); down=health==0; }
}
bool Player::revive(Player& partner, bool pressed, double range) {
    auto dx=position.x-partner.position.x, dy=position.y-partner.position.y, dz=position.z-partner.position.z;
    if (down || !partner.down || !pressed || dx*dx+dy*dy+dz*dz > range*range) return false;
    partner.health=partner.maxHealth; partner.teng=300; partner.down=false; return true;
}
bool Authority::apply(const Hit& hit) {
    if (hit.sequence<=lastHit_ || hit.damage<=0) return false;
    lastHit_=hit.sequence;
    auto target=enemies.find(hit.instance);
    if (target==enemies.end() || target->second.dead) return false;
    auto& enemy=target->second;
    enemy.health=std::max(0,enemy.health-hit.damage);
    if (!enemy.health) { enemy.dead=true; ++kills; score+=enemy.reward; }
    return true;
}
Json readJson(const std::filesystem::path& path) {
    std::ifstream file(path); if (!file) throw std::runtime_error("Cannot open "+path.string());
    return Json::parse(file);
}
void writeJson(const std::filesystem::path& path, const Json& json) {
    std::filesystem::create_directories(path.parent_path());
    auto temporary=path; temporary += ".tmp";
    { std::ofstream file(temporary); file << json.dump(2); if(!file) throw std::runtime_error("Cannot save settings"); }
#ifdef _WIN32
    if(!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Atomic settings replacement failed");
#else
    std::filesystem::rename(temporary,path);
#endif
}
Config Config::load(const std::filesystem::path& path) {
    Config config;
    if(!std::filesystem::exists(path)) return config;
    auto j=readJson(path); auto d=j.value("display",Json::object());
    if(j.value("windowsSchemaVersion",1)>config.schema)throw std::runtime_error("Unsupported future Windows configuration; original preserved");
    config.width=std::max(1,d.value("width",854)); config.height=std::max(1,d.value("height",480));
    config.fps=d.value("fps",60); if(!validPresentationRate(config.fps))config.fps=60;
    config.vsync=d.value("vsync",true); config.orientation=d.value("orientation",std::string("landscape-left"));
    config.splitLayout=d.value("splitLayout",std::string("auto"));
    if(config.splitLayout!="side-by-side"&&config.splitLayout!="top-and-bottom")config.splitLayout="auto";
    config.splitFill=d.value("splitFill",false);
    config.npcTorsoAiming=d.value("npcTorsoAiming",true);
    config.renderScale=std::clamp(d.value("renderScale",1),1,4); config.msaa=d.value("msaa",4);
    if(config.msaa!=0&&config.msaa!=2&&config.msaa!=4&&config.msaa!=8)config.msaa=4;
    config.fieldOfView=std::clamp(d.value("fieldOfView",56.f),30.f,120.f);
    if(!std::isfinite(config.fieldOfView))config.fieldOfView=56;
    config.sharpenStrength=std::clamp(d.value("sharpenStrength",20),0,100);
    config.textureFilter=d.value("textureFilter",std::string("nearest"));if(config.textureFilter!="bilinear")config.textureFilter="nearest";
    config.hudFilter=d.value("hudFilter",std::string("nearest"));if(config.hudFilter!="linear")config.hudFilter="nearest";
    config.fullscreen=d.value("fullscreen",false);config.monitor=std::max(0,d.value("monitor",0));
    config.refreshRate=d.value("refreshRate",0.f);if(!std::isfinite(config.refreshRate)||config.refreshRate<0||config.refreshRate>1000)config.refreshRate=0;
    if(config.orientation!="portrait"&&config.orientation!="landscape-left"&&config.orientation!="landscape-right")config.orientation="landscape-left";
    auto testing=j.value("windowsTesting",Json::object());
    config.testing.debugMenu=testing.value("debugMenu",false);
    auto audio=j.value("windowsAudio",Json::object());config.musicVolume=std::clamp(audio.value("musicVolume",100),0,100);config.effectsVolume=std::clamp(audio.value("effectsVolume",100),0,100);config.muteAudio=audio.value("muted",false);
    config.testing.invincible=testing.value("invincible",false);config.testing.unlimitedHeat=testing.value("unlimitedHeat",false);config.testing.unlimitedAmmo=testing.value("unlimitedAmmo",false);
    for(auto key:{"availability","ranks"})if(testing.contains(key)&&testing[key].is_array()){
        auto& target=std::string(key)=="availability"?config.testing.availability:config.testing.ranks;
        for(size_t i=0;i<std::min(target.size(),testing[key].size());i++)if(testing[key][i].is_number_integer())target[i]=std::clamp(testing[key][i].get<int>(),-1,std::string(key)=="availability"?1:4);
    }
    config.input=j.value("windowsInput",Json::object());if(!config.input.is_object())config.input=Json::object();
    auto online=j.value("windowsOnline",Json::object());
    config.onlineAddress=online.value("address",std::string("127.0.0.1:27020"));
    if(config.onlineAddress.empty()||config.onlineAddress.size()>127||config.onlineAddress.find_first_of("\r\n\t ")!=std::string::npos)config.onlineAddress="127.0.0.1:27020";
    config.onlineUpnp=online.value("upnp",true);config.onlineLocalOnly=online.value("localOnly",false);config.friendlyFire=online.value("friendlyFire",false);
    auto mods=j.value("mods",Json::object());if(mods.contains("enabledTexturePacks")&&mods["enabledTexturePacks"].is_array())for(const auto& id:mods["enabledTexturePacks"])if(id.is_string())config.texturePacks.push_back(id.get<std::string>());
    config.playerId=j.value("playerId",std::string{}); return config;
}
void Config::applyOriginalPhonePreset(){
    const bool portrait=orientation=="portrait";
    width=portrait?480:854;height=portrait?854:480;fullscreen=false;
    renderScale=1;msaa=0;sharpenStrength=0;fieldOfView=56;
    textureFilter=hudFilter="nearest";texturePacks.clear();
    splitFill=false;fps=30;
}
void Config::restoreDisplayMode(const Config& previous){
    width=previous.width;height=previous.height;fullscreen=previous.fullscreen;
    monitor=previous.monitor;refreshRate=previous.refreshRate;
}
void Config::save(const std::filesystem::path& path,const Config* confirmedDisplay) const {
    if(confirmedDisplay){auto effective=*this;effective.restoreDisplayMode(*confirmedDisplay);effective.save(path);return;}
    auto state=std::filesystem::exists(path)?readJson(path):Json::object();
    if(state.value("windowsSchemaVersion",1)>schema)throw std::runtime_error("Cannot overwrite a future Windows configuration; reset explicitly to start over");
    state["windowsSchemaVersion"]=schema;state["playerId"]=playerId;
    state["windowsInput"]=input;
    state["windowsOnline"]["address"]=onlineAddress;state["windowsOnline"]["upnp"]=onlineUpnp;state["windowsOnline"]["localOnly"]=onlineLocalOnly;state["windowsOnline"]["friendlyFire"]=friendlyFire;
    state["windowsAudio"]["musicVolume"]=musicVolume;state["windowsAudio"]["effectsVolume"]=effectsVolume;state["windowsAudio"]["muted"]=muteAudio;
    state["mods"]["enabledTexturePacks"]=texturePacks;
    auto& testingState=state["windowsTesting"];testingState["invincible"]=testing.invincible;testingState["unlimitedHeat"]=testing.unlimitedHeat;testingState["unlimitedAmmo"]=testing.unlimitedAmmo;
    testingState["availability"]=testing.availability;testingState["ranks"]=testing.ranks;
    testingState["debugMenu"]=testing.debugMenu;
    auto& display=state["display"];display["width"]=width;display["height"]=height;
    display["fps"]=fps;display["vsync"]=vsync;display["orientation"]=orientation;
    display["splitLayout"]=splitLayout;
    display["splitFill"]=splitFill;
    display["npcTorsoAiming"]=npcTorsoAiming;
    display["renderScale"]=renderScale;display["msaa"]=msaa;
    display["fieldOfView"]=fieldOfView;display["sharpenStrength"]=sharpenStrength;
    display["textureFilter"]=textureFilter;display["hudFilter"]=hudFilter;display["fullscreen"]=fullscreen;display["monitor"]=monitor;display["refreshRate"]=refreshRate;writeJson(path,state);
}
Config Config::reset(const std::filesystem::path& path){
    Config config;bool exists=std::filesystem::exists(path);
    if(exists)try{config.playerId=readJson(path).value("playerId",std::string{});}catch(const std::exception&){}
    auto backup=path;int suffix=0;do{backup=path;backup+=".backup-"+std::to_string(++suffix);}while(std::filesystem::exists(backup)||std::filesystem::exists(backup.string()+".pending"));
    if(exists)std::filesystem::copy_file(path,backup);
    auto pending=backup;pending+=".pending";config.save(pending);
#ifdef _WIN32
    if(!MoveFileExW(pending.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot apply reset; previous settings and backup preserved");
#else
    std::filesystem::rename(pending,path);
#endif
    return config;
}
Rect letterbox(int w,int h,bool portrait) {
    double aspect=portrait ? 240.0/427.0 : 427.0/240.0;
    int rw=w, rh=static_cast<int>(w/aspect);
    if(rh>h) { rh=h; rw=static_cast<int>(h*aspect); }
    return {(w-rw)/2,(h-rh)/2,rw,rh};
}
}
