#include "source_collision.hpp"
#include "state_codec.hpp"
#include <cmath>
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    auto normal=lp::sourceNormalized({3,4,0});check(normal.x==2457/4096.&&normal.y==3276/4096.&&normal.z==0,"SDK normalization no longer truncates integer division");
    bool rejected=false;try{lp::sourceNormalized({1e100,0,0});}catch(...){rejected=true;}check(rejected,"Unsafe normalization input accepted");
    lp::CollisionWorld world;lp::CollisionTriangle floor;
    floor.vertices={lp::Vec3{-1000,0,-1000},lp::Vec3{1000,100,-1000},lp::Vec3{0,0,1000}};floor.expanded=floor.vertices;
    floor.normal={-100,1000,50};floor.minimum={-1000,0,-1000};floor.maximum={1000,100,1000};world.layers[0].push_back(floor);
    check(lp::sourceGround(world,{.9,0,.9},100)==50,"Ground query ignored coordinate truncation/authored normal");
    check(!lp::sourceGround(world,{0,0,0},49),"Ground query ignored its ceiling");
    rejected=false;try{lp::sourceGroundSurface(world,{1e100,0,0},32767);}catch(...){rejected=true;}check(rejected,"Unsafe surface query accepted");
    auto malformedSurface=world;malformedSurface.layers[0][0].normal.y=1e100;
    rejected=false;try{lp::sourceGroundSurface(malformedSurface,{0,0,0},32767);}catch(...){rejected=true;}check(rejected,"Unsafe surface normal accepted");
    auto hit=lp::sourceCollision(world,{0,100,0},{0,-100,0},0);
    auto plane=lp::sourceNormalized(floor.normal);double expected=-(1000*plane.x+1000*plane.z)/plane.y;
    check(hit&&std::abs(hit->position.y-expected)<.001&&std::abs(hit->distance-(100-expected))<.001,"Wall query ignored SDK-quantized authored normal plane");
    check(!lp::sourceCollision(world,{0,100,0},{0,-100,0},4),"Source collision mixed independently authored collections");
    rejected=false;try{lp::sourceCollision(world,{},{},5);}catch(...){rejected=true;}check(rejected,"Invalid source collision collection accepted");
    rejected=false;try{lp::sourceCollision(world,{1e100,0,0},{},0);}catch(...){rejected=true;}check(rejected,"Unrepresentable source collision segment accepted");
    if(argc==2){
        std::filesystem::path assets=argv[1];auto manifest=lp::readJson(assets/"manifest.json");
        int bounded=0;for(const auto& entry:manifest["assets"]){
            auto key=entry["key"].get<std::string>();if(!key.starts_with("mission.jar!/mis_")||!key.ends_with(".mdt"))continue;
            auto mission=lp::Mission::decode(lp::readBinary(assets/entry["file"].get<std::string>()));
            auto terrain=lp::CollisionWorld::decode(lp::readBinary(assets/lp::assetByKey(manifest["assets"],"stage.jar!/stage"+std::to_string(mission.map+1)+"Area1.elv")["file"].get<std::string>()));
            lp::Campaign initialized;initialized.reset(mission,terrain);initialized.initializeMissionEntities(terrain);
            auto startup=lp::campaignState(initialized);lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(initialized));
            check(lp::campaignState(restored)==startup,"Authored enemy startup snapshot rejected or changed");
            check(std::any_of(mission.objects.begin(),mission.objects.end(),[](const auto& object){return object.type==6;}),"Authored mission lacks the original enemy boundary");++bounded;
        }check(bounded==36,"Mission boundary audit omitted authored missions");
        std::cout<<bounded<<" authored mission entity initializations/checkpoints loaded (not gameplay acceptance)\n";
        auto actual=lp::CollisionWorld::decode(lp::readBinary(assets/lp::assetByKey(manifest["assets"],"stage.jar!/stage1Area1.elv")["file"].get<std::string>()));
        auto launch=lp::sourceGround(actual,{1245,589,-4717},739),landing=lp::sourceGround(actual,{1201.8065,661,-4543.899},811);
        check(launch&&static_cast<int>(*launch)==589,"Original hook launch ground differs");
        check(landing&&static_cast<int>(*landing)==661,"Original hook recovery ground differs");
        auto wall=lp::sourceCollision(actual,{1115,739,-4339},{985,739,-3961},2);
        check(wall&&std::abs(wall->position.x-1091.2976)<.015&&std::abs(wall->position.y-739)<.015&&std::abs(wall->position.z+4270.0806)<.015,"Original anchor wall intersection differs");
        std::cout<<"Recorded original hook launch/recovery floor and visible-wall intersection matched\n";
    }
    std::cout<<"Source normal/ground/expanded-plane/collection and invalid-input tests passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
