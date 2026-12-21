#include "anchor_physics.hpp"
#include <iostream>
#include <fstream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc==3&&std::string(argv[1])=="--mission-boundaries"){
        std::filesystem::path root=argv[2];auto manifest=lp::readJson(root/"manifest.json");int missions=0,spawns=0;
        for(const auto& entry:manifest.at("assets")){
            auto key=entry.at("key").get<std::string>();if(!(key.starts_with("mission.jar!/mis_")&&key.ends_with(".mdt"))&&key!="mission.jar!/test_battle_1_1.mdt")continue;
            auto source=lp::Mission::decode(lp::readBinary(root/entry.at("file").get<std::string>()));const lp::MissionObject* boundary=nullptr;for(const auto& object:source.objects)if(object.type==6)boundary=&object;
            if(!boundary||boundary->range<=0||lp::sourceOutsideBoundary(source.spawn,source))throw std::runtime_error("Packaged player spawn/boundary needs review: "+key);++spawns;
            for(const auto& enemy:source.enemies)if(enemy.type==30){if(lp::sourceOutsideBoundary(enemy.position,source))throw std::runtime_error("Arena rival spawn is outside original boundary");++spawns;}
            ++missions;
        }
        check(missions==37&&spawns==38,"Incomplete packaged mission-boundary audit");std::cout<<missions<<" packaged campaign/arena boundaries and "<<spawns<<" player spawns passed\n";
    }
    if(argc==3&&std::string(argv[1])=="--boundary-reference"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original boundary trace");std::string line;int cases=0;
        while(std::getline(file,line)){
            auto row=lp::Json::parse(line);lp::Mission source;for(const auto& object:row.at("objects")){
                lp::MissionObject record;record.type=object.at("type");record.enabled=object.at("enabled");record.range=object.at("range");const auto& p=object.at("position");record.position={p[0],p[1],p[2]};source.objects.push_back(record);}
            const auto& p=row.at("point");lp::Vec3 point{p[0],p[1],p[2]},start=point;start.z=static_cast<float>(static_cast<float>(point.z)+300.f);lp::CollisionWorld empty;bool expected=row.at("outside");
            check(lp::sourceOutsideBoundary(point,source)==expected,"Native boundary selection/arithmetic differs from DHitWallObj");
            auto pull=lp::sourceAnchorPull(start,point,0,empty,source);
            check(pull.boundary==expected&&pull.finished==expected,"Anchor used a different boundary contract");
            check(lp::sourceEnemyStep(start,start,{0,0,-300},0,empty,source).boundary==expected,"Walking enemy boundary contract differs");
            check(lp::sourceRivalStep(start,start,{0,0,-300},0,0,false,empty,source).boundary==expected,"Rival boundary contract differs");
            check(lp::sourceCyclopsStep(start,start,{0,0,-300},empty,source).boundary==expected,"Guardian boundary contract differs");++cases;
        }
        check(cases==182,"Incomplete original boundary matrix");std::cout<<cases<<" original boundary cases matched shared predicate, anchor, enemy, rival and guardian paths\n";
    }
    lp::CollisionWorld empty;lp::Mission mission;lp::Vec3 position{};
    for(int frame=0;frame<4;frame++){auto next=lp::sourceAnchorPull(position,{0,0,-1000},frame,empty,mission);
        check(next.finished==(frame==3),"Pull did not retain its fourth source-update decision");position=next.position;
        check(position.z==-300*std::min(frame+1,3),"Source pull clamped or overshot the last committed step");}
    lp::CollisionTriangle wall;wall.vertices={lp::Vec3{-1000,-1000,-200},lp::Vec3{1000,-1000,-200},lp::Vec3{0,2000,-200}};
    wall.expanded=wall.vertices;wall.normal={0,0,1};wall.minimum={-1000,-1000,-200};wall.maximum={1000,2000,-200};
    for(int layer:{2,3,4}){auto world=empty;world.layers[layer].push_back(wall);auto next=lp::sourceAnchorPull({},{0,0,-1000},0,world,mission);
        check(layer==2?(!next.finished&&next.position.z==-300):(next.finished&&next.position.z==-110),"Pull body query mixed visible/player/invisible layers or lost 90-unit normal separation");}
    auto at=[&](double z){auto triangle=wall;for(auto& p:triangle.vertices)p.z=z;triangle.expanded=triangle.vertices;triangle.minimum.z=triangle.maximum.z=z;return triangle;};
    auto layered=empty;layered.layers[4].push_back(at(-200));layered.layers[3].push_back(at(-100));layered.layers[0].push_back(at(-150));
    auto nearest=lp::sourceAnchorPull({},{0,0,-1000},0,layered,mission);
    check(nearest.finished&&nearest.position.z==-10,"Ground replaced a nearer invisible hit using stale player distance");
    layered.layers[0]={at(-50)};nearest=lp::sourceAnchorPull({},{0,0,-1000},0,layered,mission);
    check(nearest.finished&&nearest.position.z==40,"Closer ground did not supersede an existing body hit");
    layered.layers[3].clear();layered.layers[4].clear();nearest=lp::sourceAnchorPull({},{0,0,-1000},0,layered,mission);
    check(!nearest.finished&&nearest.position.z==-300,"Ground alone stopped the pull");
    lp::MissionObject boundary;boundary.enabled=1;boundary.type=6;boundary.range=20;mission.objects={boundary};
    auto blocked=lp::sourceAnchorPull({},{0,0,-1000},0,empty,mission);check(blocked.boundary&&blocked.finished&&blocked.position.z==0&&blocked.attempted.z==-300,"Pull bypassed mission boundary intent");
    auto unchanged=lp::sourceAnchorVertical({0,5,0},300,false,empty,0);
    check(unchanged.position.y==5&&unchanged.upper==250&&!unchanged.grounded,"No-floor query invented a vertical destination");
    bool rejected=false;try{lp::sourceAnchorPull({1e100,0,0},{},0,empty,mission);}catch(...){rejected=true;}check(rejected,"Unrepresentable anchor pull accepted");
    rejected=false;try{lp::sourceAnchorVertical({0,1e100,0},300,false,empty,0);}catch(...){rejected=true;}check(rejected,"Out-of-range vertical coordinate accepted");
    std::cout<<"Source pull commitment, point/body layers, normal separation, boundary and vertical-query tests passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
