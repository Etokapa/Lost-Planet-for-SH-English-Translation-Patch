#pragma once
#include <array>
#include <vector>
#include <stdexcept>
namespace lp {
// MascotCapsule MBAC quads are strips, not perimeter-ordered polygons.
inline std::vector<std::array<size_t,3>> mbacTriangles(size_t corners){
    if(corners==3)return {{0,1,2}};
    if(corners==4)return {{0,1,2},{2,1,3}};
    throw std::runtime_error("Unsupported MBAC polygon corner count");
}
}
