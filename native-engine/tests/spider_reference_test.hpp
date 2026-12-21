#pragma once
#include "campaign.hpp"
#include "state_codec.hpp"
#include "source_collision.hpp"
#include <algorithm>
#include <sstream>
namespace lp::test {
struct SpiderReference {
    int actions{},sequences{},noops{},generators{},contacts{},deaths{},deathSequences{},surfaceSamples{},surfaceActions{};
    std::array<std::optional<Campaign>,2> entering;
    std::array<std::array<std::optional<Campaign>,2>,2> dying;
    static CollisionWorld world(int mode){
        CollisionWorld result;
        if(mode){CollisionTriangle floor;floor.vertices={Vec3{-20000,75.75,-20000},Vec3{20000,75.75,-20000},Vec3{0,75.75,20000}};floor.expanded=floor.vertices;floor.normal={0,4096,0};floor.minimum={-20000,75.75,-20000};floor.maximum={20000,75.75,20000};result.layers[0].push_back(floor);}
        if(mode==2){CollisionTriangle wall;wall.vertices={Vec3{-20000,-20000,-10},Vec3{20000,-20000,-10},Vec3{0,20000,-10}};wall.expanded=wall.vertices;wall.normal={0,0,4096};wall.minimum={-20000,-20000,-10};wall.maximum={20000,20000,-10};result.layers[4].push_back(wall);}
        return result;
    }
    static Mission source(int surface=10,int range=1000){
        Mission mission;mission.life=100000;mission.heat=1000;mission.yaw=180;mission.footOffset=7;mission.spawn={0,100,-500};mission.weapons[0].type=mission.weapons[1].type=-1;
        MissionEnemy enemy;enemy.type=10;enemy.life=1000;enemy.enabled=1;enemy.range=range;enemy.speed=20;enemy.direction=surface;enemy.yaw=180;enemy.position={0,100,0};mission.enemies.push_back(enemy);return mission;
    }
    static CollisionWorld queryWorld(int pattern){
        CollisionWorld terrain;int count=pattern==0?0:pattern==3||pattern==4?2:1;
        for(int i=0;i<count;i++){
            auto triangle=world(1).layers[0][0];int kind=pattern==3?i:pattern==4?1-i:pattern==2?1:pattern==5?2:0;
            for(auto& vertex:triangle.vertices)vertex.y=kind==1?300:75;triangle.expanded=triangle.vertices;
            triangle.normal=kind==1?Vec3{64,5760,128}:kind==2?Vec3{64,0,128}:Vec3{0,4096,0};terrain.layers[0].push_back(triangle);
        }return terrain;
    }
    static void partner(Campaign& game,const CollisionWorld& terrain){
        game.enableCoop(terrain);game.actor(0).player.position=game.actor(0).player.previous={30000,0,30000};game.actor(1).player.position=game.actor(1).player.previous={0,100,-500};
    }
    bool compare(std::string line){
        if(!line.starts_with("spiderSurfaceAction,")&&!line.starts_with("groundSurface,")&&!line.starts_with("spiderAction,")&&!line.starts_with("spiderDeath,")&&!line.starts_with("spiderDeathSequence,")&&!line.starts_with("spiderSequence,")&&!line.starts_with("spiderNoop,")&&!line.starts_with("spiderGenerator,")&&!line.starts_with("smallAkridContact,"))return false;
        auto require=[&](bool value,const char* message){if(!value)throw std::runtime_error(std::string(message)+": "+line);};
        std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;row>>tag;
        if(tag=="spiderSurfaceAction"){
            int action,pattern;double z,y;Vec3 angles;require(static_cast<bool>(row>>action>>pattern>>z>>y>>angles.x>>angles.y>>angles.z),"Malformed spider surface action");
            auto terrain=queryWorld(pattern);
            for(int target:{0,1}){
                Campaign game;game.reset(source(),terrain);if(target)partner(game,terrain);game.ticks=300;auto& enemy=game.enemies[0];enemy.action=action;
                enemy.position=enemy.previous={30.9f,-600,-static_cast<float>(z)};enemy.spider.stopped=true;enemy.spider.stopFrames=7;enemy.spider.walkCount=5;
                game.tick(terrain,{},{});Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
                for(int step=0;step<2;step++){game.tick(terrain,{},{});resumed.tick(terrain,{},{});require(campaignState(game)==campaignState(resumed),"Spider surface checkpoint differs");}
                require(enemy.position.y==y&&enemy.spider.angles.x==angles.x&&enemy.spider.angles.z==angles.z&&std::abs(std::remainder(enemy.yaw-angles.y*3.141592653589793/180,2*3.141592653589793))<1e-6,"Spider walking floor-query Z/angle output differs");
            }++surfaceActions;
        }else if(tag=="groundSurface"){
            int pattern,ceiling,found;double x,z,y;Vec3 angles;
            require(static_cast<bool>(row>>pattern>>x>>z>>ceiling>>found>>y>>angles.x>>angles.y>>angles.z),"Malformed original ground surface");
            auto terrain=queryWorld(pattern);
            auto actual=sourceGroundSurface(terrain,{x,123,z},ceiling);
            require(actual.height.has_value()==(found!=0)&&actual.height.value_or(123)==y,"Original angle-query height/ceiling differs");
            auto direction=actual.angles.value_or(Vec3{11,22,33});
            require(direction.x==angles.x&&direction.y==angles.y&&direction.z==angles.z,"Original last-triangle angle output differs");++surfaceSamples;
        }else if(tag=="spiderDeathSequence"){
            int mode,frame,pose,sample,enabled,frozen,serial,sound,count,type,splashSample;Vec3 splash;
            require(static_cast<bool>(row>>mode>>frame>>pose>>sample>>enabled>>frozen>>serial>>sound>>count>>type>>splashSample>>splash.x>>splash.y>>splash.z),"Malformed serial spider death");
            auto terrain=world(mode);
            for(int target:{0,1}){
                auto& holder=dying.at(mode).at(target);
                if(frame==0){holder.emplace();holder->reset(source(),terrain);if(target)partner(*holder,terrain);holder->ticks=300;
                    holder->enemies[0].position=holder->enemies[0].previous={0,100,0};
                    holder->actor(target).player.yaw=holder->actor(target).player.previousYaw=3.141592653589793;
                    require(holder->damageEnemy(0,10000),"Serial spider fatal hit rejected");holder->cues.clear();}
                auto& game=*holder;
                game.tick(terrain,{},{});Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
                for(int step=0;step<2;step++){game.tick(terrain,{},{});resumed.tick(terrain,{},{});require(campaignState(game)==campaignState(resumed),"Serial spider death checkpoint differs");}
                const auto& enemy=game.enemies[0];const auto& motion=enemy.spider.visual.motion;
                require(motion.pose==pose&&motion.poseFrame==sample&&enemy.definition.enabled==enabled&&enemy.spider.serialFrame==serial&&frozen==(serial>=22),"Serial spider death pose/removal differs");
                int calls=static_cast<int>(std::count_if(game.cues.begin(),game.cues.end(),[](auto cue){return cue.kind==Cue::SpiderDeath;}));
                require(calls==sound&&static_cast<int>(game.effects.active.size())==count,"Serial spider sound/splash lifetime differs");
                if(count){const auto& effect=game.effects.active[0];auto rectangle=effectSprite(effect.kind,effect.age);
                    require(effect.kind==(type==0?EffectKind::AkridSplash:EffectKind::AkridDissolve)&&effect.position.x==splash.x&&effect.position.y==splash.y&&effect.position.z==splash.z,"Serial spider splash root/retention differs");
                    int atlasFrame=splashSample+(type==1?1:0);
                    require(rectangle.u==2+64*(atlasFrame%4)&&rectangle.v==(type==1?66:2)+64*(atlasFrame/4),"Serial spider splash animation differs");}
            }
            ++deathSequences;
        }else if(tag=="spiderDeath"){
            int frame,mode,height,surface,pose,sample,active,enabled,dead,frozen,ignored,serial,sound,count,type;double y;Vec3 splash;
            require(static_cast<bool>(row>>frame>>mode>>height>>surface>>y>>pose>>sample>>active>>enabled>>dead>>frozen>>ignored>>serial>>sound>>count>>type>>splash.x>>splash.y>>splash.z),"Malformed spider death sample");
            auto terrain=world(mode);auto mission=source(surface);
            for(int target:{0,1}){
                Campaign game;game.reset(mission,terrain);if(target)partner(game,terrain);game.ticks=300;
                game.actor(target).player.yaw=game.actor(target).player.previousYaw=3.141592653589793;
                auto& enemy=game.enemies[0];enemy.position=enemy.previous={0,static_cast<double>(height),0};
                require(game.damageEnemy(0,10000),"Spider death did not accept a normal fatal hit");game.cues.clear();
                enemy.spider.serialFrame=frame;enemy.spider.surface=surface;
                game.tick(terrain,{},{});Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
                for(int i=0;i<2;i++){game.tick(terrain,{},{});resumed.tick(terrain,{},{});require(campaignState(game)==campaignState(resumed),"Spider death mid-step checkpoint differs");}
                const auto& motion=enemy.spider.visual.motion;
                require(std::abs(enemy.position.y-y)<1e-5&&motion.pose==pose&&motion.poseFrame==sample&&motion.ending==!active&&enemy.definition.enabled==enabled&&enemy.removed==!enabled&&enemy.spider.serialFrame==serial&&enemy.spider.ignoreBullets==(ignored!=0),"Spider death source state differs");
                require(dead==!enabled&&frozen==(enemy.spider.serialFrame>=22),"Spider dead/freeze transition differs");
                int calls=static_cast<int>(std::count_if(game.cues.begin(),game.cues.end(),[](auto cue){return cue.kind==Cue::SpiderDeath;}));
                require(calls==sound&&static_cast<int>(game.effects.active.size())==count,"Spider source death sound/splash count differs");
                if(count){const auto& effect=game.effects.active[0];require(effect.kind==(type==0?EffectKind::AkridSplash:EffectKind::AkridDissolve)&&std::abs(effect.position.x-splash.x)<1e-5&&std::abs(effect.position.y-splash.y)<1e-5&&std::abs(effect.position.z-splash.z)<1e-5,"Spider source death splash origin differs");}
                if(enabled){auto display=enemy.animation(1);require(display.first==pose&&std::abs(display.second-sample)<1e-7,"Spider death presentation endpoint differs");}
            }
            ++deaths;
        }else if(tag=="spiderAction"){
            int action,frame,mode,range,stop,surface,root,upper,pose,sample,active,serial,ignored,stopped,stopCount,walk,fixed;std::uint64_t seed,rng;Vec3 endpoint,angles;
            require(static_cast<bool>(row>>action>>frame>>mode>>range>>stop>>surface>>seed>>root>>endpoint.x>>endpoint.y>>endpoint.z>>upper>>pose>>sample>>active>>serial>>ignored>>stopped>>stopCount>>walk>>fixed>>rng>>angles.x>>angles.y>>angles.z),"Malformed original spider action");
            auto terrain=world(mode);auto mission=source(surface,range);
            for(int target:{0,1}){
                Campaign game;game.reset(mission,terrain,seed);if(target)partner(game,terrain);game.ticks=300;
                auto& enemy=game.enemies[0];enemy.position=enemy.previous={0,100,0};enemy.action=action;enemy.stateTime=frame*.1;
                auto& spider=enemy.spider;spider.serialFrame=frame;spider.stopped=stop!=0;spider.stopFrames=7;spider.stopCount=stop==2?7:0;spider.walkCount=5;spider.visual.motion.poseFrame=3;
                if(root)spider.generatorPosition={100,100,-200};
                game.tick(terrain,{},{});Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
                for(int i=0;i<2;i++){game.tick(terrain,{},{});resumed.tick(terrain,{},{});require(campaignState(game)==campaignState(resumed),"Spider mid-source checkpoint differs");}
                const auto& motion=spider.visual.motion;
                require(std::abs(enemy.position.x-endpoint.x)<1e-5&&std::abs(enemy.position.y-endpoint.y)<1e-5&&std::abs(enemy.position.z-endpoint.z)<1e-5,"Spider source motion/height endpoint differs");
                require(motion.upper==upper&&motion.pose==pose&&motion.poseFrame==sample&&motion.ending==!active&&spider.serialFrame==serial&&spider.ignoreBullets==(ignored!=0),"Spider source pose/serial/active/ignore state differs");
                require(spider.stopped==(stopped!=0)&&spider.stopCount==stopCount&&spider.walkCount==walk&&spider.fixedTarget==(fixed!=0),"Spider source pause/target counters differ");
                require(game.rng==rng,"Spider movement RNG consumption differs");
                require(std::abs(std::remainder(enemy.yaw-angles.y*3.141592653589793/180,2*3.141592653589793))<1e-6&&spider.angles.x==angles.x&&spider.angles.z==angles.z,"Spider source body angles differ");
                auto display=enemy.animation(1);require(display.first==pose&&std::abs(display.second-sample)<1e-7,"Spider source presentation endpoint differs");
            }
            ++actions;
        }else if(tag=="spiderSequence"){
            int root,frame,sample,active;Vec3 endpoint;require(static_cast<bool>(row>>root>>frame>>endpoint.x>>endpoint.y>>endpoint.z>>sample>>active),"Malformed spider sequence");
            CollisionWorld empty;if(frame==0){entering.at(root).emplace();auto& game=*entering[root];game.reset(source(),empty);game.ticks=300;game.enemies[0].action=104;if(root)game.enemies[0].spider.generatorPosition={100,100,-200};}
            auto& game=*entering.at(root);for(int i=0;i<3;i++)game.tick(empty,{});const auto& enemy=game.enemies[0];
            require(std::abs(enemy.position.x-endpoint.x)<1e-5&&std::abs(enemy.position.y-endpoint.y)<1e-5&&std::abs(enemy.position.z-endpoint.z)<1e-5&&enemy.spider.visual.motion.poseFrame==sample&&enemy.spider.visual.motion.ending==!active,"Serial spider emergence differs");++sequences;
        }else if(tag=="spiderNoop"){
            int ignored,serial,pose,sample,nextIgnore;require(static_cast<bool>(row>>ignored>>serial>>pose>>sample>>nextIgnore),"Malformed spider no-op");
            CollisionWorld empty;Campaign game;game.reset(source(12),empty);game.ticks=300;auto& enemy=game.enemies[0];enemy.action=105;enemy.spider.serialFrame=7;enemy.spider.ignoreBullets=ignored!=0;enemy.spider.visual.motion.pose=3;enemy.spider.visual.motion.poseFrame=4;
            for(int i=0;i<3;i++)game.tick(empty,{});
            require(enemy.position.x==0&&enemy.position.y==100&&enemy.position.z==0&&enemy.spider.serialFrame==serial&&enemy.spider.visual.motion.pose==pose&&enemy.spider.visual.motion.poseFrame==sample&&enemy.spider.ignoreBullets==(nextIgnore!=0)&&!enemy.spider.visual.motion.ending,"Original case-105 no-op/latch differs");++noops;
        }else if(tag=="spiderGenerator"){
            int frame,surface,occupied;require(static_cast<bool>(row>>frame>>surface>>occupied),"Malformed original generator row");
            auto mission=source();mission.spawn={5000,100,5000};mission.enemies.clear();MissionEnemy generator;generator.type=12;generator.life=1000;generator.enabled=1;generator.cycle=5;generator.direction=surface;generator.position={100,100,-200};mission.enemies.push_back(generator);
            for(int i=1;i<=2;i++){MissionEnemy child;child.type=10;child.life=500;child.enabled=occupied>=i;child.parent=0;child.position={900.+i*100,100,-400};mission.enemies.push_back(child);}
            CollisionWorld empty;Campaign game;game.reset(mission,empty);game.ticks=frame*3;for(int i=1;i<=2;i++){game.enemies[i].health=20;game.enemies[i].spider.stopped=true;game.enemies[i].spider.stopFrames=7;game.enemies[i].spider.stopCount=4;}
            game.tick(empty,{});
            for(int i=1;i<=2;i++){
                int enabled,life,request,count;require(static_cast<bool>(row>>enabled>>life>>request>>count),"Missing original generator child");const auto& child=game.enemies[i];
                require(child.definition.enabled==enabled&&child.health==life&&child.spider.stopCount==count,"Original generator slot/HP/counter reuse differs");
                if(request)require(child.action==request&&child.spider.surface==surface&&child.spider.generatorPosition.x==100&&child.spider.generatorPosition.y==100&&child.spider.generatorPosition.z==-200,"Original generator forced action/root/surface differs");
                else require(child.spider.generatorPosition.x==0&&child.spider.generatorPosition.z==0,"Generator reused an occupied/wrong-phase child");
            }
            ++generators;
        }else{
            int type,action,pose,mounted,ignored,health,vehicleLife,enemyLife,damage,ram;double x,y;
            require(static_cast<bool>(row>>type>>action>>pose>>x>>y>>mounted>>ignored>>health>>vehicleLife>>enemyLife>>damage>>ram),"Malformed original small-Akrid contact");
            for(int players:{1,2}){
                auto mission=source();mission.life=1000;mission.spawn={x,y,0};auto& definition=mission.enemies[0];definition.type=type;definition.position={};definition.life=500;definition.defence=1000;definition.power[0]=137;definition.power[1]=53;
                if(mounted)for(int id=0;id<players;id++){MissionVehicle vehicle;vehicle.type=1;vehicle.life=1000;vehicle.heat=1000;vehicle.position=mission.spawn;mission.vehicles.push_back(vehicle);}
                CollisionWorld empty;Campaign game;game.reset(mission,empty);if(players==2)game.enableCoop(empty);
                for(int id=0;id<players;id++){auto& player=game.actor(id);player.player.position=player.player.previous=mission.spawn;if(mounted){player.mountedVehicle=id;game.vehicles[id].owner=id;}}
                auto& enemy=game.enemies[0];enemy.action=action;enemy.spider.ignoreBullets=ignored!=0;enemy.spider.serialFrame=pose==3?12:0;enemy.spider.visual.motion.pose=pose;
                game.tick(empty,{},{});
                for(int id=0;id<players;id++)require(game.actor(id).health==health&&game.actor(id).damageTaken==damage&&(!mounted||game.vehicles[id].health==vehicleLife),"Small-Akrid independent contact resources differ");
                require(enemy.health==enemyLife&&enemyLife==(ram?300:500),"Original fixed ram damage/defence bypass or per-room single hit differs");
                Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));for(int i=0;i<2;i++){game.tick(empty,{},{});resumed.tick(empty,{},{});require(campaignState(game)==campaignState(resumed),"Small-Akrid contact checkpoint differs");}
            }
            ++contacts;
        }
        return true;
    }
};
}
