#include "campaign.hpp"
#include "campaign_data.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>

int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("Supply converted asset directory");
    std::filesystem::path root=argv[1];auto manifest=lp::readJson(root/"manifest.json");
    std::map<int,lp::CollisionWorld> worlds;int passed=0;lp::Json results=lp::Json::array();
    for(int ordinal=1;ordinal<=36;ordinal++){
        auto id=lp::missionId(ordinal);auto source=lp::Mission::decode(lp::readBinary(root/lp::assetByKey(manifest.at("assets"),"mission.jar!/mis_"+std::to_string(id.chapter)+"_"+std::to_string(id.stage)+".mdt").at("file").get<std::string>()));
        if(!worlds.contains(source.map))worlds[source.map]=lp::CollisionWorld::decode(lp::readBinary(root/lp::assetByKey(manifest.at("assets"),"stage.jar!/stage"+std::to_string(source.map+1)+"Area1.elv").at("file").get<std::string>()));
        auto& world=worlds.at(source.map);lp::Campaign game;game.reset(source,world);game.initializeMissionEntities(world);game.initializeMissionVehicle();game.missionKey=id.key();
        for(auto& enemy:game.enemies)for(auto& power:enemy.definition.power)power=0;
        int targetObject=0;bool completed=false;
        for(int tick=0;tick<15000;tick++){
            lp::CampaignInput command;
            if(game.phase==lp::CampaignPhase::Dialogue)command.pressed=lp::Confirm;
            else if(game.phase==lp::CampaignPhase::Failed)break;
            else if(game.phase==lp::CampaignPhase::Success){completed=true;break;}
            else{
                game.heat=2000000;game.health=source.life;game.rounds=600;game.grenades=40;
                for(auto& vehicle:game.vehicles)vehicle.heat=1000000;
                // This remains a forced script probe, but entry flags now
                // follow the real mount path rather than an everlasting mark.
                if(game.postAction<0)for(size_t t=0;t<game.mission.triggers.size();t++){
                    const auto& trigger=game.mission.triggers[t];if(!game.triggerRemaining[t]||trigger.type!=7||trigger.parameters[0]==1)continue;
                    int index=trigger.parameters[1];if(index<0||static_cast<size_t>(index)>=game.vehicles.size())continue;auto& vehicle=game.vehicles[index];
                    if(vehicle.entered||!vehicle.enabled||vehicle.health<=0||vehicle.heat<=0)continue;
                    if(game.mountedVehicle>=0&&game.mountedVehicle!=index)game.mountOrExit();
                    if(game.mountedVehicle<0){game.player.position=game.player.previous=vehicle.position;game.player.grounded=true;game.player.velocityY=0;game.mountOrExit();}
                    break;
                }
                for(size_t i=0;i<game.enemies.size();i++)game.damageEnemy(i,1000000);
                bool reserved=std::any_of(game.enemies.begin(),game.enemies.end(),[](const auto& enemy){return enemy.reservedSpawn;});
                if(reserved&&game.postAction<0){
                    // This is explicitly a forced script probe, not traversal.
                    // Honour the real spawn admission rule by moving away;
                    // never force enabled/reservation flags or bypass immunity.
                    double best=-1;lp::Vec3 destination=game.player.position;
                    for(const auto& triangle:world.layers[0]){lp::Vec3 point{};for(auto vertex:triangle.vertices){point.x+=vertex.x/3;point.y+=vertex.y/3;point.z+=vertex.z/3;}
                        double nearest=1e30;for(const auto& enemy:game.enemies)if(enemy.reservedSpawn)nearest=std::min(nearest,lp::originalDecisionDistance(point,enemy.definition.position));
                        if(nearest>best){best=nearest;destination=point;}}
                    if(best>1400)game.player.position=game.player.previous=destination;
                }else if(game.postAction<0&&tick%90==0&&!source.objects.empty()){
                    for(size_t attempt=0;attempt<source.objects.size();attempt++){
                        int index=targetObject++%source.objects.size();const auto& object=game.mission.objects[index];
                        if(!object.enabled||object.type==6||(object.type==1&&(game.posts[index].active||game.posts[index].rising)))continue;
                        auto point=object.position;if(object.type==1)point.z+=100;
                        if(object.type==5)point.x+=object.range*8+200;
                        if(auto floor=world.ground(point,32767))point.y=*floor;
                        game.player.position=game.player.previous=point;if(object.type==1){if(game.mountedVehicle>=0)game.mountOrExit();command.pressed=lp::Attack;}
                        break;
                    }
                }
            }
            game.tick(world,command);game.cues.clear();game.effects.active.clear();game.projectiles.clear();
        }
        std::cout<<id.key()<<" script probe="<<(completed?"COMPLETE":"UNRESOLVED")<<" ticks="<<game.ticks<<" kills="<<game.kills<<" flags="<<game.eventFlags<<'\n';
        results.push_back({{"mission",id.key()},{"scriptProbeComplete",completed},{"ticks",game.ticks},{"normalTraversalVerified",false}});if(completed)++passed;
    }
    lp::writeJson(std::filesystem::absolute(argv[0]).parent_path()/"test-data"/"campaign-audit.json",results);
    std::cout<<passed<<" / 36 script probes complete. Teleports, forced hits/resources and forced mount selection; NOT gameplay acceptance.\n";
    return passed==36?0:2;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
