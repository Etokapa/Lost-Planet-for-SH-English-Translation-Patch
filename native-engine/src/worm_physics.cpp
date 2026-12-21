#include "worm_physics.hpp"
#include "anchor_math.hpp"
#include "source_collision.hpp"
namespace lp {
Vec3 keepTrilidAboveGround(const CollisionWorld& world,Vec3 position,double homeHeight){
    // M5-04's hive and the earlier approach share stacked floors. A local
    // query from a buried actor can find the lower deck and falsely pass.
    // Use the authored flight area's height to recover the intended layer.
    const double ceiling=std::max(homeHeight,position.y+350);
    double airHeight=position.y;
    for(auto offset:{Vec3{},Vec3{-100,0,0},Vec3{100,0,0},Vec3{0,0,-100},Vec3{0,0,100}}){
        auto sample=position;sample.x+=offset.x;sample.z+=offset.z;
        if(auto floor=world.ground(sample,ceiling))airHeight=std::max(airHeight,*floor+140);
    }
    if(airHeight>position.y){auto above=position;above.y=airHeight;
        if(!world.raycast(position,above,1u<<1))return above;}
    return position;
}
Vec3 sourceWormDisplacement(double yaw,double pitch){
    auto direction=sourceAnchorDirection(yaw,0);
    if(pitch!=0){auto tilt=sourceAnchorDirection(0,pitch);double cosine=-direction.z;direction={direction.x,-tilt.y*cosine,tilt.z*cosine};}
    // DWormMove uses Rx*Ry, not camera-style yaw/pitch.
    return sourceAnchorMove(direction,30);
}
Vec3 advanceWormMotion(WormMotion& motion,Vec3 position,double yaw,const CollisionWorld& world,double pitch){
    if(motion.substep==0){
        motion.from=position;auto delta=sourceWormDisplacement(yaw,pitch);
        motion.target={static_cast<float>(position.x+delta.x),static_cast<float>(position.y+delta.y),static_cast<float>(position.z+delta.z)};
        std::optional<SourceCollisionHit> nearest;
        // DCWormCollisionWall: visible wall, player wall, ground, integer
        // distance comparison. Invisible walls and upper ground are not queried.
        for(int layer:{2,4,0})if(auto hit=sourceCollision(world,position,motion.target,layer)){
            if(!nearest||static_cast<int>(hit->distance)<static_cast<int>(nearest->distance))nearest=hit;
        }
        if(nearest){auto normal=sourceNormalized(nearest->normal);
            motion.target={static_cast<float>(nearest->position.x+normal.x*70),static_cast<float>(nearest->position.y+normal.y*70),static_cast<float>(nearest->position.z+normal.z*70)};
        }
    }
    auto next=interpolate(motion.from,motion.target,(motion.substep+1)/3.);
    motion.substep=(motion.substep+1)%3;return next;
}
Vec3 advanceWormDeath(WormMotion& motion,Vec3 position,const CollisionWorld& world){
    if(motion.substep==0){
        motion.from=position;motion.target=position;motion.target.y=static_cast<float>(position.y-40);
        // DWormDown retains a constant descent, not gravity. GetElev is queried
        // with the source's full-height ceiling, including while airborne.
        auto floor=sourceGround(world,position,32767).value_or(position.y);
        if(motion.target.y<floor)motion.target.y=floor;
        auto segmentEnd=motion.target;
        if(auto hit=sourceCollision(world,position,segmentEnd,2)){
            auto normal=sourceNormalized(hit->normal);
            motion.target=segmentEnd={static_cast<float>(hit->position.x+normal.x*70),static_cast<float>(hit->position.y+normal.y*70),static_cast<float>(hit->position.z+normal.z*70)};
        }
        // The original ground branch assigns the current temporary endpoint
        // before calculating its normal offset; that offset is not assigned
        // back to the enemy. Do not invent a second 70-unit ground separation.
        if(sourceCollision(world,position,segmentEnd,0))motion.target=segmentEnd;
    }
    auto next=interpolate(motion.from,motion.target,(motion.substep+1)/3.);
    motion.substep=(motion.substep+1)%3;return next;
}
}
