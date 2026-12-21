#include "grenade_physics.hpp"
#include "anchor_math.hpp"
#include "source_collision.hpp"
#include <cmath>
namespace lp {
namespace {
constexpr double pi=3.141592653589793;
struct F3 { float x{},y{},z{}; };
F3 f(Vec3 a){return {static_cast<float>(a.x),static_cast<float>(a.y),static_cast<float>(a.z)};}
Vec3 v(F3 a){return {a.x,a.y,a.z};}
F3 sub(F3 a,F3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
F3 add(F3 a,F3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
F3 mul(F3 a,float b){return {a.x*b,a.y*b,a.z*b};}
float dot(F3 a,F3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
float length(F3 a){return std::sqrt(dot(a,a));}
F3 normalize(F3 a){
    return f(sourceNormalized(v(a)));
}
struct Hit { F3 position{},normal{};float distance{}; };
std::optional<Hit> sourceHit(const CollisionWorld& world,F3 from,F3 to,int layer){
    auto hit=sourceCollision(world,v(from),v(to),layer);if(!hit)return {};
    return Hit{f(hit->position),f(hit->normal),hit->distance};
}
int bounceYaw(F3 n){
    // Preserve Mgr3d.Atan2(float,float), including its historical radians +
    // degrees constants and zero-component substitution. std::atan2 differs.
    float x=n.x,z=n.z;if(x==0&&z==0)return 0;if(x==0)x=1;if(z==0)z=1;
    float ax=std::abs(x),az=std::abs(z),yaw;
    auto atan=[](float a){return static_cast<float>(std::atan(static_cast<double>(a))*180/pi);};
    if(x>0&&z>0)yaw=atan(ax/az);
    else if(x<0&&z>0)yaw=atan(az/ax)+static_cast<float>(pi/2)+270.f;
    else if(x<0&&z<0)yaw=atan(ax/az)+static_cast<float>(pi)+90.f;
    else yaw=atan(az/ax)+static_cast<float>(pi*3/2)+180.f;
    while(yaw>=180)yaw-=360;while(yaw< -180)yaw+=360;return static_cast<int>(yaw);
}
F3 advanceSource(GrenadeFlight& state,F3 from,const CollisionWorld& world,int chapter){
    auto move=sourceAnchorMove(sourceAnchorDirection(state.yaw*pi/180,0),state.speed);
    F3 to=add(from,f(move));to.y+=state.upper;state.upper=std::max(-100,state.upper-50);
    for(int bounce=0;;){
        auto wall=sourceHit(world,from,to,2),ground=state.upper<0?sourceHit(world,from,to,0):std::nullopt;
        // Source compares truncated distances; visible wins an integer tie.
        bool isGround=ground&&(!wall||static_cast<int>(ground->distance)<static_cast<int>(wall->distance));
        if(state.upper<0&&!ground&&from.y<=0&&(chapter==2||chapter==6)){
            state.grounded=true;auto special=f(state.from);special.y+=10;return special;}
        if(isGround){state.grounded=true;return ground->position;}
        if(!wall)return to;
        state.yaw=bounceYaw(wall->normal);
        if(wall->normal.x==0&&wall->normal.z==0){state.speed=0;state.upper=-30;}
        int remaining=static_cast<int>(length(sub(to,wall->position)));
        auto offset=add(wall->position,mul(normalize(wall->normal),70.f));
        if(remaining<=70)return offset;
        // Mgr3d.transform truncates each input component to int before its
        // 12-bit multiply, including the fractional post-bounce Y remainder.
        float vertical=static_cast<float>(static_cast<int>(to.y-offset.y));from=offset;
        auto remainder=sourceAnchorMove(sourceAnchorDirection(state.yaw*pi/180,0),remaining);
        // The original remainder is transformed in ELV space, unlike the
        // ordinary next-step motion in source world space (Z reflected).
        to=add(from,{static_cast<float>(remainder.x),vertical,static_cast<float>(-remainder.z)});
        if(++bounce>5)return to;
    }
}
}
int grenadeLaunchYaw(double yaw){return static_cast<int>(static_cast<float>(std::remainder(yaw,2*pi)*180/pi));}
Vec3 grenadeHandPosition(Vec3 body,double yaw,bool cpu){
    auto direction=sourceAnchorDirection(yaw,0);
    auto sx=static_cast<int>(std::floor(direction.x*4096+.5)),cz=static_cast<int>(std::floor(-direction.z*4096+.5));
    int forward=cpu?0:30;
    auto x=(static_cast<std::int64_t>(cz)*20+static_cast<std::int64_t>(sx)*forward+2048)>>12;
    auto z=(-static_cast<std::int64_t>(sx)*20+static_cast<std::int64_t>(cz)*forward+2048)>>12;
    return {body.x+x,body.y+200,body.z-z};
}
GrenadeAdvance advanceGrenade(GrenadeFlight& state,Vec3 position,const CollisionWorld& world,int chapter){
    if(state.ticks>=63)return {position,false,true};
    if(state.ticks%3==0){state.from=position;state.target=state.ticks<48&&!state.grounded?v(advanceSource(state,f(position),world,chapter)):position;}
    bool detonate=state.ticks==48;double alpha=(state.ticks%3+1)/3.;++state.ticks;
    return {interpolate(state.from,state.target,alpha),detonate,state.ticks>=63};
}
}
