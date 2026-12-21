#include "anchor_physics.hpp"
#include <cmath>
namespace lp {
std::optional<Vec3> sweepAnchorBody(const CollisionWorld& world,Vec3 from,Vec3 to){
    double distance=std::hypot(to.x-from.x,to.y-from.y,to.z-from.z);
    if(distance<.001)return {};
    // The phone pull traces only the feet. On cliffs and in tunnels the
    // torso or head can cross the visible shell before the feet reach it.
    constexpr auto walls=CollisionWorld::playerBodyLayers|(1u<<1)|(1u<<2);
    const auto mask=walls|(to.y>=from.y?1u:0u);
    std::optional<double> earliest;
    for(double height:{35.,90.,160.}){
        Vec3 a=from,b=to;a.y+=height;b.y+=height;
        if(auto hit=world.raycast(a,b,mask);hit&&(!earliest||*hit<*earliest))earliest=hit;
    }
    if(!earliest)return {};
    return interpolate(from,to,std::max(0.,*earliest-3./distance));
}
AnchorPullEndpoint sourceAnchorPull(Vec3 position,Vec3 hook,int frame,const CollisionWorld& world,const Mission& mission){
    float x=static_cast<float>(position.x),y=static_cast<float>(position.y),z=static_cast<float>(position.z);
    float dx=static_cast<float>(hook.x)-x,dy=static_cast<float>(hook.y)-y,dz=static_cast<float>(hook.z)-z;
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||!std::isfinite(dx)||!std::isfinite(dy)||!std::isfinite(dz))throw std::runtime_error("Invalid anchor pull coordinates");
    // Equivalent to Java's three (int)==0 tests without undefined C++ casts
    // when a corrupt checkpoint supplies an out-of-range finite coordinate.
    Vec3 direction{};if(std::abs(dx)>=1||std::abs(dy)>=1||std::abs(dz)>=1)direction=sourceNormalized({dx/64.f,dy/64.f,dz/64.f});
    Vec3 after{static_cast<float>(x+static_cast<float>(direction.x)*300.f),static_cast<float>(y+static_cast<float>(direction.y)*300.f),static_cast<float>(z+static_cast<float>(direction.z)*300.f)};
    auto nearest=sourceCollision(world,position,after,4);int nearestDistance=nearest?static_cast<int>(nearest->distance):std::numeric_limits<int>::max();
    if(auto invisible=sourceCollision(world,position,after,3);invisible&&static_cast<int>(invisible->distance)<nearestDistance){nearest=invisible;nearestDistance=static_cast<int>(invisible->distance);}
    // Ground may replace an existing body hit only when closer than the
    // selected PLAYER/INVISIBLE hit. Ground alone never stops the pull.
    if(auto ground=sourceCollision(world,position,after,0);ground&&nearest&&static_cast<int>(ground->distance)<nearestDistance)nearest=ground;
    if(sourceOutsideBoundary(after,mission))return {position,after,true,true};
    if(nearest){auto normal=nearest->normal;float nx=static_cast<float>(normal.x),nz=static_cast<float>(normal.z),length=std::sqrt(nx*nx+nz*nz);
        float bx=length<=0?0:nx*90/length,bz=length<=0?90:nz*90/length;
        Vec3 stop{static_cast<float>(static_cast<float>(nearest->position.x)+bx),nearest->position.y,static_cast<float>(static_cast<float>(nearest->position.z)+bz)};
        return {stop,after,true,false};}
    if(frame>=3)return {position,after,true,false};return {after,after,false,false};
}
AnchorVerticalEndpoint sourceAnchorVertical(Vec3 position,int upper,bool grounded,const CollisionWorld& world,int footOffset){
    if(!std::isfinite(position.y)||std::abs(position.y)>2147482000.||upper< -100||upper>400||footOffset< -32768||footOffset>32767)
        throw std::runtime_error("Invalid anchor vertical state");
    if(auto floor=sourceGround(world,position,static_cast<int>(position.y)+150)){
        if(!std::isfinite(*floor)||std::abs(*floor)>2147450000.f)throw std::runtime_error("Invalid anchor ground height");
        int target=static_cast<int>(position.y)+upper,ground=static_cast<int>(*floor)-footOffset;
        if(target<ground){position.y=ground;grounded=true;}else{position.y=target;grounded=false;}
    }
    return {position,std::max(-100,upper-50),grounded};
}
}
