#include "campaign.hpp"
#include "world_presentation.hpp"
#include "route_pilot.hpp"
#include "state_codec.hpp"
#include <iostream>
#include <cmath>
#include <fstream>
#include <sstream>

void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void presentationGrounding(){
    for(double rate:{30,60,144,360}){
        const auto step=10./rate;
        const auto across=std::remainder(lp::windSnowPhase(step/2)-lp::windSnowPhase(30-step/2),1.);
        check(std::abs(across-step/5)<1e-9,"Wind sheet speed changed across the authored loop");
    }
    auto drift=lp::blendSnowVertex({0,0,0},{10,10,10},.5);
    auto fadeOut=lp::blendSnowVertex({0,0,0},{0,0,1200},.499);
    auto fadeIn=lp::blendSnowVertex({0,0,0},{0,0,1200},.501);
    check(drift.position.x==5&&drift.opacity==1&&fadeOut.position.z==0&&fadeIn.position.z==1200&&fadeOut.opacity<.01&&fadeIn.opacity<.01,
        "Snow moved across an authored teleport instead of fading seamlessly");
    double y=500;
    check(lp::placeSpawnForDisplay(y,571)&&y==571,"Nearby startup surface did not support the rendered pilot");
    check(!lp::placeSpawnForDisplay(y,750)&&y==571,"Display spawn snapped to a distant surface");
    check(lp::fallingCorpseY(300,0,.1)>lp::fallingCorpseY(300,0,.2)&&
          lp::fallingCorpseY(300,0,.3)-lp::fallingCorpseY(300,0,.2)<lp::fallingCorpseY(300,0,.2)-lp::fallingCorpseY(300,0,.1)&&
          lp::fallingCorpseY(300,0,.5)==0&&lp::fallingCorpseY(0,0,.5)==0,"Spider did not accelerate into a stable ground contact");
}
lp::CollisionWorld flat(){
    lp::CollisionWorld world;lp::CollisionTriangle ground;
    ground.vertices={lp::Vec3{-20000,0,-20000},lp::Vec3{20000,0,-20000},lp::Vec3{0,0,20000}};
    ground.minimum={-20000,0,-20000};ground.maximum={20000,0,20000};world.layers[0].push_back(ground);return world;
}
lp::Mission source(){
    lp::Mission m;m.life=1000;m.heat=200;m.yaw=180;m.weapons[0]={0,300,{}};
    lp::MissionEnemy e;e.type=10;e.life=500;e.enabled=1;e.position={0,0,-1000};e.speed=10;e.power[0]=400;e.heat=40;m.enemies.push_back(e);
    m.events.push_back({1,2,{0,0,0,0,0,0},0,{}});
    m.events.push_back({2,1,{2,3,0,0,0,0},1,"Good work.|All clear."});m.events.push_back({0,2,{1,0,0,0,0,0},0,{}});
    m.triggers.push_back({1,0,1,{},1});m.triggers.push_back({2,1,4,{5,0,0,0,0,0},1});return m;
}
int main(int argc,char** argv){try{
    {
        lp::Mission timed;timed.life=1000;timed.heat=200;
        timed.triggers.push_back({0,0,8,{90,0,0,0,0,20},1});
        lp::CollisionWorld terrain;lp::Campaign test;test.reset(timed,terrain);
        check(test.campaignSecondsLeft()==88,"Countdown ignored the timer trigger's authored elapsed value");
        for(int tick=0;tick<30;++tick)test.tick(terrain,{});
        check(test.campaignSecondsLeft()==87,"Campaign countdown differs from the authored timer progression");
        test.triggerRemaining.front()=0;check(!test.campaignSecondsLeft(),"Inactive countdown remains visible");
    }
    auto ground=[](lp::Vec3 p)->std::optional<double>{return p.z/2;};
    auto down=lp::chryatisSlope({},0,ground),across=lp::chryatisSlope({},1.5707963267948966,ground);
    check(std::abs(down[0]-std::atan(.5))<1e-9&&std::abs(down[1])<1e-9&&
        std::abs(across[0])<1e-9&&std::abs(across[1]-down[0])<1e-9,"Chryatis slope is not relative to its facing");
    presentationGrounding();
    if(argc==3&&std::string(argv[1])=="--post-timing"){
        auto world=flat();auto mission=source();mission.enemies.clear();mission.triggers.clear();mission.events.clear();mission.heat=1000;mission.objects.push_back({1,70,1,1,0,{0,0,-150}});
        lp::Campaign game,baseline;game.reset(mission,world);baseline.reset(mission,world);std::ifstream input(argv[2]);check(input.good(),"Missing original post timing trace");std::string line;int count=0;
        while(std::getline(input,line))if(line.starts_with("post,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int frame,state,rising,animation,heat,captures;check(static_cast<bool>(row>>tag>>frame>>state>>rising>>animation>>heat>>captures),"Malformed original post timing trace");
            for(int substep=0;substep<3;substep++){game.tick(world,{0,0,0,0,count==0&&substep==0?lp::Attack:0u});baseline.tick(world,{});}
            int current=game.postAction<0?0:game.posts[0].rising?82:80;
            if(current!=state||game.posts[0].rising!=(rising!=0)||game.posts[0].raiseTicks/3!=animation||game.heat-baseline.heat!=heat||static_cast<int>(game.posts[0].active)!=captures)
                throw std::runtime_error("Original Data Post timing differs at source frame "+std::to_string(frame));
            ++count;
        }check(count==45,"Incomplete original post timing trace");std::cout<<count<<" original post activation/stand/rise/reward frames match native 30 Hz\n";return 0;
    }
    auto world=flat();auto mission=source();lp::Campaign game;game.reset(mission,world);
    auto emptyMission=mission;emptyMission.enemies.clear();emptyMission.weapons[0].type=emptyMission.weapons[1].type=-1;
    emptyMission.triggers={lp::MissionTrigger{1,0,2,{},1}};
    for(int fps:{30,60,144,1000}){lp::Campaign empty;empty.reset(emptyMission,world);lp::Clock clock;
        for(int frame=0;frame<fps*9&&empty.phase==lp::CampaignPhase::Playing;frame++)for(int n=clock.advance(1./fps);n>0&&empty.phase==lp::CampaignPhase::Playing;n--)empty.tick(world,{});
        check(empty.phase==lp::CampaignPhase::Failed&&empty.ticks==246,"Empty-ammo trigger did not retain its original 82 source updates");}
    {auto energyMission=emptyMission;energyMission.weapons[0].type=2;lp::Campaign energy;energy.reset(energyMission,world);
        for(int i=0;i<246;i++)energy.tick(world,{});
        check(energy.phase==lp::CampaignPhase::Playing&&energy.emptyTime==0,"Energy gun did not defer ammo failure/reset the source counter");
        energy.heat=0;for(int i=0;i<245;i++)energy.tick(world,{});check(energy.phase==lp::CampaignPhase::Playing,"Ammo trigger fired before its next cycle");
        energy.tick(world,{});check(energy.phase==lp::CampaignPhase::Failed,"Exhausted energy gun prevented ammo failure");}
    {lp::Campaign empty;empty.reset(emptyMission,world);for(int i=0;i<30;i++)empty.tick(world,{});
        empty.grenades=1;for(int i=0;i<90;i++)empty.tick(world,{});check(std::abs(empty.emptyTime-1)<1e-7,"Refill cleared the original partial ammo counter");}
    {auto suitMission=emptyMission;suitMission.vehicles.push_back({0,4000,500,0,0,0,{}});lp::Campaign empty;empty.reset(suitMission,world);
        for(int i=0;i<246;i++)empty.tick(world,{});check(empty.phase==lp::CampaignPhase::Failed,"A parked suit incorrectly suppressed out-of-ammo failure");
        empty.reset(suitMission,world);empty.enableCoop(world);empty.actor(1).health=0;check(empty.mountOrExit(),"Co-op ammo fixture failed to mount suit");
        for(int i=0;i<246;i++)empty.tick(world,{});check(empty.phase==lp::CampaignPhase::Playing,"Co-op failed despite a living partner's usable suit");
        empty.vehicles[0].missiles={0,0};for(int i=0;i<246;i++)empty.tick(world,{});check(empty.phase==lp::CampaignPhase::Failed,"Empty suit prevented co-op ammo failure indefinitely");}
    for(int i=0;i<5;i++)game.damageEnemy(0,90);
    check(game.kills==0&&game.enemies[0].health==50,"Machine gun damage differs");game.damageEnemy(0,90);
    check(game.kills==1&&game.score==20&&!game.damageEnemy(0,90),"Death processed more than once");
    for(int i=0;i<100;i++)game.tick(world,{});
    check(game.phase==lp::CampaignPhase::Dialogue,"Recovered clear dialogue not reached");
    check(game.dialogueFaces==std::deque<int>{3},"MDT speaker portrait parameter was discarded");
    game.acknowledge();check(game.phase==lp::CampaignPhase::Success,"Dialogue did not advance to results");
    check(game.dialogueFaces.empty(),"Dismissed dialogue retained its old speaker");
    game.acknowledge();check(game.phase==lp::CampaignPhase::Menu,"Results OK softlocked");
    auto save=std::filesystem::absolute(argv[0]).parent_path()/"test-data"/"campaign-v1.json";
    lp::writeJson(save,{{"schemaVersion",1},{"unrelated","preserved"}});lp::saveCampaignResult(save,game);
    auto saved=lp::readJson(save);check(saved.at("unrelated")=="preserved"&&saved.at("missions").at("1-1").at("completed").get<bool>(),"Campaign save lost unrelated data");
    game.reset(mission,world);game.damagePlayer(5000);game.tick(world,{});
    check(game.phase==lp::CampaignPhase::Failed,"Player death did not fail mission");game.acknowledge();
    check(game.phase==lp::CampaignPhase::Menu,"Failed results OK softlocked");
    game.reset(mission,world);game.magazine=3;game.tick(world,{0,0,0,0,lp::Reload});
    check(game.reloadTicks==lp::footReloadTicks,"Reload did not start");for(int i=0;i<9;i++)game.tick(world,{});
    check(game.magazine==20,"Magazine did not fill at 0.3 seconds");for(int i=0;i<9;i++)game.tick(world,{0,0,0,lp::Attack});
    check(game.reloadTicks==0&&game.shots==0,"Reload lock did not end with its visible clip");
    game.tick(world,{0,0,0,lp::Attack});check(game.shots==1,"Fire remained locked after reload");
    game.tick(world,{0,0,0,0,lp::Reload});check(game.reloadTicks==lp::footReloadTicks,"Manual reload was not available after firing again");
    auto timingMission=mission;timingMission.triggers.clear();
    auto postMission=timingMission;postMission.enemies[0].enabled=0;postMission.objects.push_back({1,70,1,1,0,{0,0,-150}});
    game.reset(postMission,world);int postHeat=game.heat;
    game.tick(world,{1,0,0,lp::Pickup,lp::Pickup});
    check(game.postAction==0&&!game.walking&&game.shots==0&&game.playerAnimation(0).upper.action==12,"Pickup did not start the Data Post approach without firing");
    check(std::abs(game.player.position.z-game.player.previous.z)<5,"Data Post approach still teleports on activation");
    check(game.playerAnimation(.5).upper.frame>game.playerAnimation(0).upper.frame,"Data Post presentation repeats 30 Hz animation poses");
    game.damagePlayer(1);check(game.postAction<0&&!game.posts[0].rising,"Damage did not interrupt pre-activation interaction");
    game.reset(postMission,world);game.tick(world,{0,0,0,0,lp::Attack});
    for(int tick=1;tick<10;tick++){auto previous=game.player.position;game.tick(world,{});
        check(std::hypot(game.player.position.x-previous.x,game.player.position.z-previous.z)<40,"Data Post approach jumped");}
    check(game.playerAnimation(0).upper.action==41,"Approach did not transition to kneeling");
    for(int tick=10;tick<33;tick++)game.tick(world,{});
    check(!game.posts[0].rising,"Post activated before original source frame 11");game.tick(world,{});
    check(game.posts[0].rising&&!game.posts[0].active&&game.playerAnimation(0).upper.action==43,"Post activation did not transition from kneel to stand at 1.1 seconds");
    for(int tick=34;tick<105;tick++)game.tick(world,{});
    check(game.posts[0].active&&game.activePosts()==1&&game.postAction<0,"Post failed to raise to frame 24");
    check(game.ticks==105&&game.heat==postHeat-35*450+200000,"Data Post did not give exactly 200 T-ENG at the original completion boundary");
    game.tick(world,{0,0,0,lp::Attack,lp::Attack});check(game.postAction<0&&game.shots==1,"Active Data Post intercepted ordinary attack");
    auto snowyMission=timingMission;snowyMission.snow=true;for(auto& enemy:snowyMission.enemies)enemy.enabled=0;
    // Gait/effect isolation: even zero-power source contact interrupts walking.
    auto plainMission=snowyMission;plainMission.snow=false;
    lp::Campaign snowRun,plainRun;snowRun.reset(snowyMission,world);plainRun.reset(plainMission,world);
    for(int tick=0;tick<90;tick++){
        lp::CampaignInput input{1,0,0,lp::Attack};snowRun.tick(world,input);plainRun.tick(world,input);
        check(snowRun.rng==plainRun.rng&&snowRun.health==plainRun.health&&snowRun.heat==plainRun.heat&&snowRun.shots==plainRun.shots&&snowRun.kills==plainRun.kills,"Cosmetic snow changed gameplay or RNG");
        check(snowRun.player.position.x==plainRun.player.position.x&&snowRun.player.position.z==plainRun.player.position.z,"Snow changed player motion");
    }
    check(snowRun.effects.emitted[0]==4&&plainRun.effects.emitted[0]==0,"Snow footsteps not tied to original gait events 5/13");
    auto nonWeaponEffects=[](const lp::Campaign& state){auto snapshot=lp::campaignState(state);lp::Json result=lp::Json::array();
        for(const auto& effect:snapshot.at("effects").at("active")){auto kind=static_cast<lp::EffectKind>(effect.at("kind").get<int>());
            if(kind<lp::EffectKind::MachineMuzzle||kind>lp::EffectKind::EnergyMuzzle)result.push_back(effect);}return result;};
    auto frozenEffects=nonWeaponEffects(snowRun);int frozenTicks=snowRun.ticks,frozenWeaponTicks=snowRun.armClockTicks;
    snowRun.phase=lp::CampaignPhase::Dialogue;snowRun.dialogue.push_back("Pause");snowRun.tick(world,{});
    check(snowRun.ticks==frozenTicks&&nonWeaponEffects(snowRun)==frozenEffects&&snowRun.armClockTicks==frozenWeaponTicks+1,"Dialogue advanced unrelated world effects or froze the weapon clock");
    game.reset(timingMission,world);game.enemies[0].definition.enabled=0;game.magazine=3;
    game.tick(world,{1,0,0,0,lp::Reload});auto firstPose=game.playerAnimation(.5);
    check(firstPose.lower.action==12&&firstPose.upper.action==21&&!firstPose.upper.loop,"Moving reload must use a single upper-body playback");
    double gait=firstPose.lower.frame,reload=firstPose.upper.frame;
    for(int i=0;i<9;i++)game.tick(world,{1,0,0});auto movingPose=game.playerAnimation(.5);
    check(movingPose.lower.frame>gait&&movingPose.upper.frame>reload,"Moving reload animation clocks stopped");
    check(std::abs(movingPose.upper.frame-reload-3.)<1e-9,"Reload no longer advances at ten authored frames per second");
    check(game.magazine==20&&std::abs(game.player.position.z+800.0/3)<.00001,"Layering changed reload fill time or movement speed");
    game.tick(world,{});auto stoppedPose=game.playerAnimation(.5);
    check(stoppedPose.lower.action==2&&stoppedPose.upper.action==21&&stoppedPose.upper.frame>movingPose.upper.frame,"Stopping restarted/interrupted upper reload");
    game.tick(world,{1,0,0});check(game.playerAnimation(.5).lower.action==12,"Starting movement during reload kept idle legs");
    while(game.reloadTicks>1)game.tick(world,{1,0,0});
    check(game.playerAnimation(1).upper.frame==6,"Reload did not reach the end of its visible clip at release");
    game.tick(world,{1,0,0});
    game.walking=true;game.player.grounded=false;game.movingBackwards=false;
    check(game.playerAnimation(.5).lower.action==20,"Unsupported player must retain airborne pose");
    auto supported=game.playerAnimation(.5,true).lower;
    game.movingBackwards=true;
    auto reversed=game.playerAnimation(.5,true).lower;
    check(supported.action>=10&&supported.action<20&&reversed.action==supported.action&&reversed.frame!=supported.frame,"Shallow step lost the forward/backward walking pose");
    game.player.grounded=true;game.movingBackwards=false;
    check(game.playerAnimation(.5).upper.action==12,"Reload did not restore normal upper animation");
    game.damagePlayer(5000);check(game.playerAnimation(.5).lower.action==34&&game.playerAnimation(.5).upper.action==34,"Death left locomotion layer running");
    game.reset(timingMission,world);game.enemies[0].definition.enabled=0;int heat=game.heat;
    for(int i=0;i<30;i++)game.tick(world,{});check(game.heat==heat-4500,"T-ENG depletion pace changed");
    game.reset(timingMission,world);game.enemies[0].health=50000;game.enemies[0].definition.enabled=0;
    for(int i=0;i<30;i++)game.tick(world,{0,0,0,lp::Attack});check(game.shots==5,"Machine gun cadence changed");
    game.reset(mission,world);game.grenades=1;game.tick(world,{0,0,0,0,lp::Grenade});
    check(game.grenades==1&&game.projectiles.empty()&&game.grenadeTicks==38,"Grenade ammunition consumed before release");
    check(game.playerAnimation(.5).upper.action==22,"Original grenade throw action is missing");
    for(int i=0;i<11;i++)game.tick(world,{});
    check(game.projectiles.empty(),"Grenade released before original 400 ms event");
    game.tick(world,{});check(!game.projectiles.empty()&&game.grenades==0,"Grenade release/ammunition event was lost");
    for(int i=0;i<49;i++)game.tick(world,{});check(game.grenades==0,"Grenade repeated without another press");
    game.reset(mission,world);game.exploration=true;for(int i=0;i<30;i++)game.tick(world,{1,0,0});
    check(std::abs(game.player.position.z+800)<.000001,"Combat integration changed walking speed");
    auto contactMission=timingMission;contactMission.enemies[0].position={0,0,-100};contactMission.enemies[0].power[1]=200;
    game.reset(contactMission,world);game.tick(world,{});
    check(game.health==800,"Walking spider contact does not apply recovered power_2");
    game.tick(world,{});check(game.health==800,"Contact damage bypasses hurt invulnerability");
    game.reset(contactMission,world);game.enemies[0].action=101;game.tick(world,{});
    check(game.health==600,"Attack contact does not apply recovered power_1");
    game.reset(contactMission,world);game.damageEnemy(0,5000);game.tick(world,{});
    check(game.health==1000,"Dead spider still damages the player");
    auto boundaryMission=timingMission;boundaryMission.enemies[0].enabled=0;
    boundaryMission.objects.push_back({6,100,1,0,0,{}});
    boundaryMission.events={{99,1,{},0,"Return to the mission area."}};
    boundaryMission.triggers={{99,0,7,{1,0,0,0,0,0},-1}};
    game.reset(boundaryMission,world);game.player.position={0,0,-790};game.tick(world,{1,0,0});
    check(game.wallHit&&game.phase==lp::CampaignPhase::Dialogue,"Type-6 boundary warning not triggered");
    check(game.player.position.z==-790,"Player escaped the scripted mission boundary");
    game.acknowledge();game.tick(world,{});
    check(!game.wallHit&&game.phase==lp::CampaignPhase::Playing,"Boundary warning repeats without another exit attempt");
    game.tick(world,{1,0,0});check(game.phase==lp::CampaignPhase::Dialogue,"Boundary warning did not re-arm");
    if(argc>1){
        std::filesystem::path root=argv[1];auto manifest=lp::readJson(root/"manifest.json");
        auto m=lp::Mission::decode(lp::readBinary(root/lp::assetByKey(manifest.at("assets"),"mission.jar!/mis_1_1.mdt").at("file").get<std::string>()));
        auto w=lp::CollisionWorld::decode(lp::readBinary(root/lp::assetByKey(manifest.at("assets"),"stage.jar!/stage1Area1.elv").at("file").get<std::string>()));
        check(m.enemies.size()==4&&m.weapons[0].type==0,"Wrong Mission 1 fixture");
        auto boundary=std::find_if(m.objects.begin(),m.objects.end(),[](const auto& o){return o.type==6&&o.enabled&&o.range>0;});
        check(boundary!=m.objects.end(),"Mission 1 boundary object missing");
        lp::Campaign edge;edge.reset(m,w);
        edge.player.position={boundary->position.x+boundary->range*8-1,boundary->position.y,boundary->position.z};
        edge.player.yaw=3.141592653589793/2;edge.tick(w,{1,0,0});
        check(edge.wallHit&&edge.phase==lp::CampaignPhase::Dialogue&&!edge.dialogue.empty(),"Recovered Mission 1 boundary event/text not reached");
        check(edge.player.position.x<boundary->position.x+boundary->range*8,"Mission 1 boundary not enforced");
        std::cout<<"Mission 1 boundary warning: "<<edge.dialogue.front()<<'\n';
        auto garage=lp::Mission::decode(lp::readBinary(root/lp::assetByKey(manifest.at("assets"),"mission.jar!/mis_1_4.mdt").at("file").get<std::string>()));
        lp::Campaign exit;exit.reset(garage,w);exit.initializeMissionEntities(w);exit.missionKey="1-4";
        auto apron=exit.mission.objects.at(4).position;apron.x+=1020;
        auto garageFloor=w.ground(apron,32767);check(garageFloor.has_value(),"Garage apron fixture has no floor");apron.y=*garageFloor;
        exit.player.position=exit.player.previous=apron;exit.tick(w,{});
        while(exit.phase==lp::CampaignPhase::Dialogue)exit.acknowledge();
        check(!exit.mission.objects[4].enabled&&exit.phase==lp::CampaignPhase::Playing,"Garage cleared before the Chryatis fight");
        exit.enemies[0].action=201;
        check(exit.damageEnemy(0,100000)&&exit.enemies[0].dead,"Could not arrange the Chryatis death fixture");
        int deathSounds=0;
        for(int step=0;step<190&&!exit.missionCompleted;++step){
            exit.tick(w,{0,0,0,0,lp::Confirm});for(auto cue:exit.cues)deathSounds+=cue.kind==lp::Cue::SourceEffect&&cue.weapon==21;exit.cues.clear();}
        check(exit.missionCompleted&&exit.mission.objects[4].enabled&&deathSounds==1,"Armed garage apron did not finish, or Chryatis sound was not dispatched exactly once");
        int referenceTicks=-1,referenceShots=-1;
        for(int fps:{30,60,144,1000}){
            lp::Campaign run;run.reset(m,w);run.initializeMissionEntities(w);run.hitTracks.load(root,manifest,10);
            lp::RoutePilot pilot;pilot.bind(w);lp::Clock clock;int frames=0;
            while(run.phase!=lp::CampaignPhase::Success&&run.phase!=lp::CampaignPhase::Failed&&frames++<fps*180){
                int ticks=clock.advance(1.0/fps);for(int i=0;i<ticks;i++){
                    if(run.phase==lp::CampaignPhase::Success||run.phase==lp::CampaignPhase::Failed)break;
                    run.tick(w,pilot.next(run,w));run.cues.clear();}}
            std::cout<<fps<<" FPS replay: kills="<<run.kills<<" shots="<<run.shots<<" ticks="<<run.ticks<<" health="<<run.health<<" result="<<static_cast<int>(run.phase)<<'\n';
            check(run.phase==lp::CampaignPhase::Success&&run.kills==4,"Real Mission 1 combat replay did not complete");
            if(referenceTicks<0){referenceTicks=run.ticks;referenceShots=run.shots;}
            check(run.ticks==referenceTicks&&run.shots==referenceShots,"Combat changes with presentation FPS");
            run.acknowledge();check(run.phase==lp::CampaignPhase::Menu,"Real mission results did not accept OK");
        }
        auto mission2=lp::Mission::decode(lp::readBinary(root/lp::assetByKey(manifest.at("assets"),"mission.jar!/mis_1_2.mdt").at("file").get<std::string>()));
        check(mission2.enemies.size()==9,"Wrong Mission 2 fixture");
        int referencePostTicks=-1;
        for(int fps:{30,60,144,1000}){
            std::array<int,3> order{0,1,2};int orders=0;
            do {
                lp::Campaign run;run.reset(mission2,w);run.missionKey="1-2";
                // Isolate the objective/interaction test: actors still simulate,
                // but attacks do zero damage. Traversal/combat remain manual QA.
                for(auto& enemy:run.enemies)enemy.definition.power[0]=enemy.definition.power[1]=0;
                lp::Clock clock;int frames=0;
                while(run.phase!=lp::CampaignPhase::Success&&frames++<fps*45){
                    for(int ticks=clock.advance(1.0/fps);ticks>0;ticks--){
                        if(run.phase==lp::CampaignPhase::Success)break;
                        lp::CampaignInput command;
                        if(run.phase==lp::CampaignPhase::Dialogue)command.pressed=lp::Confirm;
                        else if(run.postAction<0){
                            for(int index:order)if(!run.posts[index].active&&!run.posts[index].rising){
                                auto point=run.mission.objects[index].position;point.z+=150;run.player.position=run.player.previous=point;command.pressed=lp::Attack;break;}
                        }
                        run.tick(w,command);run.cues.clear();
                    }
                }
                check(run.phase==lp::CampaignPhase::Success&&run.activePosts()==3&&run.eventFlags==7&&run.kills==0,"Mission 2 flag checks did not require all three posts without enemy kills");
                if(orders==0){
                    if(referencePostTicks<0)referencePostTicks=run.ticks;
                    check(run.ticks==referencePostTicks,"Data Post objective timing depends on presentation FPS");
                    std::cout<<fps<<" FPS Mission 2 objective fixture: posts="<<run.activePosts()<<" ticks="<<run.ticks<<" flags="<<run.eventFlags<<'\n';
                }
                lp::saveCampaignResult(save,run);auto saved2=lp::readJson(save);
                check(saved2.at("missions").at("1-1").at("completed").get<bool>()&&saved2.at("missions").at("1-2").at("completed").get<bool>(),"Mission 2 result overwrote Mission 1");
                run.acknowledge();check(run.phase==lp::CampaignPhase::Menu,"Mission 2 results softlocked");++orders;
            }while(fps==30&&std::next_permutation(order.begin(),order.end()));
            if(fps==30)check(orders==6,"Not all post activation orders were tested");
        }
    }
    std::cout<<"Campaign damage/death, reload, dialogue, failure and results tests passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
