#pragma once
#include "spider_reference_test.hpp"
namespace lp::test {
struct EntityStartupReference {
    int cases{},placements{},players{};
    bool compare(std::string line){
        if(line.starts_with("playerStartup,")){
            auto original=line;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag,hex;int pattern;Vec3 position;double degrees;
            if(!(row>>tag>>pattern>>hex>>position.x>>position.y>>position.z>>degrees)||hex.size()%2)throw std::runtime_error("Malformed original player startup: "+original);
            std::vector<unsigned char> bytes;for(size_t i=0;i<hex.size();i+=2)bytes.push_back(static_cast<unsigned char>(std::stoul(hex.substr(i,2),nullptr,16)));
            auto mission=Mission::decode(bytes);auto world=SpiderReference::queryWorld(pattern);Campaign game;game.reset(mission,world);game.initializeMissionEntities(world);
            auto close=[](Vec3 a,Vec3 b){return std::abs(a.x-b.x)<1e-4&&std::abs(a.y-b.y)<1e-4&&std::abs(a.z-b.z)<1e-4;};
            if(!close(game.player.position,position)||!close(game.player.previous,position)||!close(game.player.attempted,position)||std::abs(game.player.yaw-degrees*3.141592653589793/180)>1e-7||game.player.grounded||game.gravityUpper||game.vehicleVerticalTicks)throw std::runtime_error("Original player startup differs: "+original);
            game.enableCoop(world);if(game.actor(1).player.grounded||std::abs(game.actor(1).player.position.y-position.y)>1e-4)throw std::runtime_error("Co-op partner pre-snapped during startup");
            Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
            for(int tick=0;tick<30;tick++){game.tick(world,{},{});resumed.tick(world,{},{});if(campaignState(game)!=campaignState(resumed))throw std::runtime_error("Player startup/fall checkpoint differs");}
            ++players;return true;
        }
        if(!line.starts_with("enemyStartup,")&&!line.starts_with("entityPlacement,"))return false;
        auto require=[&](bool value,const char* message){if(!value)throw std::runtime_error(std::string(message)+": "+line);};
        std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag,hex;int pattern,type{},vehicle{},pickupEnabled{},objectEnabled{};Vec3 position,angles,initial,initialAngles,targetArea;double suitYaw{};
        require(static_cast<bool>(row>>tag>>pattern>>hex),"Malformed original startup envelope");bool placement=tag=="entityPlacement";
        if(placement)require(static_cast<bool>(row>>position.x>>position.y>>position.z>>initial.x>>initial.y>>initial.z>>suitYaw>>angles.x>>angles.y>>angles.z>>pickupEnabled>>vehicle>>objectEnabled),"Malformed original placement sample");
        else require(static_cast<bool>(row>>type>>position.x>>position.y>>position.z>>angles.x>>angles.y>>angles.z>>initial.x>>initial.y>>initial.z>>initialAngles.x>>initialAngles.y>>initialAngles.z>>vehicle>>targetArea.x>>targetArea.y>>targetArea.z),"Malformed original enemy sample");
        require(hex.size()%2==0&&hex.size()<8192,"Invalid source MDT hex length");std::vector<unsigned char> bytes;
        auto digit=[](char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;throw std::runtime_error("Invalid source MDT hex");};
        for(size_t i=0;i<hex.size();i+=2)bytes.push_back(static_cast<unsigned char>(digit(hex[i])*16+digit(hex[i+1])));
        auto mission=Mission::decode(bytes);auto world=SpiderReference::queryWorld(pattern);
        for(int players:{1,2}){
            auto initialize=[&](Campaign& game){if(placement)game.initializeMissionEntities(world);else game.initializeMissionEnemies(world);};
            Campaign game;game.reset(mission,world);auto actor=campaignState(game).at("actors");initialize(game);
            auto initializedActors=campaignState(game).at("actors");
            if(placement)for(auto* states:{&actor,&initializedActors})for(auto& state:*states)for(auto key:{"pickups","player","playerHistory","vehicleVerticalTarget"})state.erase(key);
            require(initializedActors==actor,"Initialization changed player pose/resources");
            auto initialized=campaignState(game);initialize(game);require(campaignState(game)==initialized,"Repeated fresh initialization differs");
            if(placement){
                auto close=[](Vec3 a,Vec3 b){return std::abs(a.x-b.x)<1e-4&&std::abs(a.y-b.y)<1e-4&&std::abs(a.z-b.z)<1e-4;};
                require(game.pickups.size()==1&&game.vehicles.size()==1&&game.mission.objects.size()==1,"Placement MDT record counts changed");
                require(close(game.pickups[0].definition.position,position)&&game.pickups[0].enabled==(pickupEnabled!=0),"Original pickup placement differs");
                require(close(game.vehicles[0].position,initial)&&close(game.vehicles[0].previous,initial)&&game.vehicles[0].enabled==(vehicle!=0)&&std::abs(game.vehicles[0].yaw-suitYaw*3.141592653589793/180)<1e-7,"Original suit placement/facing differs");
                require(close(game.mission.objects[0].position,angles)&&game.mission.objects[0].enabled==objectEnabled,"Original stage-object placement differs");
            }else{auto& enemy=game.enemies[0];
            require(enemy.definition.type==type&&enemy.position.x==position.x&&enemy.position.y==position.y&&enemy.position.z==position.z,"Original enemy initial position/type differs");
            if(type==14)require(enemy.worm.home.x==targetArea.x&&enemy.worm.home.y==targetArea.y&&enemy.worm.home.z==targetArea.z,"Original pre-terrain worm home differs");
            require(enemy.bodyAngles.x==angles.x&&enemy.bodyAngles.y==angles.y&&enemy.bodyAngles.z==angles.z&&std::abs(enemy.yaw-angles.y*3.141592653589793/180)<1e-7,"Original enemy initial angles differ");
            require(enemy.definition.position.x==initial.x&&enemy.definition.position.y==initial.y&&enemy.definition.position.z==initial.z&&enemy.bodyAngles.x==initialAngles.x&&enemy.bodyAngles.y==initialAngles.y&&enemy.bodyAngles.z==initialAngles.z,"Original enemy retained initial state differs");
            require(vehicle<0?game.vehicles.empty():game.vehicles.size()==1&&game.vehicles[0].enabled==(vehicle!=0),"Original enemy suit adoption differs");}
            if(players==2)game.enableCoop(world);
            Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
            for(int step=0;step<3;step++){game.tick(world,{},{});resumed.tick(world,{},{});require(campaignState(game)==campaignState(resumed),"Startup checkpoint continuation differs");}
            bool rejected=false;try{initialize(game);}catch(const std::logic_error&){rejected=true;}require(rejected,"Live world accepted repeated startup");
        }
        if(placement)++placements;else ++cases;return true;
    }
};
}
