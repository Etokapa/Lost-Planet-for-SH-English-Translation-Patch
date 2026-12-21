#include "effects.hpp"
#include "anchor_math.hpp"
#include "source_game_angles.hpp"
#include <algorithm>
#include <cmath>

namespace lp {
std::optional<HeatCollectionVisual> heatCollectionGlow(Vec3 playerRoot,double cameraYaw,int tick,int collectedTick){
    if(collectedTick<0||collectedTick>tick)return {};
    int frame=std::max(0,tick-1)/3,collectionFrame=std::max(0,collectedTick-1)/3;
    if(frame-collectionFrame>=3)return {};
    // EntryCommon slot 67 follows the player, 50 source units toward camera.
    auto offset=sourceYawOffset({0,0,-50},cameraYaw);
    return HeatCollectionVisual{{playerRoot.x+offset.x,playerRoot.y,playerRoot.z+offset.z},
        effectSprite(EffectKind::HeatPickup,(frame%3)*.1)};
}
SpriteSpec weaponPickupSprite(int type){
    switch(type){
    case 0:return {0,205,130,39,13,-64,64,-16,16,SpriteBlend::Half};
    case 1:return {0,137,160,47,16,-64,64,-16,16,SpriteBlend::Half};
    case 2:return {0,139,176,42,16,-64,64,-16,16,SpriteBlend::Half};
    case 3:return {0,202,145,44,14,-64,64,-16,16,SpriteBlend::Half};
    case 4:return {0,193,161,28,31,-25,25,-25,25,SpriteBlend::Half};
    default:throw std::runtime_error("Invalid pickup sprite type");
    }
}
WeaponMarkerQuads weaponPickupMarker(Vec3 origin,double ticks){
    // EntryPlaceWeapons / DrawPurePrim type 12. The six strips share one
    // pure-atlas texel and rotate at 3 degrees per original 100-ms update.
    // At 30 Hz this is one degree per tick, interpolated for presentation.
    constexpr double rad=3.141592653589793/180;
    double yaw=std::fmod(ticks,360.)*rad,co=std::cos(yaw),si=std::sin(yaw);
    auto point=[&](double x,double y){return Vec3{origin.x+co*x,origin.y+y,origin.z+si*x};};
    constexpr int edges[weaponMarkerQuadCount][4]{
        {-92,-10,27,38},{-92,-10,-38,-27},{-92,-83,-38,38},
        {83,92,-38,38},{10,92,27,38},{10,92,-38,-27}};
    WeaponMarkerQuads result{};
    for(int i=0;i<weaponMarkerQuadCount;i++){
        auto [left,right,bottom,top]=edges[i];
        result[i]={point(left,top),point(left,bottom),point(right,bottom),point(right,top)};
    }
    return result;
}
GrenadeVisual grenadeVisual(Vec3 position,Vec3 viewer,int flightTicks){
    // EntryCommon uses the same authored rectangle as the pickup in flight,
    // at the actual projectile position (no extra Y offset).
    if(flightTicks<=48)return {position,weaponPickupSprite(4)};
    // Bomb proximity uses planar distance and is strictly less than 800.
    // Only the billboard moves; the damage origin stays at the grenade.
    float x=static_cast<float>(viewer.x)-static_cast<float>(position.x);
    float z=static_cast<float>(viewer.z)-static_cast<float>(position.z);
    // The source casts the float squared length to int before sqrt. For
    // this integer threshold the comparison reduces to squared < 800^2.
    if(x*x+z*z<640000.f)position=viewer;
    int frame=std::clamp((flightTicks-49)/3,0,3);
    // EntryCommon type 10 / DrawAddEffect2: same atlas row as missile
    // explosions, but the quad is raised 350 units relative to its origin.
    return {position,{2,64*frame,0,64,64,-600,600,-250,1150}};
}
std::optional<ProjectileVisual> projectileVisual(int weapon,int charge,Vec3 position,Vec3 velocity,std::optional<Vec3> plasmaMuzzle){
    // EntryCommon disables the machine (bullet type 0) and missile (type 2).
    if(weapon!=2&&weapon!=3)return {};
    int trail=200;
    if(weapon==3&&plasmaMuzzle){
        double speed=std::hypot(velocity.x,velocity.y,velocity.z);
        if(speed>0){
            const Vec3 m=*plasmaMuzzle,d{velocity.x/speed,velocity.y/speed,velocity.z/speed};
            double ahead=(position.x-m.x)*d.x+(position.y-m.y)*d.y+(position.z-m.z)*d.z;
            if(ahead<400){
                double length=std::max(20.,ahead);
                Vec3 attached{m.x+d.x*length,m.y+d.y*length,m.z+d.z*length};
                position=interpolate(attached,position,std::clamp((ahead-200)/200,0.,1.));
                trail=static_cast<int>(std::min(200.,length));
            }
        }
    }
    // AddBullet samples the original Atan2 variants before motion begins.
    // The desktop shot already retains its constant direction, in reflected Z.
    constexpr double radians=3.141592653589793/180;
    double yaw=static_cast<int>(sourceGameBearing({},velocity))*radians;
    double pitch=-static_cast<int>(sourceGameDamageBearing({},{velocity.y,0,-std::hypot(velocity.x,velocity.z)}))*radians;
    auto heading=sourceAnchorDirection(yaw,0),elevation=sourceAnchorDirection(0,pitch);
    auto fixed=[](double n){return static_cast<int>(std::floor(n*4096+.5));};
    int s=fixed(heading.x),c=fixed(-heading.z),sp=fixed(elevation.y),cp=fixed(-elevation.z);
    auto dot=[](int n){return (n+2048)>>12;};
    auto point=[&](int x,int y,int z){
        return Vec3{position.x+dot(c*x+dot(-s*sp)*y+dot(s*cp)*z),
                    position.y+dot(cp*y+sp*z),
                    position.z-dot(-s*x+dot(-c*sp)*y+dot(c*cp)*z)};
    };
    ProjectileVisual result{};
    if(weapon==3){
        // DrawAddEffect type 9: two crossed 60 x 200 strips pointing back.
        result.sprite={1,140,240,8,8};result.count=2;
        result.quads[0]={point(0,30,0),point(0,30,-trail),point(0,-30,-trail),point(0,-30,0)};
        result.quads[1]={point(-30,0,0),point(-30,0,-trail),point(30,0,-trail),point(30,0,0)};
    }else{
        // Type 16: EntryCommon does not set animFrame for bullet slots.
        // The default source cell is (0,128); the muzzle uses a different row.
        int radius=10+energyChargeValue(std::clamp(charge,0,energyChargeLimitTicks));
        result.sprite={1,0,128,64,64};result.count=1;
        result.quads[0]={point(-radius,radius,0),point(-radius,-radius,0),point(radius,-radius,0),point(radius,radius,0)};
    }
    return result;
}
namespace {
double lifetime(EffectKind kind){
    // These emissions are driven before Effects::tick. Retain their final
    // interpolated source pose through the third native substep.
    if(kind==EffectKind::AkridSplash||kind==EffectKind::AkridDissolve)return .4;
    if(kind==EffectKind::MiddleExplosion)return .4+tickSeconds;
    if(kind==EffectKind::FireFlash)return .1+tickSeconds;
    if(kind==EffectKind::PlasmaMuzzle)return .1;
    // DriveSnowBlock decrements 20 to -1, disabling on its 21st call.
    return kind==EffectKind::SnowStep?2.1:kind==EffectKind::EnemyHitFlash?.1:isMuzzle(kind)?.2:.4;
}
}
SpriteSpec energyMuzzleSprite(int frame,int value){
    // Mgr3d type 17 briefly expands at critical charge values 16 and 17.
    int radius=value+(value==16||value==17?70:30);
    return {1,64*std::clamp(frame,0,3),0,64,64,double(-radius),double(radius),double(-radius),double(radius)};
}
SpriteSpec effectSprite(EffectKind kind,double age){
    int frame=std::max(0,static_cast<int>(std::floor(age*10+1e-8)));
    switch(kind){
    case EffectKind::SnowStep:return {0,160,128,32,32,-15,15,0,30,SpriteBlend::Half};
    case EffectKind::SnowImpact:return {2,64*std::min(3,frame),64,64,64,-50,50,-50,50};
    case EffectKind::SnowBurst:return {2,64*std::min(3,frame),64,64,64,-600,600,-250,1150};
    case EffectKind::MiddleExplosion:return {2,64*std::min(3,frame),0,64,64,-300,300,-300,400};
    case EffectKind::FireFlash:return {2,0,128,128,64,-50,50,-50,50};
    case EffectKind::RockImpact:{constexpr int u[]{128,160,196,224};return {1,u[std::min(3,frame)],160,32,32,-50,50,-50,50};}
    case EffectKind::Explosion:return {2,64*std::min(3,frame),0,64,64,-600,600,-600,800};
    // EntrySnowSplash type 3 maps to DrawAddEffect type 18, in effect2.
    // Missile splash type 1 maps to DrawAddEffect2 type 15, in effect3.
    case EffectKind::ChargedExplosion:return {1,64*std::min(3,frame),0,64,64,-600,600,-600,800};
    case EffectKind::HeatPickup:return {1,64*std::min(3,frame),64,64,64,-50,50,50,200};
    case EffectKind::EnemyHitFlash:return {2,128,0,64,64,-75,75,-75,75};
    case EffectKind::AkridSplash:{frame=std::min(3,frame);return {0,2+64*frame,2,60,60,-100,100,-100,100,SpriteBlend::Half};}
    // The decoded atlas has opaque black around this glow. Black must be
    // neutral when composited, not a half-opacity rectangle over the snow.
    case EffectKind::AkridDissolve:{frame=std::min(3,frame)+1;return {1,2+64*(frame%4),66+64*(frame/4),60,60,-100,100,-100,100,SpriteBlend::HalfAdd};}
    // Live Mgr3d.DrawAddEffect submits these through pAddTransEffectTex[0],
    // i.e. effect2, NOT pPureTransEffectTex/effect1. The old routine named
    // OldDrawAddEffect and its effect4 coordinates are not the live path.
    case EffectKind::MachineMuzzle:return {1,128+32*std::min(1,frame),128,32,32,-50,50,-50,50};
    case EffectKind::MissileMuzzle:return {1,32*std::min(1,frame),192,32,32,-50,50,-50,50};
    case EffectKind::PlasmaMuzzle:return {1,192,128,32,32,-50,50,-50,50};
    case EffectKind::EnergyMuzzle:return energyMuzzleSprite(frame,0);
    }throw std::runtime_error("Invalid visual effect kind");
}
bool Effects::spawn(EffectKind kind,Vec3 position,double yaw){
    auto category=[](EffectKind effect){return effect==EffectKind::SnowStep?0:effect==EffectKind::AkridSplash||effect==EffectKind::AkridDissolve?3:effect>=EffectKind::MachineMuzzle&&effect<=EffectKind::EnergyMuzzle?2:1;};bool step=kind==EffectKind::SnowStep;int pool=category(kind);
    auto count=std::count_if(active.begin(),active.end(),[&](const auto& effect){return category(effect.kind)==pool;});
    if(count>=(pool==0?10:pool==2?70:pool==3?32:20))return false;
    Vec3 velocity{};
    if(step){
        // AddSnowBlock receives integer roundAng(player yaw + 180), then
        // transforms a 15-unit vector through the SDK's fixed-point matrix.
        constexpr double pi=3.141592653589793;
        if(!std::isfinite(yaw))throw std::runtime_error("Invalid snow heading");
        float degrees=static_cast<float>(std::remainder(yaw,2*pi)*180/pi)+180.f;
        while(degrees>=180)degrees-=360;while(degrees< -180)degrees+=360;
        auto delta=sourceYawOffset({0,0,15},static_cast<int>(degrees)*pi/180);
        velocity={delta.x*10,0,delta.z*10};
    }
    active.push_back({kind,position,position,velocity});++emitted.at(static_cast<size_t>(kind));return true;
}
bool Effects::flashFoot(EffectKind kind,Vec3 position,int actor){
    if(actor<0||actor>1||!isMuzzle(kind))throw std::runtime_error("Invalid foot muzzle emitter");
    // The original consumes one current-weapon flash entry per player.
    if(auto existing=std::find_if(active.begin(),active.end(),[&](const auto& effect){return effect.footActor==actor;});existing!=active.end()){
        *existing={kind,position,position,{},0,0,false,actor};
        ++emitted.at(static_cast<size_t>(kind));return true;
    }
    if(!spawn(kind,position))return false;
    active.back().footActor=actor;return true;
}
void Effects::tick(const CollisionWorld& world){
    for(auto& effect:active){
        effect.previous=effect.position;effect.previousAge=effect.age;effect.age+=tickSeconds;
        if(effect.kind==EffectKind::SnowStep&&!effect.settled){
            effect.position={effect.position.x+effect.velocity.x*tickSeconds,effect.position.y+effect.velocity.y*tickSeconds,effect.position.z+effect.velocity.z*tickSeconds};
            // Interpolate one original displacement over three native ticks;
            // only then apply the original -5 velocity step and elevation test.
            // Continuous gravity incorrectly fell before the first source call.
            int tick=static_cast<int>(std::llround(effect.age/tickSeconds));
            if(tick%3==0){
                effect.velocity.y-=50;
                if(auto floor=world.ground(effect.position,32767);floor&&effect.position.y<=*floor){effect.position.y=*floor;effect.settled=true;}
            }
        }
    }
    std::erase_if(active,[](const auto& effect){return effect.age+1e-9>=lifetime(effect.kind);});
}
void Effects::tickMuzzles(){
    for(auto& effect:active)if(effect.kind>=EffectKind::MachineMuzzle&&effect.kind<=EffectKind::EnergyMuzzle){effect.previousAge=effect.age;effect.age+=tickSeconds;}
    std::erase_if(active,[](const auto& effect){return effect.kind>=EffectKind::MachineMuzzle&&effect.kind<=EffectKind::EnergyMuzzle&&effect.age+1e-9>=lifetime(effect.kind);});
}
}
