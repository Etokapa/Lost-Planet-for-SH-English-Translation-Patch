#pragma once
#include "mission.hpp"
namespace lp {
// Acceptance-test navigation only: it emits ordinary controls and never edits
// actors, objectives, resources or damage. It is not a replacement for source AI.
class RouteNavigation {
    struct Link{int target;Vec3 portal;};
    const CollisionWorld* world_{};std::vector<Vec3> centers_;std::vector<std::vector<Link>> links_;
    std::vector<Vec3> route_;size_t next_{};Vec3 goal_{},plannedFrom_{};bool planned_{};
    std::uint32_t wallLayers_{CollisionWorld::playerBodyLayers};
    int triangle(Vec3 point)const;
    bool gridPlan(Vec3 from,Vec3 goal);
public:
    void bind(const CollisionWorld& world,bool avoidVisible=false);
    bool walkLine(Vec3 from,Vec3 to)const;
    bool anchorWall(Vec3 from,double yaw,double pitch)const;
    bool plan(Vec3 from,Vec3 goal);
    Vec3 waypoint(Vec3 from,Vec3 goal);
    size_t routeSize()const{return route_.size();}
};
}
