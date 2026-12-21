#pragma once
#include "mission.hpp"

namespace lp {
struct HitTrack {std::vector<std::vector<Vec3>> points;static HitTrack decode(std::span<const unsigned char> bytes);};
class HitTracks {
    std::map<int,std::vector<HitTrack>> banks_;
public:
    void load(const std::filesystem::path& root,const Json& manifest,int type);
    bool contains(int type)const{return banks_.contains(type);}
    std::vector<Vec3> sample(int type,int action,double frame,Vec3 position,double yaw)const;
};
}
