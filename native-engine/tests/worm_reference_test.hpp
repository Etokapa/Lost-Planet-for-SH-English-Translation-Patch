#pragma once
#include "campaign.hpp"
#include "state_codec.hpp"
#include <sstream>
namespace lp::test {
struct WormReference {
    int actions{},sequences{},contacts{},damages{},effects{},lifecycles{},signals{};std::optional<Campaign> sequenceGame,lifecycleGame,signalGame;
    std::vector<VisualEffect> lastEffects;int lastSounds{},lastSoundIndex{-1};
    bool compare(std::string line){
        if(line.starts_with("wormSignal,")){
            auto original=line;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int enabled,reserved,lifetime,call,flags,dead,remaining;
            if(!(row>>tag>>enabled>>reserved>>lifetime>>call>>flags>>dead>>remaining))throw std::runtime_error("Malformed worm death signal: "+original);
            if(call==0){Mission mission;mission.life=1000;mission.heat=1000;MissionEnemy definition;definition.type=14;definition.life=1000;definition.enabled=enabled;mission.enemies={definition};
                mission.events={{1,20,{1,1,0,0,0,0},0,{}}};mission.triggers={{1,0,4,{1,0,0,0,0,0},lifetime}};
                signalGame.emplace();signalGame->reset(mission,{});signalGame->enemies[0].reservedSpawn=reserved!=0;signalGame->enemies[0].worm.deadSignal=true;}
            if(!signalGame)throw std::runtime_error("Incomplete worm death signal sequence");auto& game=*signalGame;
            if(call==2)game.enemies[0].worm.deadSignal=true;game.eventFlags=0;game.ticks=call*3+1;game.triggers({});
            if(game.eventFlags!=static_cast<std::uint32_t>(flags)||game.enemies[0].worm.deadSignal!=(dead!=0)||game.triggerRemaining[0]!=remaining)throw std::runtime_error("Original worm death signal consumption differs: "+original);
            Campaign restored;decodeCampaignState(restored,encodeCampaignState(game));if(campaignState(restored)!=campaignState(game))throw std::runtime_error("Worm death signal checkpoint differs");++signals;return true;
        }
        if(line.starts_with("wormLifecycle,")){
            auto original=line;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;
            int kind,value,step,life,enabled,reserved,dead,frozen,action,active,serial,ignore,fixed,attacking,walk,pose,poseFrame;Vec3 player,position,target;double yaw,pitch;
            if(!(row>>tag>>kind>>value>>step>>player.x>>player.y>>player.z>>position.x>>position.y>>position.z>>yaw>>pitch>>life>>enabled>>reserved>>dead>>frozen>>action>>active>>serial>>ignore>>fixed>>attacking>>walk>>pose>>poseFrame>>target.x>>target.y>>target.z))throw std::runtime_error("Malformed worm lifecycle: "+original);
            if(step==0){
                Mission mission;mission.life=1000;mission.heat=1000;mission.spawn=player;MissionEnemy definition;definition.type=14;definition.enabled=kind==1||kind==3||kind==4;definition.life=1000;definition.range=1000;definition.position={50,80,-100};mission.enemies={definition};
                mission.events.push_back({0,3,{0,value,0,0,0,0},0,{}});lifecycleGame.emplace();auto& game=*lifecycleGame;game.reset(mission,{});game.firstPerson=true;
                auto& e=game.enemies[0];auto& w=e.worm;e.health=kind==2||kind==3?0:400;e.reservedSpawn=kind==5;e.dead=kind==2||kind==3;e.removed=kind==2;w.deadSignal=kind==2;w.frozen=kind==2;
                w.active=kind==3||kind==4;e.action=kind==0?0:kind==2||kind==3?502:kind==4?501:503;w.serialFrame=kind==0?0:kind==2?10:kind==3?3:7;
                e.position=e.previous={350,100,-400};e.bodyAngles.x=2;e.yaw=e.previousYaw=3.141592653589793/2;w.home={50,100,-100};w.target={250,100,-450};
                w.fixedTarget=kind==1||kind==4||kind==5;w.attacking=kind==4;w.walkTicks=33;w.ignoreBullets=kind==2||kind==3;
                w.visual.motion.pose=w.visual.previousPose=kind==2||kind==3?2:kind==4?1:0;w.visual.motion.poseFrame=w.visual.previousPoseFrame=kind==2?9:kind==3?3:7;
                game.eventChain(0);
            }else{
                if(!lifecycleGame||lifecycleGame->ticks!=(step-1)*3)throw std::runtime_error("Incomplete worm lifecycle sequence");
                auto& game=*lifecycleGame;game.player.position=game.player.previous=player;game.tick({},{});
                Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
                for(int sub=1;sub<3;sub++){game.tick({},{});resumed.tick({},{});if(campaignState(game)!=campaignState(resumed))throw std::runtime_error("Worm lifecycle partial checkpoint differs: "+original);}
            }
            const auto& game=*lifecycleGame;const auto& e=game.enemies[0];const auto& w=e.worm;auto close=[](double a,double b){return std::abs(a-b)<.0001;};
            if(!close(e.position.x,position.x)||!close(e.position.y,position.y)||!close(e.position.z,position.z)||!close(e.yaw*180/3.141592653589793,yaw)||!close(e.bodyAngles.x,pitch)||e.health!=life||e.definition.enabled!=enabled||e.reservedSpawn!=(reserved!=0)||w.deadSignal!=(dead!=0)||w.frozen!=(frozen!=0)||e.action!=action||w.active!=(active!=0)||w.serialFrame!=serial||w.ignoreBullets!=(ignore!=0)||w.fixedTarget!=(fixed!=0)||w.attacking!=(attacking!=0)||w.walkTicks!=walk*3||w.visual.motion.pose!=pose||w.visual.motion.poseFrame!=poseFrame||!close(w.target.x,target.x)||!close(w.target.y,target.y)||!close(w.target.z,target.z))throw std::runtime_error("Original worm enable/reservation lifecycle differs: "+original+" native="+campaignState(game).at("enemies")[0].dump());
            Campaign restored;decodeCampaignState(restored,encodeCampaignState(game));if(campaignState(restored)!=campaignState(game))throw std::runtime_error("Worm lifecycle checkpoint lost retained state");
            ++lifecycles;return true;
        }
        if(line.starts_with("wormEffects,")){
            auto original=line;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int count,sounds,soundIndex;
            if(!(row>>tag>>count>>sounds>>soundIndex)||count!=static_cast<int>(lastEffects.size())||sounds!=lastSounds||soundIndex!=lastSoundIndex)throw std::runtime_error("Original worm effect/sound count differs: "+original);
            for(int i=0;i<count;i++){int type;Vec3 pos;if(!(row>>type>>pos.x>>pos.y>>pos.z))throw std::runtime_error("Malformed worm effect: "+original);
                const auto& effect=lastEffects[i];if(effect.kind!=(type?EffectKind::AkridDissolve:EffectKind::AkridSplash)||std::abs(effect.position.x-pos.x)>.0001||std::abs(effect.position.y-pos.y)>.0001||std::abs(effect.position.z-pos.z)>.0001)throw std::runtime_error("Original worm effect origin differs: "+original);}
            ++effects;return true;
        }
        if(line.starts_with("wormDamage,")){
            auto original=line;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int start,amount,ram,life,request,kills,score,drops,heat,hit;
            if(!(row>>tag>>start>>amount>>ram>>life>>request>>kills>>score>>drops>>heat>>hit))throw std::runtime_error("Malformed worm damage: "+original);
            Mission mission;mission.life=1000;mission.heat=1000;MissionEnemy definition;definition.type=14;definition.enabled=1;definition.life=1000;definition.heat=40;mission.enemies={definition};
            Campaign game;game.reset(mission,{});auto& enemy=game.enemies[0];enemy.health=start;enemy.action=503;
            game.damageEnemy(0,ram?200:amount,true); // Source input is already defence-adjusted hit damage.
            if(enemy.health!=life||enemy.action!=(request?request:503)||game.kills!=kills||game.score!=score||game.heatDrops.size()!=static_cast<size_t>(drops)||(drops&&game.heatDrops[0].amount!=heat*1000)||enemy.hitPending!=(hit!=0))throw std::runtime_error("Original worm damage/death/drop differs: "+original);
            ++damages;return true;
        }
        if(line.starts_with("wormContact,")){
            auto original=line;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;double x,y;int mounted,ignored,defence,hurt,life,suitLife,enemyLife,damage,hit;
            if(!(row>>tag>>x>>y>>mounted>>ignored>>defence>>hurt>>life>>suitLife>>enemyLife>>damage>>hit))throw std::runtime_error("Malformed worm contact: "+original);
            Mission mission;mission.life=1000;mission.heat=1000;mission.spawn={x,y,0};MissionEnemy definition;definition.type=14;definition.enabled=1;definition.life=1000;definition.power[0]=137;definition.defence=defence;mission.enemies={definition};
            Campaign game;game.reset(mission,{});game.player.position=mission.spawn;game.hurtTicks=hurt;auto& enemy=game.enemies[0];enemy.position={};enemy.worm.ignoreBullets=ignored!=0;
            if(mounted){game.vehicles.push_back({});game.vehicles[0].health=4000;game.vehicles[0].owner=0;game.mountedVehicle=0;}
            game.wormContact(enemy,true);
            if(game.health!=life||(mounted?game.vehicles[0].health:4000)!=suitLife||enemy.health!=enemyLife||game.damageTaken!=damage||enemy.hitPending!=(hit!=0))throw std::runtime_error("Original worm contact/ram differs: "+original);
            ++contacts;return true;
        }
        if(line.starts_with("wormSequence,")){
            auto original=line;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int pattern,frame,action,pose,poseFrame,active,serial,ignore,fixed,attacking,height,walk;Vec3 player,position,target;double yaw,pitch;
            if(!(row>>tag>>pattern>>frame>>player.x>>player.y>>player.z>>action>>position.x>>position.y>>position.z>>yaw>>pitch>>pose>>poseFrame>>active>>serial>>ignore>>fixed>>attacking>>height>>walk>>target.x>>target.y>>target.z))throw std::runtime_error("Malformed worm sequence: "+original);
            if(frame==0){Mission mission;mission.life=1000;mission.heat=1000;mission.spawn=player;MissionEnemy definition;definition.type=14;definition.enabled=1;definition.life=1000;definition.range=1000;mission.enemies={definition};sequenceGame.emplace();sequenceGame->reset(mission,{});
                auto& enemy=sequenceGame->enemies[0];enemy.position=enemy.previous={pattern==4?1500.:0.,100,pattern==4?800.:0.};enemy.yaw=enemy.previousYaw=0;enemy.worm.home={0,100,0};}
            if(!sequenceGame||sequenceGame->ticks!=frame*3)throw std::runtime_error("Incomplete worm serial sequence");
            auto& game=*sequenceGame;game.player.position=game.player.previous=player;
            game.tick({},{});Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
            for(int step=1;step<3;step++){game.tick({},{});resumed.tick({},{});if(campaignState(game)!=campaignState(resumed))throw std::runtime_error("Worm sequence checkpoint differs: "+original);}
            const auto& enemy=game.enemies[0];const auto& worm=enemy.worm;auto close=[](double a,double b){return std::abs(a-b)<.0001;};
            if(enemy.action!=action||!close(enemy.position.x,position.x)||!close(enemy.position.y,position.y)||!close(enemy.position.z,position.z)||!close(enemy.yaw*180/3.141592653589793,yaw)||!close(enemy.bodyAngles.x,pitch)||worm.visual.motion.pose!=pose||worm.visual.motion.poseFrame!=poseFrame||worm.active!=(active!=0)||worm.serialFrame!=serial||worm.ignoreBullets!=(ignore!=0)||worm.fixedTarget!=(fixed!=0)||worm.attacking!=(attacking!=0)||worm.heightReady!=(height!=0)||worm.walkTicks!=walk*3||!close(worm.target.x,target.x)||!close(worm.target.y,target.y)||!close(worm.target.z,target.z))throw std::runtime_error("Original worm serial order/action differs: "+original+" native="+campaignState(game).at("enemies")[0].dump());
            ++sequences;return true;
        }
        if(!line.starts_with("wormAction,"))return false;auto original=line;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);
        std::string tag;int action,frame,bearing,fixed,prior,ground,pitch,playerY,pose,poseFrame,active,serial,ignore,nextFixed,attacking,height,walk,enabled,frozen;Vec3 position;double yaw,outPitch;
        if(!(row>>tag>>action>>frame>>bearing>>fixed>>prior>>ground>>pitch>>playerY>>position.x>>position.y>>position.z>>yaw>>outPitch>>pose>>poseFrame>>active>>serial>>ignore>>nextFixed>>attacking>>height>>walk>>enabled>>frozen))throw std::runtime_error("Malformed original worm action: "+original);
        CollisionWorld world;if(ground==1){CollisionTriangle floor;floor.vertices={Vec3{-1000,75,-1000},Vec3{1000,75,-1000},Vec3{0,75,1000}};floor.expanded=floor.vertices;floor.normal={0,4096,0};floor.minimum={-1000,75,-1000};floor.maximum={1000,75,1000};world.layers[0].push_back(floor);}
        // The reference supplies a fixed player, not a player-physics callback.
        // Bound the wall around the worm so it cannot depenetrate that player.
        auto wall=[&](int layer,double z){CollisionTriangle triangle;triangle.vertices={Vec3{-100,-1000,z},Vec3{100,-1000,z},Vec3{0,2000,z}};triangle.expanded=triangle.vertices;triangle.normal={0,0,4096};triangle.minimum={-100,-1000,z};triangle.maximum={100,2000,z};world.layers[layer].push_back(triangle);};
        if(ground==2||ground==4)wall(2,-10);if(ground==3||ground==4)wall(4,-5);
        float px=bearing==90?500.f:bearing== -90?-500.f:bearing==37?350.f:0.f,pz=bearing==0?500.f:bearing==180?-500.f:bearing==37?470.f:0.f;
        Mission mission;mission.life=1000;mission.heat=1000;mission.spawn={px,static_cast<double>(playerY),-pz};MissionEnemy definition;definition.type=14;definition.enabled=1;definition.life=1000;definition.range=1000;mission.enemies={definition};
        Campaign game;game.reset(mission,world);game.firstPerson=true;game.player.position=mission.spawn;
        auto& enemy=game.enemies[0];enemy.position=enemy.previous={0,100,0};enemy.bodyAngles.x=pitch;enemy.yaw=fixed?3.141592653589793/2:0;enemy.action=action;enemy.dead=action==502;
        auto& worm=enemy.worm;worm.home={px*1.2f,100,-pz*1.2f};worm.target=worm.home;worm.generatorPosition={100,200,-300};worm.walkTicks=15;worm.fixedTarget=fixed!=0;worm.active=true;worm.serialFrame=frame;worm.visual.motion.poseFrame=prior;
        game.tick(world,{});Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
        for(int step=1;step<3;step++){game.tick(world,{});resumed.tick(world,{});if(campaignState(game)!=campaignState(resumed))throw std::runtime_error("Worm action mid-step checkpoint differs: "+original);}
        auto close=[](double a,double b){return std::abs(a-b)<.0001;};
        if(!close(enemy.position.x,position.x)||!close(enemy.position.y,position.y)||!close(enemy.position.z,position.z)||!close(enemy.yaw*180/3.141592653589793,yaw)||!close(enemy.bodyAngles.x,outPitch)||worm.visual.motion.pose!=pose||worm.visual.motion.poseFrame!=poseFrame||worm.active!=(active!=0)||worm.serialFrame!=serial||worm.ignoreBullets!=(ignore!=0)||worm.fixedTarget!=(nextFixed!=0)||worm.attacking!=(attacking!=0)||worm.heightReady!=(height!=0)||worm.walkTicks!=walk*3||enemy.definition.enabled!=enabled||worm.frozen!=(frozen!=0))throw std::runtime_error("Original worm action differs: "+original+" native="+campaignState(game).at("enemies")[0].dump());
        auto displayed=enemy.animation(1);if(displayed.first!=pose||!close(displayed.second,poseFrame))throw std::runtime_error("Worm renderer endpoint differs: "+original);
        lastEffects.clear();for(const auto& effect:game.effects.active)if(effect.kind==EffectKind::AkridSplash||effect.kind==EffectKind::AkridDissolve)lastEffects.push_back(effect);
        lastSounds=0;lastSoundIndex=-1;for(auto cue:game.cues)if(cue.kind==Cue::SpiderDeath){++lastSounds;lastSoundIndex=15;}else if(cue.kind==Cue::SourceEffect){++lastSounds;lastSoundIndex=cue.weapon;}
        ++actions;return true;
    }
};
}
