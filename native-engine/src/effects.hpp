#pragma once
#include "mission.hpp"

namespace lp {
// GameMain.LoadEffData (pure/alpha) vs LoadAddEffData (additive banks).
// Equal UVs in different banks are unrelated artwork: pure (128,128) is heat.
inline constexpr std::array<const char*,3> effectAtlasKeys{
    "effect.jar!/efｆect1.bmp","effect.jar!/efｆect2.bmp","effect.jar!/efｆect3.bmp"};
enum class EffectKind { SnowStep, SnowImpact, RockImpact, Explosion, HeatPickup, EnemyHitFlash,MachineMuzzle,MissileMuzzle,PlasmaMuzzle,EnergyMuzzle,SnowBurst,MiddleExplosion,FireFlash,AkridSplash,AkridDissolve,ChargedExplosion };
inline constexpr int effectKindCount=static_cast<int>(EffectKind::ChargedExplosion)+1;
inline EffectKind muzzleEffect(int weapon){return weapon==0?EffectKind::MachineMuzzle:weapon==1?EffectKind::MissileMuzzle:weapon==2?EffectKind::EnergyMuzzle:EffectKind::PlasmaMuzzle;}
inline bool isMuzzle(EffectKind kind){return kind>=EffectKind::MachineMuzzle&&kind<=EffectKind::EnergyMuzzle;}
enum class SpriteBlend { Half, Add, HalfAdd };
struct SpriteSpec {
    int atlas{},u{},v{},width{},height{};
    double left{},right{},bottom{},top{};
    SpriteBlend blend{SpriteBlend::Add};
};
// Atlas rectangles/world sizes recovered from Mgr3d.DrawPurePrim/DrawAddEffect.
SpriteSpec effectSprite(EffectKind kind,double age);
inline constexpr int energyChargeCycleTicks=12;
inline constexpr int energyChargeLimitTicks=300;
// Three native ticks per source animation sample.
inline int energyChargeValue(int ticks){return (ticks+2)/3;}
SpriteSpec energyMuzzleSprite(int frame,int value);
// DriveHeats emits additive type 22 at the current drop position, using HeatScl[0].
inline constexpr SpriteSpec heatDropGlow{2,0,128,128,64,-50,50,0,50,SpriteBlend::Add};
struct HeatCollectionVisual {Vec3 position;SpriteSpec sprite;};
std::optional<HeatCollectionVisual> heatCollectionGlow(Vec3 playerRoot,double cameraYaw,int tick,int collectedTick);
SpriteSpec weaponPickupSprite(int type);
inline constexpr int weaponMarkerQuadCount=6;
using WeaponMarkerQuads=std::array<std::array<Vec3,4>,weaponMarkerQuadCount>;
WeaponMarkerQuads weaponPickupMarker(Vec3 origin,double ticks);
inline constexpr SpriteSpec weaponMarkerSprite{0,149,142,1,1,0,0,0,0,SpriteBlend::Half};
struct GrenadeVisual {Vec3 position;SpriteSpec sprite;};
GrenadeVisual grenadeVisual(Vec3 position,Vec3 viewer,int flightTicks);
struct ProjectileVisual {
    SpriteSpec sprite;
    std::array<std::array<Vec3,4>,2> quads;
    int count{};
};
std::optional<ProjectileVisual> projectileVisual(int weapon,int charge,Vec3 position,Vec3 velocity,std::optional<Vec3> plasmaMuzzle={});
struct VisualEffect {
    EffectKind kind{};Vec3 previous{},position{},velocity{};
    double age{},previousAge{};bool settled{};
    int footActor{-1}; // Player-owned flash; other emitters stay at their supplied point.
};
class Effects {
public:
    std::vector<VisualEffect> active;
    std::array<int,effectKindCount> emitted{};
    bool spawn(EffectKind kind,Vec3 position,double yaw=0);
    bool flashFoot(EffectKind kind,Vec3 position,int actor);
    void tick(const CollisionWorld& world);
    void tickMuzzles();
};
}
