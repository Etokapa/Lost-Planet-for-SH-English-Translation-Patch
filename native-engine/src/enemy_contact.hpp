#pragma once
#include "core.hpp"
#include <cmath>
namespace lp {
// CollisionEnemiesAndPlayer's generic body branch, used by both enemy suits.
// Float subtraction/squared length and strict bounds match the original.
inline bool suitBodyContact(Vec3 enemy,Vec3 player){
    float x=static_cast<float>(player.x)-static_cast<float>(enemy.x),y=static_cast<float>(player.y)-static_cast<float>(enemy.y),z=static_cast<float>(player.z)-static_cast<float>(enemy.z);
    return std::abs(y)<100.f&&std::sqrt(x*x+y*y+z*z)<275.f;
}
}
