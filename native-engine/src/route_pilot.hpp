#pragma once
#include "campaign.hpp"
#include "navigation.hpp"
namespace lp {
class RoutePilot {
    RouteNavigation navigation_;int acknowledgeTicks_{},stuckTicks_{},areaObject_{-1},spawnObject_{-1};Vec3 previous_{},areaGoal_{},spawnGoal_{};bool optionalPosts_{},avoidVisible_{};
    CampaignInput travel(const Campaign& game,Vec3 destination);
    CampaignInput enterArea(const Campaign& game,const CollisionWorld& world,int index);
    std::optional<double> grenadeAim(const Campaign& game,const CollisionWorld& world,int target);
    int grenadePlanTick_{-100},grenadePlanTarget_{-1};std::optional<double> grenadeHeading_;Vec3 grenadePlanFrom_{},grenadePlanTo_{};
    int anchorChoice_{};Vec3 anchorFrom_{};bool alternateHooks_{},objectiveFirst_{},anchorAiming_{},escapeFirst_{};
    Vec3 destination_{};double evadeClearance_{};const CollisionWorld* world_{};
public:
    explicit RoutePilot(bool optionalPosts=false,bool avoidVisible=false,bool alternateHooks=false,bool objectiveFirst=false,double evadeClearance=0,bool escapeFirst=false):optionalPosts_(optionalPosts),avoidVisible_(avoidVisible),alternateHooks_(alternateHooks),objectiveFirst_(objectiveFirst),escapeFirst_(escapeFirst),evadeClearance_(evadeClearance){}
    void bind(const CollisionWorld& world){world_=&world;navigation_.bind(world,avoidVisible_);acknowledgeTicks_=stuckTicks_=0;areaObject_=spawnObject_=-1;grenadePlanTick_=-100;grenadePlanTarget_=-1;grenadeHeading_.reset();anchorChoice_=0;anchorFrom_={};}
    CampaignInput next(const Campaign& game,const CollisionWorld& world);
    Vec3 destination()const{return destination_;}
};
}
