#pragma once
#include "mission.hpp"
#include "anchor_math.hpp"
#include <algorithm>
#include <cmath>

namespace lp {
struct PlayerCamera {Vec3 eye{},target{};};
// Shared native camera policy, not a claim of complete DriveCamera3 parity.
inline PlayerCamera playerCamera(Vec3 position,double yaw,double pitch,bool firstPerson,bool mounted,const CollisionWorld& world){
    double distance=firstPerson?0:mounted?800:525;
    Vec3 eye{position.x-std::sin(yaw)*distance,position.y+(mounted?430:firstPerson?200:240),position.z+std::cos(yaw)*distance};
    Vec3 target{position.x+std::sin(yaw)*800,position.y+(mounted?320:firstPerson?200:165)+std::tan(pitch)*800,position.z-std::cos(yaw)*800};
    Vec3 head{position.x,position.y+201,position.z};
    if(auto hit=world.raycast(head,eye))eye=interpolate(head,eye,std::max(.05,*hit-.04));
    return {eye,target};
}
// DriveOnMain adds 100 normalized camera-to-aim units to camPos on foot,
// or to (player X, camera Y, player Z) while riding. Float normalization is
// native arithmetic; exact device Vector3D numeric parity is not asserted.
inline Vec3 playerShotStart(Vec3 player,Vec3 camera,Vec3 aim,bool mounted){
    float x=static_cast<float>(aim.x)-static_cast<float>(camera.x),y=static_cast<float>(aim.y)-static_cast<float>(camera.y),z=static_cast<float>(aim.z)-static_cast<float>(camera.z);
    float length=std::sqrt(x*x+y*y+z*z);
    if(!std::isfinite(length))throw std::runtime_error("Invalid player shot direction");
    if(length>0){x=x/length*100;y=y/length*100;z=z/length*100;}else x=y=z=0;
    return {static_cast<float>(static_cast<float>(mounted?player.x:camera.x)+x),static_cast<float>(static_cast<float>(camera.y)+y),static_cast<float>(static_cast<float>(mounted?player.z:camera.z)+z)};
}
// DrawEntryCommon: MzVal is zero, and only aim yaw rotates (0,150,100).
// The flash is attached to the current player root, not the collision ray.
inline Vec3 playerFootMuzzle(Vec3 position,double aimYaw){
    auto offset=sourceYawOffset({0,150,100},aimYaw);
    return {static_cast<float>(static_cast<float>(position.x)+offset.x),
            static_cast<float>(static_cast<float>(position.y)+offset.y),
            static_cast<float>(static_cast<float>(position.z)+offset.z)};
}
inline Vec3 playerSuitMuzzle(Vec3 position,double yaw,int side){
    if(side<0||side>1||!std::isfinite(yaw))throw std::runtime_error("Invalid player suit muzzle");
    // Primary source branch transforms zero then adds unrotated Bu_vec;
    // secondary transforms ViVec itself. Preserve that visible asymmetry.
    if(side==0)return {position.x+150,position.y+390,position.z-150};
    auto forward=sourceAnchorDirection(yaw,0);
    int sine=static_cast<int>(std::floor(forward.x*4096+.5)),cosine=static_cast<int>(std::floor(-forward.z*4096+.5));
    int x=(-150*cosine+150*sine+2048)>>12,z=(-150*sine-150*cosine+2048)>>12;
    return {static_cast<float>(static_cast<float>(position.x)+x),static_cast<float>(static_cast<float>(position.y)+390),static_cast<float>(static_cast<float>(position.z)+z)};
}
}
