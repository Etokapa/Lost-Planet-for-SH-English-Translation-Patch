#pragma once
#include "anchor_math.hpp"
#include <algorithm>

namespace lp {
// Original local suit offset: (+/-150,390,30), converted to native Z.
// Use the owning actor's facing, not the game's shared BanVitMtx scratch state.
inline Vec3 enemySuitMuzzle(Vec3 position,double yaw,int side){
    if(side<0||side>1||!std::isfinite(yaw)||!std::isfinite(position.x)||!std::isfinite(position.y)||!std::isfinite(position.z)||
       std::max({std::abs(position.x),std::abs(position.y),std::abs(position.z)})>1e7)
        throw std::runtime_error("Invalid enemy suit muzzle pose");
    auto forward=sourceAnchorDirection(yaw,0);
    auto sine=static_cast<int>(std::floor(forward.x*4096+.5)),cosine=static_cast<int>(std::floor(-forward.z*4096+.5));
    int localX=side==0?150:-150;
    int x=(cosine*localX+sine*30+2048)>>12,z=(sine*localX-cosine*30+2048)>>12;
    return {static_cast<float>(static_cast<float>(position.x)+x),static_cast<float>(static_cast<float>(position.y)+390),static_cast<float>(static_cast<float>(position.z)+z)};
}
}
