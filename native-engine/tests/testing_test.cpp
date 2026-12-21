#include "campaign.hpp"
#include "progression.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    (void)argc;auto directory=std::filesystem::absolute(argv[0]).parent_path()/"test-data/testing-options";
    lp::Json ranks=lp::Json::array(),available=lp::Json::array();for(int i=0;i<36;i++){ranks.push_back(i%5);available.push_back(i<8);}
    lp::writeJson(directory/"progress.json",{{"missionAvailability",available},{"missionRanks",ranks}});
    lp::writeJson(directory/"campaign-v1.json",{{"missions",{{"1-1",{{"unlocked",false},{"bestRank",4}}}}}});
    auto progress=lp::loadCampaignProgress(directory);lp::Config config;
    check(!lp::missionAvailable(progress,config.testing,{1,1})&&lp::missionAvailable(progress,config.testing,{2,1})&&!lp::missionAvailable(progress,config.testing,{8,6}),"Imported availability not honored or native progress overwritten");
    check(lp::displayedRank(progress,config.testing,{1,1})==4&&lp::displayedRank(progress,config.testing,{2,1})==4,"Imported/native rank precedence mismatch");
    config.testing.availability[0]=1;config.testing.ranks[0]=2;config.testing.invincible=config.testing.unlimitedHeat=config.testing.unlimitedAmmo=true;
    config.save(directory/"config.json");auto restored=lp::Config::load(directory/"config.json");
    check(lp::missionAvailable(progress,restored.testing,{1,1})&&lp::displayedRank(progress,restored.testing,{1,1})==2&&restored.testing.assisted(),"Testing overrides did not roundtrip");
    check(lp::readJson(directory/"campaign-v1.json")["missions"]["1-1"]["bestRank"]==4,"Testing modified actual rank");
    lp::Mission mission;mission.life=1000;mission.heat=100;mission.weapons[0].type=0;mission.weapons[0].rounds=3;
    lp::CollisionWorld world;lp::Campaign game;game.reset(mission,world);game.testing=restored.testing;game.damagePlayer(500);
    check(game.health==1000&&game.assisted,"Invincibility did not prevent damage");
    for(int tick=0;tick<90;tick++){game.tick(world,{0,0,0,lp::Attack,0});check(game.heat==999000&&game.rounds==600&&game.magazine==20&&game.grenades==40,"Runtime resources depleted");}
    game.vehicles.resize(1);game.mountedVehicle=0;game.vehicles[0].heat=10000;game.vehicles[0].health=4000;game.vehicles[0].missiles={0,0};
    game.tick(world,{0,0,0,lp::Attack,lp::Grenade});check(game.mountedVehicle==0&&game.vehicles[0].heat==999000&&game.vehicles[0].missiles[0]==5&&game.vehicles[0].missiles[1]==5,"Mounted cheats missing");
    game.testing={};game.hurtTicks=0;game.damagePlayer(50);check(game.vehicles[0].health==3950,"Disabling invincibility failed");
    for(int tick=0;tick<42;tick++)game.tick(world,{});
    check(game.mountOrExit(),"Suit did not permit exit after its damage reaction");game.tick(world,{0,0,0,0,lp::ChangeMode|lp::ToggleAim});
    check(game.firstPerson&&!game.manualAim&&game.autoAim.cyclePending,"Mode/cycle actions did not retain their original distinction");
    auto position=game.player.position;game.tick(world,{1,1,0,lp::MoveCamera,0});
    check(game.cameraYawOffset!=0&&game.aimPitch>0&&game.player.position.x==position.x&&game.player.position.z==position.z,"Manual camera moved the player or ignored input");
    check(game.manualAim,"Holding Move Camera did not enable manual aiming");game.tick(world,{});check(!game.manualAim,"Releasing Move Camera retained manual aiming");
    game.reset(mission,world);game.enableCoop(world);game.missionCompleted=true;game.missionKey="1-1";
    auto oldRank=lp::readJson(directory/"campaign-v1.json")["missions"]["1-1"]["bestRank"];
    lp::persistCampaignResult(directory,game);auto normal=lp::readJson(directory/"campaign-v1.json");
    check(normal["missions"]["1-1"]["bestRank"]==oldRank&&normal["missions"]["1-2"]["unlocked"]==true,"Co-op overwrote single-player ranks or failed to unlock next mission");
    auto cooperative=lp::readJson(directory/"campaign-coop-v1.json");check(cooperative["missions"]["1-1"]["lastResult"]["players"].size()==2,"Co-op player statistics not stored separately");
    std::cout<<"Imported progress, separate testing overrides, invincibility and foot/suit resource cheats passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
