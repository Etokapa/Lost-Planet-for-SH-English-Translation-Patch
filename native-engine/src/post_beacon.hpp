#pragma once
#include "campaign.hpp"
#include "source_game_angles.hpp"

namespace lp {
struct PostBeacon {Vec3 position;double yaw{};bool opposing{};};
inline int postOwner(const MissionObject& post,const PostState& state){
    return state.owner>=0?state.owner:post.army==1||post.army==2?post.army-1:-1;
}
inline std::optional<PostBeacon> postBeacon(const Mission& mission,const PostState& state,size_t index,bool versus,int viewer){
    const auto& post=mission.objects.at(index);
    if(post.type!=1||!post.enabled||state.raiseTicks<72)return {};
    Vec3 target=mission.goal;
    // LoadMissonData numbers all post records, including disabled ones.
    for(size_t next=index+1;next<mission.objects.size();next++)if(mission.objects[next].type==1){
        target=mission.objects[next].position;break;
    }
    auto origin=post.position;origin.y+=250;
    constexpr double radians=3.141592653589793/180;
    const int owner=postOwner(post,state);
    return PostBeacon{origin,(sourceGameBearing(post.position,target)+180)*radians,versus&&owner>=0&&viewer!=owner};
}
}
