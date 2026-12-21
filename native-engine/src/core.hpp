#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <map>
#include <limits>
#include <algorithm>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace lp {
inline constexpr std::array<int,7> presentationRates{10,20,30,60,120,144,0};
inline bool validPresentationRate(int rate){for(int option:presentationRates)if(rate==option)return true;return false;}
using Json = nlohmann::json;
constexpr double tickSeconds = 1.0 / 30.0;
struct Vec3 { double x{}, y{}, z{}; };
Vec3 interpolate(Vec3 previous, Vec3 current, double alpha);
double interpolateAngle(double previous,double current,double alpha);
// GameMain.PointDistance's original scratch-vector quirk; NOT general XZ range.
double originalDecisionDistance(Vec3 first,Vec3 second);
// Mgr3d.getDistance2D/getLength2D: both X and Z, unlike PointDistance above.
double originalPlanarDistance(Vec3 first,Vec3 second);
std::int32_t javaAdd(std::int32_t a, std::int32_t b);

class Clock {
    double accumulator_{};
public:
    // Keep elapsed simulation time; a slow renderer cannot silently discard ticks.
    int advance(double elapsed,int maximumSteps=std::numeric_limits<int>::max());
    double alpha() const { return std::clamp(accumulator_ / tickSeconds,0.,1.); }
};
struct ButtonFrame { std::uint32_t held{}, pressed{}, released{}; };
class InputQueue {
    std::uint32_t held_{}, released_{};
    std::array<unsigned, 32> pending_{};
public:
    void submit(std::uint32_t held);
    ButtonFrame consume();
    void clear();
};

struct Player {
    Vec3 position{}, previous{};
    int health{1000}, maxHealth{1000}, teng{1000};
    bool down{};
    void damage(int amount);
    bool revive(Player& partner, bool pickupPressed, double range);
};
struct Enemy { std::uint64_t instance{}; int health{}, reward{}; bool dead{}; };
struct Hit { std::uint64_t sequence{}, instance{}; int damage{}; };
class Authority {
    std::uint64_t lastHit_{};
public:
    std::map<std::uint64_t, Enemy> enemies;
    int kills{}, score{};
    bool apply(const Hit& hit);
};

struct TestingOptions {
    bool invincible{},unlimitedHeat{},unlimitedAmmo{},debugMenu{};
    std::array<int,36> availability,ranks;
    TestingOptions(){availability.fill(-1);ranks.fill(-1);}
    bool assisted()const{return invincible||unlimitedHeat||unlimitedAmmo;}
};
struct Config {
    int schema{3}, width{854}, height{480}, fps{60}, renderScale{1}, msaa{4},sharpenStrength{20},monitor{};
    float fieldOfView{56},refreshRate{};bool fullscreen{};
    bool vsync{true};
    bool npcTorsoAiming{true};
    int musicVolume{100},effectsVolume{100};bool muteAudio{};
    std::string textureFilter{"nearest"},hudFilter{"nearest"};
    std::string orientation{"landscape-left"};
    std::string splitLayout{"auto"};
    bool splitFill{};
    std::string playerId;
    TestingOptions testing;
    Json input=Json::object();
    std::string onlineAddress{"127.0.0.1:27020"};bool onlineUpnp{true},onlineLocalOnly{},friendlyFire{};
    std::vector<std::string> texturePacks;
    static Config load(const std::filesystem::path& path);
    static Config reset(const std::filesystem::path& path);
    void save(const std::filesystem::path& path,const Config* confirmedDisplay=nullptr) const;
    void restoreDisplayMode(const Config& previous);
    void applyOriginalPhonePreset();
};
Json readJson(const std::filesystem::path& path);
void writeJson(const std::filesystem::path& path, const Json& json);
struct Rect { int x{}, y{}, width{}, height{}; };
Rect letterbox(int outputWidth, int outputHeight, bool portrait);
}
