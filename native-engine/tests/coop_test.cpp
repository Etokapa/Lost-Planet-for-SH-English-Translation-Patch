#include "campaign.hpp"
#include "state_codec.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
lp::CollisionWorld flat(){lp::CollisionWorld world;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};floor.minimum={-10000,0,-10000};floor.maximum={10000,0,10000};world.layers[0].push_back(floor);return world;}
lp::Mission source(){lp::Mission mission;mission.life=1000;mission.heat=500;mission.yaw=180;mission.weapons={lp::MissionWeapon{0,600},lp::MissionWeapon{-1}};mission.grenades=5;return mission;}
int main(int argc,char** argv){try{
    if(argc==2){
        const std::filesystem::path root=argv[1];const auto manifest=lp::readJson(root/"manifest.json");
        const auto path=[&](const std::string& key){return root/lp::assetByKey(manifest.at("assets"),key).at("file").get<std::string>();};
        auto finale=lp::Mission::decode(lp::readBinary(path("mission.jar!/mis_8_6.mdt")));
        auto world=lp::CollisionWorld::decode(lp::readBinary(path("stage.jar!/stage"+std::to_string(finale.map+1)+"Area1.elv")));
        lp::Campaign game;game.reset(finale,world);game.initializeMissionEntities(world);game.missionKey="8-6";game.enableCoop(world);
        game.testing.invincible=game.actor(1).testing.invincible=true;
        auto place=[&](int seat,lp::Vec3 position){
            auto& pilot=game.actor(seat).player;
            pilot.position=pilot.previous=pilot.attempted=position;
            pilot.grounded=true;
        };
        auto run=[&](int updates){
            for(int i=0;i<updates;++i){
                if(game.phase==lp::CampaignPhase::Dialogue)game.acknowledge();
                game.tick(world,{},{});
            }
        };
        place(0,finale.objects[1].position);place(1,finale.enemies[2].position);run(1);
        check(game.phase==lp::CampaignPhase::Dialogue&&game.triggerRemaining[2]==0,"8-6 radio hint waited for both players");
        run(12);
        for(int i:{1,3,4,5})check(game.damageEnemy(i,100000,true),"8-6 first wave enemy didn't take damage");
        for(int i=0;i<90;++i){place(1,finale.enemies[2].position);run(1);}
        check((game.eventFlags&15)==15&&game.enemies[2].definition.enabled&&!game.enemies[2].reservedSpawn,"A partner near spawn blocked the 8-6 second wave");
        for(int i:{2,6,7,8}){lp::Campaign::ActorScope shooter(game,1);check(game.damageEnemy(i,100000,true),"8-6 second wave enemy didn't take guest damage");}
        for(int i=0;i<90;++i){place(0,finale.enemies[0].position);run(1);}
        check((game.eventFlags&255)==255&&game.enemies[0].definition.enabled&&!game.enemies[0].reservedSpawn,"A partner near spawn blocked Bandero");
        check(game.damageEnemy(0,100000,true),"Bandero didn't take damage");run(115);
        check(game.missionCompleted&&game.phase==lp::CampaignPhase::Success,"8-6 boss death did not finish co-op mission");
        std::cout<<"Authored co-op 8-6: radio, both waves, Bandero and mission success passed\n";
    }
    auto world=flat();auto mission=source();lp::Campaign game;game.reset(mission,world);game.enableCoop(world);
    auto first=game.player.position,second=game.actor(1).player.position;game.tick(world,{},lp::CampaignInput{1,0,0});
    check(game.ticks==1&&game.player.position.z==first.z&&game.actor(1).player.position.z<second.z,"World advanced twice or guest movement altered host");
    game.actor(1).heat=700000;game.actor(1).rounds=10;check(game.heat!=game.actor(1).heat&&game.rounds==600,"Player resources are shared");
    for(int activator:{0,1}){
        auto postMission=source();postMission.objects.push_back({1,50,1,0,0,{0,0,0}});
        lp::Campaign shared;shared.reset(postMission,world);shared.enableCoop(world);
        shared.heat=500000;shared.actor(1).heat=700000;
        auto noReward=shared;
        auto& post=shared.posts.at(0);post.rising=true;post.raiseTicks=71;post.owner=post.activator=activator;
        shared.tick(world,{},{});noReward.tick(world,{},{});
        check(shared.heat-noReward.heat==200000&&shared.actor(1).heat-noReward.actor(1).heat==200000&&post.active&&post.owner==activator,
              "Data Post did not award 200 T-ENG to each player while retaining activation credit");
        shared.tick(world,{},{});noReward.tick(world,{},{});
        check(shared.heat-noReward.heat==200000&&shared.actor(1).heat-noReward.actor(1).heat==200000,"Completed Data Post repeated the reward");
    }
    game.actor(1).player.position=game.player.position;game.actor(1).health=0;int heat=game.heat;
    game.tick(world,lp::CampaignInput{0,0,0,0,lp::Pickup},{});
    check(game.ticks==2&&game.actor(1).health==1000&&game.actor(1).heat==300000&&game.heat==heat,"Single-press revival charged resources between source frames");
    check(game.reviveTicks==66&&game.actor(1).recoverTicks==59&&game.playerAnimation(0).upper.action==41,"Reviver kneel/target recovery states missing");
    {lp::Campaign::ActorScope guest(game,1);check(game.playerAnimation(0).upper.action==32,"Revived partner remains in dead pose");}
    check(game.activeActor()==0,"Actor context leaked after guest inspection");
    for(int i=0;i<70;i++)game.tick(world,{},{});auto previous=game.actor(1).player.position;
    game.tick(world,{},lp::CampaignInput{1,0,0});check(game.actor(1).player.position.z<previous.z,"Revived partner cannot move after recovery");
    {lp::Campaign down;down.reset(mission,world);down.enableCoop(world);down.actor(1).health=0;down.actor(1).heat=123000;auto body=down.actor(1).player.position;
        for(int i=0;i<3000;i++)down.tick(world,{},lp::CampaignInput{1,1,1,lp::Attack|lp::Grenade,lp::Pickup|lp::Confirm});
        check(down.phase==lp::CampaignPhase::Playing&&down.actor(1).health==0&&down.actor(1).heat==123000&&down.actor(1).shots==0&&
            down.actor(1).player.position.x==body.x&&down.actor(1).player.position.z==body.z,"Downed player bled out, moved, attacked or self-revived");}
    game.health=0;game.tick(world,{},{});check(game.phase==lp::CampaignPhase::Playing,"One incapacitated player failed mission");
    game.actor(1).health=0;game.tick(world,{},{});check(game.phase==lp::CampaignPhase::Failed,"Both incapacitated players did not fail mission");
    auto confirm=lp::CampaignInput{0,0,0,0,lp::Confirm};
    game.tick(world,{},confirm);check(game.phase==lp::CampaignPhase::Failed&&!game.coopDebrief,"Guest skipped the host's score screen");
    game.tick(world,confirm,{});check(game.phase==lp::CampaignPhase::Failed&&game.coopDebrief,"Downed host could not open failure debrief");
    game.tick(world,confirm,{});check(game.phase==lp::CampaignPhase::Menu,"Downed host could not leave the failure debrief");
    for(bool friendly:{false,true}){
        game.reset(mission,world);game.enableCoop(world);game.friendlyFire=friendly;game.actor(1).player.position=game.actor(1).player.previous={0,0,-400};
        game.tick(world,lp::CampaignInput{0,0,0,0,lp::Attack},{});for(int i=0;i<9;i++)game.tick(world,{},{});
        check(game.actor(1).health==(friendly?910:1000),"Friendly Fire toggle did not govern partner bullet damage");
        if(friendly){
            check(std::any_of(game.cues.begin(),game.cues.end(),[](const auto& cue){return cue.kind==lp::Cue::Damage&&cue.actor==1;}),
                  "Guest damage must carry the guest actor ID for local vibration routing");
        }
    }
    mission.pickups.push_back({1,10,{0,0,0}});game.reset(mission,world);game.enableCoop(world);game.pickupOrSwap();
    check(!game.pickups[0].enabled&&game.actor(1).pickups[0].enabled,"Host pickup consumed guest pickup");
    {lp::Campaign::ActorScope guest(game,1);check(game.pickupOrSwap(),"Guest could not independently collect pickup");}
    mission.vehicles.push_back({0,4000,500,0,0,0,{0,0,0}});game.reset(mission,world);game.enableCoop(world);check(game.mountOrExit(),"Host failed to mount");
    {lp::Campaign::ActorScope guest(game,1);check(!game.mountOrExit(),"Both players occupied the same suit");}
    game.reset(mission,world);game.enableCoop(world);
    {lp::Campaign::ActorScope guest(game,1);check(game.mountOrExit(),"Guest suit entry failed");game.damagePlayer(5000);}
    for(int tick=0;tick<39;tick++)game.tick(world,{},{});
    check(game.phase==lp::CampaignPhase::Playing&&game.actor(1).health==1000&&game.actor(1).mountedVehicle<0&&game.vehicles[0].owner<0,"Guest suit destruction did not eject a living pilot");
    {lp::Campaign::ActorScope guest(game,1);game.damagePlayer(5000);}
    game.tick(world,lp::CampaignInput{0,0,0,0,lp::Pickup},{});
    check(game.actor(1).health==1000&&game.actor(1).heat==300000&&game.actor(1).recoverTicks>0,"Partner could not revive an ejected pilot after separate on-foot death");
    auto required=mission;required.triggers.push_back({0,0,7,{0,0,0,0,0,0},1});
    game.reset(required,world);game.enableCoop(world);check(game.vehicles.size()==2,"Mandatory single suit was not duplicated for co-op");
    check(game.mountOrExit(),"Host could not mount mandatory suit");
    game.actor(1).player.position=game.vehicles[1].position;
    {lp::Campaign::ActorScope guest(game,1);check(game.mountOrExit()&&game.mountedVehicle==1,"Guest could not mount independent mandatory suit");}
    {
        auto entry=required;entry.events.push_back({0,2,{1,0,0,0,0,0},0,{}});
        game.reset(entry,world);game.enableCoop(world);game.health=0;
        // Only the duplicate is in the guest's 300-unit pickup range. Neither
        // pre-mark entry nor let the host enter the authored suit first.
        auto position=game.vehicles[1].position;position.x+=200;
        game.actor(1).player.position=game.actor(1).player.previous=position;
        lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(game));
        auto pickup=lp::CampaignInput{0,0,0,0,lp::Pickup};game.tick(world,{},pickup);restored.tick(world,{},pickup);
        check(game.actor(1).mountedVehicle==1&&game.vehicles[1].entered&&!game.vehicles[0].entered,"Guest-only suit fixture did not enter the duplicate independently");
        check(game.missionCompleted,"Guest entering mandatory duplicate did not activate the authored suit objective");
        check(lp::campaignState(game)==lp::campaignState(restored),"Checkpoint lost mandatory duplicate trigger semantics");
        // A different authored suit must never count as entering suit zero.
        entry.vehicles.push_back(entry.vehicles[0]);entry.vehicles[1].position.x+=1000;
        game.reset(entry,world);game.enableCoop(world);game.actor(1).player.position=game.vehicles[1].position;
        game.tick(world,{},pickup);
        check(game.actor(1).mountedVehicle==1&&!game.missionCompleted,"Unrelated authored suit incorrectly activated suit-zero objective");
    }
    auto area=source();area.objects.push_back({4,50,1,0,0,{0,0,0}});
    area.events.push_back({0,2,{1,0,0,0,0,0},0,{}});area.triggers.push_back({0,0,7,{1,0,0,0,0,0},1});
    game.reset(area,world);game.enableCoop(world);game.actor(1).player.position={2000,0,0};game.actor(1).health=0;game.actor(1).heat=123000;
    for(int step=0;step<149;step++)game.tick(world,{},{});
    check(!game.missionCompleted&&game.areaWaitTicks[0]==149&&game.actor(1).player.position.x==2000,"Co-op area wait did not last five seconds");
    game.actor(1).vehicleVerticalTicks=2;game.actor(1).vehicleVerticalStep=-100;game.actor(1).vehicleVerticalTarget=1234;
    game.tick(world,{},{});check(game.missionCompleted&&game.actor(1).health==0&&game.actor(1).heat==123000,"Area transfer revived or changed downed partner resources");
    check(game.actor(1).vehicleVerticalTicks==0&&game.actor(1).vehicleVerticalStep==0&&game.actor(1).vehicleVerticalTarget==game.actor(1).player.position.y,
        "Area transfer retained the old body's in-flight height plan");
    check(std::hypot(game.actor(1).player.position.x-game.player.position.x,game.actor(1).player.position.z-game.player.position.z)<=121,"Area transfer did not move partner safely");
    game.reset(area,world);game.enableCoop(world);game.actor(1).player.position={2000,0,0};
    for(int step=0;step<30;step++)game.tick(world,{},{});game.player.position={-2000,0,0};game.tick(world,{},{});
    check(game.areaWaitTicks[0]==0&&!game.missionCompleted,"Leaving area did not cancel transfer wait");
    mission=source();lp::MissionEnemy enemy;enemy.type=10;enemy.life=500;enemy.enabled=1;enemy.position={0,0,-700};mission.enemies.push_back(enemy);
    mission.events.push_back({0,2,{1,0,0,0,0,0},0,{}});mission.triggers.push_back({0,0,4,{5,0,0,0,0,0},1});
    for(int fps:{30,60,144,1000}){
        game.reset(mission,world);game.enableCoop(world);game.player.position=game.player.previous={-2000,0,0};game.actor(1).player.position=game.actor(1).player.previous={0,0,0};
        game.health=0; // Guest must complete the objective while the host is already down.
        lp::Clock clock;for(int frame=0;frame<fps*10&&game.phase==lp::CampaignPhase::Playing;frame++)for(int steps=clock.advance(1.0/fps);steps>0&&game.phase==lp::CampaignPhase::Playing;steps--)game.tick(world,{},lp::CampaignInput{0,0,0,lp::Attack,0});
        check(game.missionCompleted&&game.kills==1&&game.enemies[0].removed&&game.shots==0&&game.actor(1).shots>=6,"Guest-only shots failed to kill/advance host objective");
        check(game.heatDrops.size()==1&&game.actor(1).heatDrops.size()==1,"Enemy death drops missing for one player");
        check(game.personalKills==0&&game.actor(1).personalKills==1,"Guest kill was not attributed separately from the team total");
        game.health=0;game.tick(world,confirm,{});check(game.phase==lp::CampaignPhase::Success&&game.coopDebrief,"Dead host skipped the success debrief");
        lp::Campaign seen;lp::decodeCampaignState(seen,lp::encodeCampaignState(game));
        check(seen.coopDebrief&&seen.actor(1).personalKills==1,"Snapshot lost shared debrief or personal kills");
        const lp::CampaignInput end{0,0,0,0,lp::Back};
        seen.tick(world,{},end);check(seen.phase==lp::CampaignPhase::Success&&!seen.returnToArea,"Guest ended a completed mission");
        seen.tick(world,end,{});check(seen.phase==lp::CampaignPhase::Menu&&seen.returnToArea&&seen.missionCompleted,"Host End lost the successful result");
        lp::Campaign ended;lp::decodeCampaignState(ended,lp::encodeCampaignState(seen));
        check(ended.returnToArea&&ended.phase==lp::CampaignPhase::Menu,"Guest snapshot lost the Area Select destination");
        game.tick(world,confirm,{});check(game.phase==lp::CampaignPhase::Menu,"Dead host blocked result continuation");
        std::cout<<fps<<" FPS guest-only kill completed shared mission at tick "<<game.ticks<<'\n';
    }
    std::cout<<"Shared-world co-op actors, guest kills/objectives, revival/recovery, independent pickups, suit ownership, Friendly Fire and dead-result continuation passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
