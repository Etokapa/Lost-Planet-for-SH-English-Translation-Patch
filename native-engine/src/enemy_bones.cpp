#include "enemy_bones.hpp"
#include "anchor_math.hpp"
#include <algorithm>
#include <cmath>

namespace lp {
HitTrack HitTrack::decode(std::span<const unsigned char> bytes){
    size_t offset=0;
    auto integer=[&](int size){if(offset+size>bytes.size())throw std::runtime_error("Truncated authored hit track");
        std::uint32_t value=0;for(int i=0;i<size;i++)value=(value<<8)|bytes[offset++];return value;};
    auto count=[&](std::uint32_t value,std::uint32_t limit){if(value==0||value>limit)throw std::runtime_error("Invalid authored hit track count");return value;};
    auto word=[&](){auto value=integer(2);return value>=32768?static_cast<int>(value)-65536:static_cast<int>(value);};
    HitTrack track;auto bones=count(integer(4),128);
    for(unsigned bone=0;bone<bones;bone++){
        auto frames=count(integer(4),10000),name=integer(4);if(name>1024||offset+name>bytes.size())throw std::runtime_error("Invalid authored point name");offset+=name;
        std::vector<Vec3> values;values.reserve(frames);
        for(unsigned frame=0;frame<frames;frame++){double x=word(),y=word(),z=-word();values.push_back({x,y,z});}
        track.points.push_back(std::move(values));
    }
    if(offset!=bytes.size())throw std::runtime_error("Trailing authored hit-track data");return track;
}
void HitTracks::load(const std::filesystem::path& root,const Json& manifest,int type){
    const std::vector<std::string> spider{"default","walk","attack_st","attack","attack_ed","damage","down_st","down_ed","up","okiagari","col_default"};
    const std::vector<std::string> mantis{"default","walk","dead","attack_right_sweep","attack_left_sweep","run","attack_right_length","attack_left_length","damage_low","attack_left_back","attack_right_back"};
    const std::vector<std::string> queen{"default","r90","l90","r180","l180","up","attack_length_r","attack_sweep_r","attack_length_l","attack_sweep_l","attack_front_r","attack_front_l","damage_f","damage_b","down","dead"};
    const auto& names=type==10?spider:type==11?mantis:queen;
    if(type!=10&&type!=11&&type!=20)throw std::runtime_error("No authored hit-point bank for enemy type");
    std::vector<HitTrack> tracks;
    for(const auto& name:names){auto key=type==10?"ak_spider_bone.jar!/ak_spider_"+name+".bin":type==11?"ak_mantis_bone.jar!/ak_mantis_"+name+".bin":"QueenBone.jar!/ak_queen_mantis_j_kama_"+name+".bin";
        tracks.push_back(HitTrack::decode(readBinary(root/assetByKey(manifest.at("assets"),key).at("file").get<std::string>())));}
    banks_[type]=std::move(tracks);
}
std::vector<Vec3> HitTracks::sample(int type,int action,double frame,Vec3 position,double yaw)const{
    const auto& bank=banks_.at(type);if(action<0||static_cast<size_t>(action)>=bank.size()||!std::isfinite(frame))throw std::runtime_error("Invalid authored collision action/frame");
    std::vector<Vec3> points;double co=std::cos(yaw),si=std::sin(yaw);
    auto axis=sourceAnchorDirection(type==20?yaw:0,0);int cosine=static_cast<int>(-axis.z*4096),sine=static_cast<int>(axis.x*4096);
    for(const auto& point:bank[action].points){size_t index=static_cast<size_t>(std::max(0.0,std::floor(frame+1e-8)))%point.size();auto local=point[index];
        if(type==20){int x=static_cast<int>(local.x),z=-static_cast<int>(local.z);
            auto tx=(static_cast<std::int64_t>(cosine)*x+static_cast<std::int64_t>(sine)*z+2048)>>12;
            auto tz=(-static_cast<std::int64_t>(sine)*x+static_cast<std::int64_t>(cosine)*z+2048)>>12;
            points.push_back({static_cast<float>(static_cast<float>(position.x)+tx),static_cast<float>(static_cast<float>(position.y)+local.y),static_cast<float>(static_cast<float>(position.z)-tz)});
        }else points.push_back({position.x+co*local.x-si*local.z,position.y+local.y,position.z+si*local.x+co*local.z});}
    return points;
}
}
