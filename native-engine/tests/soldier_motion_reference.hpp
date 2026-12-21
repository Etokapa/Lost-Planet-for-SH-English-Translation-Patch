#pragma once
#include "campaign.hpp"
#include "state_codec.hpp"
#include "enemy_death.hpp"
#include "java_random.hpp"
#include <fstream>
namespace lp::test {
struct SoldierReference {
    static void fireChain(const char* path){
        std::ifstream input(path);if(!input)throw std::runtime_error("Missing original Nevec firing trace");std::string line;Campaign game;CollisionWorld world;
        CollisionTriangle t;t.vertices={Vec3{-20000,0,-20000},Vec3{20000,0,-20000},Vec3{0,0,20000}};t.expanded=t.vertices;t.normal={0,4096,0};t.minimum={-20000,0,-20000};t.maximum={20000,0,20000};world.layers[0].push_back(t);
        int count=0,shots=0,calls=0;std::uint64_t expectedRng{};
        while(std::getline(input,line))if(line.starts_with("nevecFire,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int type,sequence,frame,paused,enabled,request,sourceFrame,fired,randomCalls,counter,ready;
            if(!(row>>tag>>type>>sequence>>frame>>paused>>enabled>>request>>sourceFrame>>fired>>randomCalls>>counter>>ready))throw std::runtime_error("Malformed Nevec firing trace");
            if(frame==0){Mission mission;mission.life=100000;mission.heat=1000;MissionEnemy e;e.type=15;e.life=1000;e.enabled=1;e.weapon=type;mission.enemies.push_back(e);game.reset(mission,world,17);game.enemies[0].position=game.enemies[0].previous={};game.enemies[0].shotCooldown=sequence==2?weaponDefinition(type).cadence:0;calls=0;expectedRng=javaRandomSeed(17);}
            auto& enemy=game.enemies[0];enemy.definition.enabled=enabled;enemy.action=717;enemy.stateTime=.4;enemy.nevec.ending=false;enemy.soldierAlert=request!=0;
            game.player.position=game.player.previous={0,0,-6000};game.playerHistory.assign(10,game.player.position);game.phase=paused?CampaignPhase::Dialogue:CampaignPhase::Playing;
            if(game.ticks/3!=sourceFrame)throw std::runtime_error("Original firing world clock differs");
            auto before=game.shotSequence;
            for(int step=0;step<3;step++){game.projectiles.clear();game.tick(world,{});}
            int produced=static_cast<int>(game.shotSequence-before);
            if(produced!=fired)throw std::runtime_error("Original sustained Nevec firing differs: "+line+" actual="+std::to_string(produced));
            while(calls<randomCalls){javaNextInt(expectedRng,9);++calls;}
            if(game.rng!=expectedRng)throw std::runtime_error("Original sustained Nevec history-RNG calls differ: "+line);
            Campaign restored;restoreCampaignState(restored,campaignState(game));if(campaignState(restored)!=campaignState(game))throw std::runtime_error("Nevec firing checkpoint lost state");
            shots+=produced;++count;
        }
        if(count!=640)throw std::runtime_error("Incomplete sustained Nevec firing trace");std::cout<<count<<" original serial Nevec firing frames ("<<shots<<" requests) and RNG/checkpoint state matched\n";
    }
    static void chain(const char* path){
        std::ifstream input(path);if(!input)throw std::runtime_error("Missing original soldier chain trace");
        Campaign game;CollisionWorld world;CollisionTriangle t;t.vertices={Vec3{-20000,0,-20000},Vec3{20000,0,-20000},Vec3{0,0,20000}};t.expanded=t.vertices;t.normal={0,4096,0};t.minimum={-20000,0,-20000};t.maximum={20000,0,20000};world.layers[0].push_back(t);
        std::string line;int rows=0,states=0,transitions=0,damageCases=0;std::vector<int> last;
        while(std::getline(input,line))if(line.starts_with("damage,")){
            auto row=Json::parse(line.substr(7));Mission mission;mission.life=10000;mission.heat=1000;
            MissionEnemy source;source.type=15;source.enabled=1;source.life=row["life"];source.heat=40;mission.enemies.push_back(source);game.reset(mission,world,17);
            auto& enemy=game.enemies[0];enemy.action=710;enemy.stateTime=.3;game.damageEnemy(0,row["amount"]);
            bool dead=row["kills"].get<int>()!=0;
            if(row["death"].size()!=(dead?19:0))throw std::runtime_error("Incomplete original hit/death chain");
            // Star stores life=10 after requesting death; native has an explicit
            // dead latch and keeps health=0. Compare logical death, not sentinel.
            if(enemy.health!=(dead?0:row["health"].get<int>())||enemy.action!=row["action"]||game.kills!=row["kills"]||game.score!=row["score"]||
               game.heatDrops.size()!=row["drops"].get<size_t>()||enemy.hitPending!=row["hit"]||(!game.heatDrops.empty()&&game.heatDrops[0].amount!=row["heat"]))
                throw std::runtime_error("Original Nevec damage/death request differs: "+line+" native="+campaignState(game)["enemies"][0].dump());
            for(const auto& sample:row["death"]){for(int substep=0;substep<3;substep++){++game.ticks;game.updateEnemies(world);}
                auto pose=enemy.animation(0);if((enemy.definition.enabled!=0)!=sample["enabled"]||soldierDeathSample(enemy.stateTime).frozen!=sample["frozen"]||pose.first!=sample["pose"]||std::floor(pose.second+1e-7)!=sample["poseFrame"])
                    throw std::runtime_error("Serial Nevec lethal hit/death/removal differs");}
            if(dead){auto score=game.score;auto drops=game.heatDrops.size();if(game.damageEnemy(0,1000)||game.kills!=1||game.score!=score||game.heatDrops.size()!=drops)throw std::runtime_error("Dead soldier was killed/dropped twice");}
            ++damageCases;
        }else if(!line.empty()&&line[0]=='{'){
            auto row=Json::parse(line);int frame=row.at("frame"),squad=row.at("squad");
            if(frame==0){Mission mission;mission.life=10000;mission.heat=1000;mission.footOffset=0;
                for(int i=0;i<squad;i++){MissionEnemy e;e.type=15;e.enabled=1;e.life=1000;e.weapon=i%4;e.movement=row.at("movement");e.position={i*100.,0,0};mission.enemies.push_back(e);}game.reset(mission,world,17);last.assign(squad,0);
                // The source fixture starts after authored spawn-height/yaw
                // conversion, at an explicit runtime origin and facing.
                for(int i=0;i<squad;i++){auto& e=game.enemies[i];e.position=e.previous={i*100.,0,0};e.yaw=e.previousYaw=e.drawYaw=e.previousDrawYaw=0;}}
            game.player.position=game.player.previous={row["player"][0],row["player"][1],row["player"][2]};game.playerHistory.assign(10,game.player.position);
            if(frame==20)for(auto& e:game.enemies)e.soldierHit=true;
            Campaign restored;auto shotsBefore=game.shotSequence;
            for(int substep=0;substep<3;substep++){
                ++game.ticks;game.projectiles.clear();game.updateEnemies(world);
                if(substep==0)restoreCampaignState(restored,campaignState(game));
                else{++restored.ticks;restored.projectiles.clear();restored.updateEnemies(world);}
                if(campaignState(restored)!=campaignState(game))throw std::runtime_error("Soldier serial mid-motion checkpoint continuation diverged");
            }
            if(game.shotSequence-shotsBefore!=row["shots"].get<std::uint64_t>())throw std::runtime_error("Original live soldier order/action/weapon-tail shot count differs: "+line);
            for(int i=0;i<squad;i++){auto& e=game.enemies[i];auto expected=row["enemies"][i];constexpr double radians=3.141592653589793/180;
                auto close=[](double a,double b){return std::abs(a-b)<.005;};auto p=expected["position"];
                bool active=!e.nevec.ending&&e.stateTime+1e-8<nevecDuration(e.action);
                bool matches=e.action==expected["action"]&&active==expected["active"]&&static_cast<int>(std::lround(e.stateTime*10))==expected["frame"]&&e.soldierAlert==expected["found"]&&e.soldierHit==expected["hit"]&&e.soldierMoving==expected["moving"]&&e.soldierLook==expected["look"]&&
                    close(e.position.x,p[0])&&close(e.position.y,p[1])&&close(e.position.z,p[2])&&close(sourceGameWrap(static_cast<float>(e.yaw/radians)-expected["yaw"].get<float>()),0)&&
                    close(sourceGameWrap(static_cast<float>(e.drawYaw/radians)-expected["draw"].get<float>()),0)&&e.nevec.pose==expected["pose"]&&e.nevec.poseFrame==expected["poseFrame"]&&close(e.soldierWalkFrames,expected["walk"]);
                if(!matches)throw std::runtime_error("Serial soldier mismatch frame="+std::to_string(frame)+" squad="+std::to_string(squad)+" movement="+row["movement"].dump()+" actor="+std::to_string(i)+" expected="+expected.dump()+" actual="+campaignState(game)["enemies"][i].dump());
                if(last[i]!=e.action){++transitions;last[i]=e.action;}++states;
            }++rows;
        }
        if(rows!=720||states!=1920||damageCases!=8)throw std::runtime_error("Incomplete original soldier chains");
        std::cout<<rows<<" serial original order/action frames, "<<states<<" soldier states, "<<transitions<<" action transitions and "<<damageCases<<" hit/death/drop chains matched\n";
    }
    static void run(const char* path){
        std::ifstream input(path);if(!input)throw std::runtime_error("Missing original moving-soldier trace");
        auto require=[](bool value,const char* message){if(!value)throw std::runtime_error(message);};
        std::string line;int count=0;
        while(std::getline(input,line))if(!line.empty()&&line[0]=='{'){
            const auto row=Json::parse(line);Campaign game;CollisionWorld world;Mission mission;mission.footOffset=7;mission.life=10000;
            if(row.at("floor").get<bool>()){CollisionTriangle t;t.vertices={Vec3{-20000,75,-20000},Vec3{20000,75,-20000},Vec3{0,75,20000}};t.expanded=t.vertices;t.normal={0,4096,0};t.minimum={-20000,75,-20000};t.maximum={20000,75,20000};world.layers[0].push_back(t);}
            game.reset(mission,world);game.player.position=game.player.previous={row["player"][0],row["player"][1],row["player"][2]};game.playerHistory.assign(10,game.player.position);game.ticks=row.at("frame").get<int>()*3+1;
            EnemyState enemy;enemy.definition.type=15;enemy.definition.enabled=1;enemy.health=1000;enemy.position=enemy.previous={137,100,299};
            constexpr double radians=3.141592653589793/180;enemy.yaw=row.at("yaw").get<double>()*radians;enemy.drawYaw=113*radians;
            enemy.action=row.at("action");enemy.stateTime=row.at("frame").get<int>()*.1+tickSeconds;enemy.soldierAlert=true;enemy.soldierMoving=row.at("moving");enemy.soldierWalkFrames=7;
            game.enemies.push_back(enemy);
            if(row.at("variant")==3){Projectile p;p.grenade=true;p.position={-1063,100,1099};p.remaining=2;game.projectiles.push_back(p);}
            // Isolated original action call, then all desktop substeps; this is
            // not an input route or a claim of complete live mission acceptance.
            game.updateSoldier(game.enemies[0],world);Campaign restored;restoreCampaignState(restored,campaignState(game));
            const auto& actual=game.enemies[0];
            auto expected=row.at("position");const auto target=actual.nevec.target;
            if(!(std::abs(target.x-expected[0].get<double>())<.001&&std::abs(target.y-expected[1].get<double>())<.001&&std::abs(target.z-expected[2].get<double>())<.001&&
                std::abs(sourceGameWrap(static_cast<float>(actual.yaw/radians)-row.at("angle").get<float>()))<.001&&std::abs(sourceGameWrap(static_cast<float>(actual.drawYaw/radians)-row.at("draw").get<float>()))<.001&&
                actual.nevec.upper==row.at("upper")&&actual.nevec.ending==row.at("ending")&&actual.soldierMoving==row.at("nextMoving")&&actual.nevec.pose==row.at("pose")&&actual.nevec.poseFrame==row.at("poseFrame")))
                throw std::runtime_error("Original moving-soldier state mismatch: "+line+" native="+campaignState(game).at("enemies")[0].dump());
            auto bullet=std::find_if(game.projectiles.begin(),game.projectiles.end(),[](const auto& p){return !p.grenade&&p.owner<0;});
            if((bullet!=game.projectiles.end())!=row.at("shot").get<bool>())throw std::runtime_error("Original moving-soldier fire gate changed: "+line);
            if(bullet!=game.projectiles.end()){const auto& start=bullet->position;auto original=row.at("shotStart");require(std::abs(start.x-original[0].get<double>())<.001&&std::abs(start.y-original[1].get<double>())<.001&&std::abs(start.z-original[2].get<double>())<.001,"Moving-soldier shot did not use original source-step endpoint");}
            for(int substep=0;substep<2;substep++){game.updateSoldier(game.enemies[0],world);restored.updateSoldier(restored.enemies[0],world);require(campaignState(game)==campaignState(restored),"Moving-soldier checkpoint diverged");}
            require(std::abs(game.enemies[0].position.x-target.x)<1e-7&&std::abs(game.enemies[0].position.y-target.y)<1e-7&&std::abs(game.enemies[0].position.z-target.z)<1e-7,"Moving-soldier endpoint not reached after three desktop ticks");
            require(std::abs(game.enemies[0].soldierWalkFrames-row.at("walkFrames").get<double>())<1e-7,"Original moving leg frame counter changed");++count;
        }
        require(count==1872,"Incomplete moving-soldier reference trace");std::cout<<count<<" original moving-soldier actions/turns/fixed steps/poses and exact mid-motion checkpoints matched\n";
    }
};
}
