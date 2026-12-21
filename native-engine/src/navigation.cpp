#include "navigation.hpp"
#include "anchor_math.hpp"
#include "source_collision.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
namespace lp {
namespace {
double length(Vec3 a,Vec3 b){return std::hypot(std::hypot(a.x-b.x,a.z-b.z),a.y-b.y);}
double cross(double ax,double az,double bx,double bz){return ax*bz-az*bx;}
}
void RouteNavigation::bind(const CollisionWorld& world,bool avoidVisible){
    world_=&world;wallLayers_=CollisionWorld::playerBodyLayers|(avoidVisible?1u<<2:0);centers_.clear();links_.clear();route_.clear();planned_=false;
    const auto& triangles=world.layers[0];links_.resize(triangles.size());
    using Key=std::array<int,4>;struct Edge{int triangle;Vec3 midpoint;};std::map<Key,std::vector<Edge>> edges;
    for(int i=0;i<static_cast<int>(triangles.size());i++){
        const auto& vertices=triangles[i].vertices;centers_.push_back({(vertices[0].x+vertices[1].x+vertices[2].x)/3,(vertices[0].y+vertices[1].y+vertices[2].y)/3,(vertices[0].z+vertices[1].z+vertices[2].z)/3});
        for(int edge=0;edge<3;edge++){auto a=vertices[edge],b=vertices[(edge+1)%3];if(std::hypot(a.x-b.x,a.z-b.z)<75)continue;
            if(std::pair{a.x,a.z}>std::pair{b.x,b.z})std::swap(a,b);
            Key key{static_cast<int>(std::lround(a.x)),static_cast<int>(std::lround(a.z)),static_cast<int>(std::lround(b.x)),static_cast<int>(std::lround(b.z))};
            edges[key].push_back({i,{(a.x+b.x)/2,(a.y+b.y)/2,(a.z+b.z)/2}});
        }
    }
    for(const auto& [key,list]:edges){(void)key;for(size_t i=0;i<list.size();i++)for(size_t j=i+1;j<list.size();j++){
        const auto& a=list[i];const auto& b=list[j];if(std::abs(a.midpoint.y-b.midpoint.y)>150)continue;
        Vec3 portal=interpolate(a.midpoint,b.midpoint,.5);
        if(walkLine(centers_[a.triangle],portal)&&walkLine(portal,centers_[b.triangle])){
            links_[a.triangle].push_back({b.triangle,portal});links_[b.triangle].push_back({a.triangle,portal});}
    }}
}
int RouteNavigation::triangle(Vec3 point)const{
    int best=-1;double difference=181;const auto& triangles=world_->layers[0];
    for(int i=0;i<static_cast<int>(triangles.size());i++){const auto& t=triangles[i];if(point.x<t.minimum.x||point.x>t.maximum.x||point.z<t.minimum.z||point.z>t.maximum.z)continue;
        auto a=t.vertices[0],b=t.vertices[1],c=t.vertices[2];double det=cross(b.x-a.x,b.z-a.z,c.x-a.x,c.z-a.z);if(std::abs(det)<.001)continue;
        double u=cross(point.x-a.x,point.z-a.z,c.x-a.x,c.z-a.z)/det,v=cross(b.x-a.x,b.z-a.z,point.x-a.x,point.z-a.z)/det;
        if(u<-.0001||v<-.0001||u+v>1.0001)continue;double y=a.y+u*(b.y-a.y)+v*(c.y-a.y),distance=std::abs(point.y-y);
        if(distance<difference){difference=distance;best=i;}
    }return best;
}
bool RouteNavigation::walkLine(Vec3 from,Vec3 to)const{
    if(!world_)return false;double horizontal=std::hypot(to.x-from.x,to.z-from.z),dx=horizontal>1?(to.z-from.z)/horizontal*36:0,dz=horizontal>1?-(to.x-from.x)/horizontal*36:0;
    for(double height:{40.,150.})for(double side:{-1.,0.,1.}){auto a=from,b=to;a.x+=dx*side;b.x+=dx*side;a.z+=dz*side;b.z+=dz*side;a.y+=height;b.y+=height;
        if(world_->raycast(a,b,wallLayers_))return false;}
    int count=std::max(1,static_cast<int>(std::ceil(horizontal/70.)));double y=from.y;
    for(int step=1;step<=count;step++){auto point=interpolate(from,to,static_cast<double>(step)/count);auto floor=world_->ground(point,y+150);if(!floor||y-*floor>300)return false;y=*floor;}
    return std::abs(y-to.y)<180;
}
bool RouteNavigation::plan(Vec3 from,Vec3 goal){
    planned_=true;goal_=goal;plannedFrom_=from;next_=0;route_.clear();if(walkLine(from,goal)){route_.push_back(goal);return true;}
    int start=triangle(from),end=triangle(goal);if(start<0||end<0)return gridPlan(from,goal);
    std::vector<double> distance(centers_.size(),std::numeric_limits<double>::infinity());std::vector<int> previous(centers_.size(),-1);std::vector<Vec3> portals(centers_.size());
    using Candidate=std::pair<double,int>;std::priority_queue<Candidate,std::vector<Candidate>,std::greater<Candidate>> open;distance[start]=0;open.push({length(centers_[start],goal),start});
    while(!open.empty()){auto [estimate,id]=open.top();open.pop();if(estimate>distance[id]+length(centers_[id],goal)+.001)continue;if(id==end)break;
        for(const auto& link:links_[id]){double cost=distance[id]+length(centers_[id],link.portal)+length(link.portal,centers_[link.target]);
            if(cost<distance[link.target]){distance[link.target]=cost;previous[link.target]=id;portals[link.target]=link.portal;open.push({cost+length(centers_[link.target],goal),link.target});}}
    }
    if(!std::isfinite(distance[end]))return gridPlan(from,goal);
    for(int current=end;current!=start;current=previous[current]){if(current<0||previous[current]<0)throw std::runtime_error("Invalid acceptance navigation path");route_.push_back(portals[current]);}
    std::reverse(route_.begin(),route_.end());route_.push_back(goal);
    auto point=from;for(auto next:route_){if(!walkLine(point,next))return gridPlan(from,goal);point=next;}return true;
}
bool RouteNavigation::gridPlan(Vec3 from,Vec3 goal){
    // ELV floor triangles are not a clipped navigation mesh: walls can cut
    // their interiors and shared boundaries can contain T junctions. The audit
    // falls back to collision-checked ordinary walking, never teleportation.
    constexpr double cell=120;struct Node{Vec3 point;int x,z,previous;double cost;};
    using Key=std::array<int,3>;std::map<Key,int> known;std::vector<Node> nodes{{from,0,0,-1,0}};
    using Candidate=std::pair<double,int>;std::priority_queue<Candidate,std::vector<Candidate>,std::greater<Candidate>> open;
    auto heuristic=[&](Vec3 point){return std::hypot(point.x-goal.x,point.z-goal.z);};
    known[{0,0,static_cast<int>(std::lround(from.y/100))}]=0;open.push({heuristic(from),0});int reached=-1,visits=0;
    while(!open.empty()&&++visits<=12000){auto [estimate,index]=open.top();open.pop();auto node=nodes[index];if(estimate>node.cost+heuristic(node.point)+.001)continue;
        if(heuristic(node.point)<cell*1.5&&walkLine(node.point,goal)){reached=index;break;}
        for(int dx=-1;dx<=1;dx++)for(int dz=-1;dz<=1;dz++){if(!dx&&!dz)continue;int x=node.x+dx,z=node.z+dz;if(std::abs(x)>200||std::abs(z)>200)continue;
            Vec3 point{from.x+x*cell,node.point.y,from.z+z*cell};auto floor=world_->ground(point,node.point.y+150);if(!floor||node.point.y-*floor>300)continue;point.y=*floor;
            if(!walkLine(node.point,point))continue;
            Key key{x,z,static_cast<int>(std::lround(point.y/100))};double cost=node.cost+length(node.point,point);auto found=known.find(key);int next;
            if(found==known.end()){next=static_cast<int>(nodes.size());known[key]=next;nodes.push_back({point,x,z,index,cost});}
            else{next=found->second;if(nodes[next].cost<=cost)continue;nodes[next].point=point;nodes[next].cost=cost;nodes[next].previous=index;}
            open.push({cost+heuristic(point),next});
        }
    }
    if(reached<0)return false;route_.clear();for(int index=reached;index>0;index=nodes[index].previous)route_.push_back(nodes[index].point);
    std::reverse(route_.begin(),route_.end());route_.push_back(goal);return true;
}
Vec3 RouteNavigation::waypoint(Vec3 from,Vec3 goal){
    if(!planned_||length(goal,goal_)>350||(route_.empty()&&length(from,plannedFrom_)>200))plan(from,goal);
    if(walkLine(from,goal))return goal;
    while(next_<route_.size()&&std::hypot(route_[next_].x-from.x,route_[next_].z-from.z)<100)++next_;
    while(next_+1<route_.size()&&walkLine(from,route_[next_+1]))++next_;
    return next_<route_.size()?route_[next_]:from;
}
bool RouteNavigation::anchorWall(Vec3 from,double yaw,double pitch)const{
    if(!world_)return false;auto body=from;from.y+=150;auto direction=sourceAnchorDirection(yaw,pitch);
    for(int frame=0;frame<4;frame++){int distance=sourceAnchorDistance(from,body);bool last=static_cast<std::int64_t>(distance)+400>1000;
        auto step=sourceAnchorMove(direction,last?1000-distance:400);Vec3 to{from.x+step.x,from.y+step.y,from.z+step.z};
        auto wall=sourceCollision(*world_,from,to,2),terrain=sourceCollision(*world_,from,to,0);
        if(wall&&(!terrain||static_cast<int>(wall->distance)<static_cast<int>(terrain->distance)))return true;if(last)return false;from=to;}
    return false;
}
}
