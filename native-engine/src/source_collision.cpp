#include "source_collision.hpp"
#include "anchor_physics.hpp"
#include <cmath>
namespace lp {
namespace {
struct F3 {float x{},y{},z{};};
F3 f(Vec3 a){return {static_cast<float>(a.x),static_cast<float>(a.y),static_cast<float>(a.z)};}
Vec3 v(F3 a){return {a.x,a.y,a.z};}
F3 sub(F3 a,F3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
F3 add(F3 a,F3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
F3 mul(F3 a,float b){return {a.x*b,a.y*b,a.z*b};}
float dot(F3 a,F3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
F3 cross(F3 a,F3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
F3 normalize(F3 a){
    if(!std::isfinite(a.x)||!std::isfinite(a.y)||!std::isfinite(a.z)||std::max({std::abs(a.x),std::abs(a.y),std::abs(a.z)})>32768.f)
        throw std::runtime_error("Invalid source normalization vector");
    auto fixed=[](float value){return static_cast<std::int64_t>(std::floor(static_cast<double>(value*4096.f)+.5));};
    auto x=fixed(a.x),y=fixed(a.y),z=fixed(a.z);
    auto size=static_cast<std::int64_t>(std::floor(std::sqrt(static_cast<double>(x*x+y*y+z*z))+.5));
    if(!size)return {};
    return {static_cast<float>(x*4096/size)/4096.f,static_cast<float>(y*4096/size)/4096.f,static_cast<float>(z*4096/size)/4096.f};
}
std::int32_t integer(float value){if(std::isnan(value))return std::int32_t{0};
        if(value>=2147483648.f)return std::numeric_limits<std::int32_t>::max();
        if(value<=-2147483648.f)return std::numeric_limits<std::int32_t>::min();return static_cast<std::int32_t>(value);}
std::int32_t integerDot(F3 a,F3 b){
    auto product=[](float x,float y){return static_cast<std::uint32_t>(integer(x))*static_cast<std::uint32_t>(integer(y));};
    return std::bit_cast<std::int32_t>(product(a.x,b.x)+product(a.y,b.y)+product(a.z,b.z));
}
}
Vec3 sourceNormalized(Vec3 vector){return v(normalize(f(vector)));}
bool sourceOutsideBoundary(Vec3 position,const Mission& mission){
    const MissionObject* boundary=nullptr;for(const auto& object:mission.objects)if(object.type==6)boundary=&object;
    if(!boundary)return false;auto difference=sub(f(position),f(boundary->position));
    float squared=difference.x*difference.x+difference.z*difference.z;
    float distance=static_cast<float>(std::sqrt(static_cast<double>(integer(squared))));
    int radius=std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(boundary->range)*8u);
    return !(distance<radius);
}
namespace {
SourceEnemyStep sourceActorStep(Vec3 position,Vec3 previous,Vec3 delta,int upper,const CollisionWorld& world,const Mission& mission,bool jump,bool skipBoundary){
    auto vertical=sourcePlayerVertical(position,upper,false,world,mission.footOffset);
    auto after=v(add(f(vertical.position),f(delta)));
    auto nearest=sourceCollision(world,previous,after,4);
    if(!jump||!nearest)if(auto invisible=sourceCollision(world,previous,after,3);invisible&&(!nearest||static_cast<int>(invisible->distance)<static_cast<int>(nearest->distance)))nearest=invisible;
    // LoadMissonData assigns the global boundary for every type-6 record,
    // before reading its enable flag: the last record wins, even disabled.
    bool outside=!skipBoundary&&sourceOutsideBoundary(after,mission);
    if(nearest){auto result=v(add(f(nearest->position),mul(normalize(f(nearest->normal)),70.f)));
        if(!jump)if(auto floor=sourceGround(world,result,integer(static_cast<float>(result.y))+150);floor&&result.y<*floor-mission.footOffset)result.y=*floor-mission.footOffset;
        return {result,vertical.upper,true,outside,vertical.grounded};
    }
    return {outside?position:after,vertical.upper,false,outside,vertical.grounded};
}
}
SourceEnemyStep sourceEnemyStep(Vec3 position,Vec3 previous,Vec3 delta,int upper,const CollisionWorld& world,const Mission& mission){return sourceActorStep(position,previous,delta,upper,world,mission,false,false);}
SourceEnemyStep sourceEnemyJumpStep(Vec3 position,Vec3 previous,Vec3 delta,int upper,const CollisionWorld& world,const Mission& mission,bool chapterEight){return sourceActorStep(position,previous,delta,upper,world,mission,true,chapterEight);}
SourceRivalStep sourceRivalStep(Vec3 position,Vec3 previous,Vec3 delta,int enemyUpper,int rivalUpper,bool grounded,const CollisionWorld& world,const Mission& mission){
    auto first=sourcePlayerVertical(position,enemyUpper,false,world,mission.footOffset);
    auto attempted=v(add(f(first.position),f(delta)));auto nearest=sourceCollision(world,previous,attempted,4);
    int distance=nearest?static_cast<int>(nearest->distance):std::numeric_limits<int>::max();
    if(auto invisible=sourceCollision(world,previous,attempted,3);invisible&&static_cast<int>(invisible->distance)<distance)nearest=invisible;
    bool outside=sourceOutsideBoundary(attempted,mission);
    Vec3 result=nearest?v(add(f(nearest->position),mul(normalize(f(nearest->normal)),70.f))):outside?position:attempted;
    auto second=sourcePlayerVertical(result,rivalUpper,grounded,world,mission.footOffset);
    return {second.position,attempted,first.upper,second.upper,second.grounded,nearest.has_value(),outside};
}
SourceCyclopsStep sourceCyclopsStep(Vec3 position,Vec3 previous,Vec3 delta,const CollisionWorld& world,const Mission& mission){
    auto elevated=f(position);bool grounded=false;
    if(auto floor=sourceGround(world,position,integer(elevated.y)+150);floor&&elevated.y<*floor){elevated.y=*floor;grounded=true;}
    auto after=v(add(elevated,f(delta)));auto nearest=sourceCollision(world,previous,after,4);
    if(!nearest)nearest=sourceCollision(world,previous,after,3);
    bool outside=sourceOutsideBoundary(after,mission);
    auto result=nearest?v(add(f(nearest->position),mul(normalize(f(nearest->normal)),70.f))):outside?position:after;
    return {result,grounded,nearest.has_value(),outside};
}
std::optional<SourceCollisionHit> sourceBoxCollision(Vec3 center,Vec3 first,Vec3 last,Vec3 half){
    auto c=f(center),from=f(first),to=f(last),h=f(half),direction=sub(to,from);
    for(auto p:{c,from,to,h})if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||std::max({std::abs(p.x),std::abs(p.y),std::abs(p.z)})>1.e7f)
        throw std::runtime_error("Invalid source box collision coordinates");
    if(h.x<=0||h.y<=0||h.z<=0)throw std::runtime_error("Invalid source box extents");
    auto overlaps=[&](F3 low,F3 high){return !(std::max(from.x,to.x)<low.x||high.x<std::min(from.x,to.x)||std::max(from.y,to.y)<low.y||high.y<std::min(from.y,to.y)||std::max(from.z,to.z)<low.z||high.z<std::min(from.z,to.z));};
    if(!overlaps(sub(c,h),add(c,h)))return {};
    std::array<F3,8> corners{{{c.x+h.x,c.y+h.y,c.z+h.z},{c.x-h.x,c.y+h.y,c.z+h.z},{c.x-h.x,c.y-h.y,c.z+h.z},{c.x+h.x,c.y-h.y,c.z+h.z},
        {c.x+h.x,c.y+h.y,c.z-h.z},{c.x-h.x,c.y+h.y,c.z-h.z},{c.x-h.x,c.y-h.y,c.z-h.z},{c.x+h.x,c.y-h.y,c.z-h.z}}};
    constexpr int faces[][3]{{0,1,2},{3,0,1},{1,6,2},{1,5,6},{0,3,7},{4,0,7},{1,0,4},{1,4,5},{3,2,7},{2,6,7},{4,5,6},{7,4,5}};
    std::optional<SourceCollisionHit> nearest;int nearestXZ=std::numeric_limits<int>::max();
    for(const auto& face:faces){auto a=corners[face[0]],b=corners[face[1]],d=corners[face[2]];
        F3 low{std::min({a.x,b.x,d.x}),std::min({a.y,b.y,d.y}),std::min({a.z,b.z,d.z})},high{std::max({a.x,b.x,d.x}),std::max({a.y,b.y,d.y}),std::max({a.z,b.z,d.z})};
        if(!overlaps(low,high))continue;
        auto normal=cross(sub(b,a),sub(d,a));
        // The original normalizes these axis-aligned faces, then uses 4906
        // (not 4096) on Z. Preserve that operation order and face tie order.
        normal={normal.x==0?0.f:std::copysign(4096.f,normal.x),normal.y==0?0.f:std::copysign(4096.f,normal.y),normal.z==0?0.f:std::copysign(4906.f,normal.z)};
        float denominator=dot(direction,normal);if(denominator==0)continue;
        float fraction=-(dot(sub(from,a),normal)*1024.f/denominator);if(fraction<0||fraction>1024)continue;
        auto before=sub(from,a);F3 point{before.x+direction.x*fraction/1024.f,before.y+direction.y*fraction/1024.f,before.z+direction.z*fraction/1024.f};point=add(point,a);
        auto n0=cross(sub(a,point),sub(b,point)),n1=cross(sub(b,point),sub(d,point)),n2=cross(sub(d,point),sub(a,point));
        float d0=dot(n0,n1),d1=dot(n1,n2),d2=dot(n2,n0);if(!((d0<=0&&d1<=0&&d2<=0)||(d0>=0&&d1>=0&&d2>=0)))continue;
        auto difference=sub(point,from);int xz=integer(static_cast<float>(std::sqrt(static_cast<double>(integer(difference.x*difference.x+difference.z*difference.z)))));
        if(!nearest||xz<nearestXZ){nearestXZ=xz;nearest=SourceCollisionHit{v(point),{},std::sqrt(dot(difference,difference))};}
    }return nearest;
}
std::optional<SourceCollisionHit> sourceCollision(const CollisionWorld& world,Vec3 first,Vec3 last,int layer){
    if(layer<0||layer>=5)throw std::runtime_error("Invalid source collision collection");
    auto from=f(first),to=f(last),direction=sub(to,from);std::optional<SourceCollisionHit> nearest;
    auto finite=[](F3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);};
    if(!finite(from)||!finite(to)||!finite(direction))throw std::runtime_error("Invalid source collision segment");
    for(const auto& triangle:world.layers[layer]){
        auto low=f(triangle.minimum),high=f(triangle.maximum);
        if(std::max(from.x,to.x)<low.x||std::min(from.x,to.x)>high.x||std::max(from.y,to.y)<low.y||std::min(from.y,to.y)>high.y||std::max(from.z,to.z)<low.z||std::min(from.z,to.z)>high.z)continue;
        auto anchor=f(triangle.vertices[0]),before=sub(from,anchor),normal=f(triangle.normal),scaled=mul(normalize(normal),1024.f);
        float denominator=dot(direction,scaled);if(denominator==0)continue;
        float fraction=-(dot(before,scaled)*1024.f/denominator);if(fraction<0||fraction>1024)continue;
        auto point=add(add(before,mul(mul(direction,fraction),1.f/1024)),anchor);
        if(!finite(point))continue;
        auto a=sub(f(triangle.expanded[0]),point),b=sub(f(triangle.expanded[1]),point),c=sub(f(triangle.expanded[2]),point);
        auto n0=mul(cross(a,b),1.f/256),n1=mul(cross(b,c),1.f/256),n2=mul(cross(c,a),1.f/256);
        auto d0=integerDot(n0,n1),d1=integerDot(n1,n2),d2=integerDot(n2,n0);
        if(!((d0<=0&&d1<=0&&d2<=0)||(d0>=0&&d1>=0&&d2>=0)))continue;
        float distance=std::sqrt(dot(sub(point,from),sub(point,from)));
        if(!std::isfinite(distance))continue;
        if(!nearest||distance<nearest->distance)nearest=SourceCollisionHit{v(point),v(normal),distance,triangle.flags};
    }return nearest;
}
std::optional<float> sourceGround(const CollisionWorld& world,Vec3 position,int ceiling){
    // GetElev(ESVector,int): truncate X/Z, use expanded edge directions but
    // regular vertex origins, and solve the authored quantized normal plane.
    int x=integer(static_cast<float>(position.x)),z=integer(static_cast<float>(position.z));std::optional<float> result;
    for(const auto& triangle:world.layers[0]){
        if(x<triangle.minimum.x||x>triangle.maximum.x||z<triangle.minimum.z||z>triangle.maximum.z)continue;
        auto a=f(triangle.vertices[0]),b=f(triangle.vertices[1]),c=f(triangle.vertices[2]);
        auto e0=sub(f(triangle.expanded[1]),f(triangle.expanded[0])),e1=sub(f(triangle.expanded[2]),f(triangle.expanded[1])),e2=sub(f(triangle.expanded[0]),f(triangle.expanded[2]));
        auto p0=F3{x-a.x,0,z-a.z},p1=F3{x-b.x,0,z-b.z},p2=F3{x-c.x,0,z-c.z};
        float d0=e0.x*p0.z-e0.z*p0.x,d1=e1.x*p1.z-e1.z*p1.x,d2=e2.x*p2.z-e2.z*p2.x;
        if(!((d0<=0&&d1<=0&&d2<=0)||(d0>=0&&d1>=0&&d2>=0)))continue;
        auto normal=f(triangle.normal);if(normal.y==0)continue;
        float y=a.y-((p0.x*normal.x+p0.z*normal.z)/normal.y);
        if(y<=ceiling&&(!result||y>*result))result=y;
    }return result;
}
SourceSurfaceSample sourceGroundSurface(const CollisionWorld& world,Vec3 position,int ceiling){
    auto query=f(position);SourceSurfaceSample result;
    if(!std::isfinite(query.x)||!std::isfinite(query.y)||!std::isfinite(query.z)||std::max({std::abs(query.x),std::abs(query.y),std::abs(query.z)})>1e7f)throw std::runtime_error("Invalid source surface query");
    auto wrap=[](int degrees){while(degrees>=180)degrees-=360;while(degrees< -180)degrees+=360;return degrees;};
    for(const auto& triangle:world.layers[0]){
        if(query.x<triangle.minimum.x||query.x>triangle.maximum.x||query.z<triangle.minimum.z||query.z>triangle.maximum.z)continue;
        auto a=f(triangle.vertices[0]),b=f(triangle.vertices[1]),c=f(triangle.vertices[2]);
        auto e0=sub(f(triangle.expanded[1]),f(triangle.expanded[0])),e1=sub(f(triangle.expanded[2]),f(triangle.expanded[1])),e2=sub(f(triangle.expanded[0]),f(triangle.expanded[2]));
        F3 p0{query.x-a.x,0,query.z-a.z},p1{query.x-b.x,0,query.z-b.z},p2{query.x-c.x,0,query.z-c.z};
        float d0=e0.x*p0.z-e0.z*p0.x,d1=e1.x*p1.z-e1.z*p1.x,d2=e2.x*p2.z-e2.z*p2.x;
        if(!((d0<=0&&d1<=0&&d2<=0)||(d0>=0&&d1>=0&&d2>=0)))continue;
        auto normal=f(triangle.normal);if(!std::isfinite(normal.x)||!std::isfinite(normal.y)||!std::isfinite(normal.z)||std::max({std::abs(normal.x),std::abs(normal.y),std::abs(normal.z)})>32768.f)throw std::runtime_error("Invalid source surface normal");if(normal.y==0)continue;
        int delta=integer(-((p0.x*normal.x+p0.z*normal.z)/normal.y));
        int height=integer(a.y+static_cast<float>(delta));
        if(height<=ceiling&&(!result.height||height>*result.height))result.height=static_cast<float>(height);
        // Original rotates normal/64 by normal.y/64 degrees, transforms its
        // TRUNCATED components, then wraps them as angles. It is not a slope
        // atan/normal alignment and must not be replaced by a prettier tilt.
        float internal=normal.y/64.f*(2048.f/180.f);int phase=integer(std::floor(static_cast<double>(internal)+.5));
        auto sine=[](int angle){return static_cast<int>(std::floor(std::sin(angle*3.141592653589793/2048)*4096+.5));};
        int s=sine(phase),co=sine(phase+1024),x=integer(normal.x/64.f),y=integer(normal.y/64.f),z=integer(-normal.z/64.f);
        result.angles=Vec3{static_cast<double>(wrap((co*x+s*z+2048)>>12)),static_cast<double>(wrap(y)),static_cast<double>(wrap((-s*x+co*z+2048)>>12))};
    }return result;
}
}
