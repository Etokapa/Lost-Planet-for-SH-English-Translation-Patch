#include "state_codec.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    check(lp::sha256({})=="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855","SHA256 empty vector mismatch");
    std::vector<unsigned char> abc{'a','b','c'};check(lp::sha256(abc)=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","SHA256 abc mismatch");
    lp::Mission mission;mission.life=1000;mission.heat=500;mission.weapons={lp::MissionWeapon{0,600},lp::MissionWeapon{-1}};
    lp::MissionEnemy reserved;reserved.type=10;reserved.life=500;mission.enemies.push_back(reserved);
    lp::CollisionWorld world;lp::Campaign game;game.reset(mission,world);game.enableCoop(world);game.actor(1).health=0;game.actor(1).rounds=123;
    game.enemies[0].reservedSpawn=true;
    game.enemies[0].hitPending=true;
    game.enemies[0].bodyAngles={-2,64,3};
    game.enemies[0].soldierAlert=true;game.enemies[0].soldierHit=true;game.enemies[0].soldierLook=79;game.enemies[0].soldierAimHistory=8;game.enemies[0].soldierWalkFrames=14.5;
    game.enemies[0].worm.home={1,2,3};game.enemies[0].worm.walkTicks=99;game.enemies[0].worm.serialFrame=3;game.enemies[0].worm.fixedTarget=true;
    auto& queen=game.enemies[0].queen;queen.startCount=21;queen.serialFrame=37;queen.active=true;queen.visual.motion.pose=7;queen.visual.motion.poseFrame=36;queen.visual.previousPose=7;queen.visual.previousPoseFrame=35;queen.visual.motion.substep=2;queen.visual.motion.from={1,2,3};queen.visual.motion.target={4,5,6};queen.visual.fromYaw=.2;queen.visual.targetYaw=.6;
    auto& savedSuit=game.enemies[0].suit;savedSuit.landingFrames=5;savedSuit.jumpFrame=0;savedSuit.previousPose=22;savedSuit.previousPoseFrame=4;
    savedSuit.motion.substep=2;savedSuit.motion.upper=-100;savedSuit.motion.pose=24;savedSuit.motion.poseFrame=6;savedSuit.motion.from={1,2,3};savedSuit.motion.target={4,5,6};
    auto& savedSpider=game.enemies[0].spider;savedSpider.stopped=savedSpider.alert=true;savedSpider.stopFrames=7;savedSpider.stopCount=4;savedSpider.walkCount=12;savedSpider.alertFrames=20;
    savedSpider.visual.motion.poseFrame=4;savedSpider.serialFrame=7;savedSpider.target={1,2,3};savedSpider.generatorPosition={4,5,6};savedSpider.generatorNormal={0,4096,0};
    savedSpider.fromAngles={-2,64,3};savedSpider.angles={-3,90,1};
    game.autoAim.current=0;game.autoAim.slots[0]={true,true,0,0,{25,175,9},300};game.autoAim.cyclePending=true;
    game.anchorLaunch={1,150,-10};game.anchorYaw=.8;game.anchorPitch=-.3;
    game.anchorAim=lp::sourceAnchorAimPose({},0,0,17,100);
    game.playerRelativePitch=17;game.playerRelativeYaw=100;game.playerPoseDirection=-1;game.movingBackwards=true;
    game.lifeSubTicks=17;
    game.actor(1).anchorLaunch={20,250,30};game.actor(1).anchorYaw=-1.2;game.actor(1).anchorPitch=.9;
    game.dialogue={"First speaker","Text only"};game.dialogueFaces={3,-1};
    game.effects.flashFoot(lp::EffectKind::MachineMuzzle,{1,2,3},0);
    game.effects.flashFoot(lp::EffectKind::MissileMuzzle,{4,5,6},1);
    auto snapshot=lp::campaignState(game);auto bytes=lp::encodeCampaignState(game);lp::Campaign restored;lp::decodeCampaignState(restored,bytes);
    check(lp::campaignState(restored)==snapshot&&restored.actor(1).health==0&&restored.actor(1).rounds==123,"Checkpoint lost independent/downed state");
    check(restored.enemies[0].reservedSpawn,"Checkpoint lost pending scripted actor reservation");
    check(restored.enemies[0].hitPending,"Checkpoint lost unconsumed enemy hit notification");
    auto verifyRejected=[&](lp::Json bad){bool rejected=false;try{lp::restoreCampaignState(restored,bad);}catch(const std::exception&){rejected=true;}check(rejected&&lp::campaignState(restored)==snapshot,"Invalid snapshot mutated world");};
    auto bad=snapshot;bad["actors"][1]["activeSlot"]=99;verifyRejected(bad);bad=snapshot;bad["schema"]=99;verifyRejected(bad);
    bad=snapshot;bad["effects"]["active"][1]["footActor"]=0;verifyRejected(bad);
    bad=snapshot;bad["effects"]["active"][1]["footActor"]=2;verifyRejected(bad);
    bad=snapshot;bad["effects"]["active"][0]["kind"]=static_cast<int>(lp::EffectKind::HeatPickup);verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["anchorAim"]["action"]=99;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["anchorAim"]["direction"]=-1;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["anchorAim"]["upperYaw"]=12;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["playerRelativeYaw"]=180;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["playerPoseDirection"]=3;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["lifeSubTicks"]=37;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["lastHeatPickupTick"]=-2;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["lastHeatPickupTick"]=1;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["impactTick"]=1;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["hudHitTick"]=1;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["hudHitVehicle"]=0;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["chargeTicks"]=301;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["energyChargePhase"]=12;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["vehicleFireTicks"]=34;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["vehicleFireTicks"]=1;verifyRejected(bad);
    bad=snapshot;bad["dialogueFaces"][0]=4;verifyRejected(bad);
    bad=snapshot;bad["dialogueFaces"].push_back(0);verifyRejected(bad);
    bad=snapshot;bad["armClockTicks"]=-1;verifyRejected(bad);
    bad=snapshot;bad["armClockTicks"]=1.5;verifyRejected(bad);
    bad=snapshot;bad["armClockTicks"]=std::uint64_t{1}<<32;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["suit"]["arms"].push_back(bad["enemies"][0]["suit"]["arms"][0]);verifyRejected(bad);
    for(auto [field,value]:{std::pair{"framesAfterShot",-1},std::pair{"framesAfterShot",2},std::pair{"drawFrame",1}}){bad=snapshot;bad["enemies"][0]["suit"]["arms"][0][field]=value;verifyRejected(bad);}
    bad=snapshot;bad["enemies"][0]["suit"]["arms"][0]["muzzle"]=true;verifyRejected(bad);
    {
        auto pauseMission=mission;pauseMission.enemies[0].type=22;pauseMission.enemies[0].enabled=1;pauseMission.spawn={0,0,-6000};
        auto soldier=pauseMission.enemies[0];soldier.type=15;pauseMission.enemies.push_back(soldier);
        lp::Campaign paused;paused.reset(pauseMission,world);paused.phase=lp::CampaignPhase::Dialogue;paused.dialogue.push_back("Pause");
        lp::fireSuitArm(paused.enemies[0].suit.arms[1]);paused.enemies[1].shotCooldown=.6;auto position=paused.player.position;int hp=paused.health,heat=paused.heat,rounds=paused.rounds;
        for(int tick=0;tick<4;tick++)paused.tick(world,{});
        check(paused.ticks==0&&paused.armClockTicks==4&&paused.enemies[0].suit.arms[1].framesAfterShot==2,"Dialogue froze the weapon clock or advanced mission time");
        lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(paused));
        for(int tick=0;tick<14;tick++){paused.tick(world,{});resumed.tick(world,{});check(lp::campaignState(paused)==lp::campaignState(resumed),"Fractional paused weapon-clock restore diverged");}
        check(paused.armClockTicks==18&&paused.ticks==0&&paused.seconds==0&&paused.enemies[0].suit.arms[1].ready&&!paused.enemies[0].suit.arms[1].drawMuzzle&&paused.enemies[1].shotCooldown<1e-9,"Paused weapon readiness/flash lifetime differs");
        check(paused.health==hp&&paused.heat==heat&&paused.rounds==rounds&&paused.player.position.x==position.x&&paused.player.position.y==position.y&&paused.player.position.z==position.z,"Paused weapon clock advanced player resources/physics");
        paused.phase=resumed.phase=lp::CampaignPhase::Playing;paused.dialogue.clear();resumed.dialogue.clear();
        for(int tick=0;tick<3;tick++){paused.tick(world,{});resumed.tick(world,{});check(lp::campaignState(paused)==lp::campaignState(resumed),"Weapon-clock resume changed gameplay continuation");}
    }
    bad=snapshot;bad["actors"][0]["autoAim"]["slots"].push_back(bad["actors"][0]["autoAim"]["slots"][0]);verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["autoAim"]["current"]=10;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["autoAim"]["slots"][0]["enemy"]=99;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["autoAim"]["slots"][0]["distance"]=-1;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["autoAim"]["lastTick"]=1;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["recoverTicks"]=-1;verifyRejected(bad);bad=snapshot;bad["triggerElapsed"]=lp::Json::array({1});verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["lastAttacker"]=99;verifyRejected(bad);bad=snapshot;bad["posts"]=lp::Json::array({{{"raiseTicks",1000}}});verifyRejected(bad);
    bad=snapshot;bad["areaWaitTicks"]=lp::Json::array({150});verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["inventory"][1]["type"]=999;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["pendingSwap"]=2;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["pendingSwap"]=-2;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["pendingSwap"]=0;bad["actors"][0]["pickupTicks"]=15;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["pendingSwap"]=1;bad["actors"][0]["pickupTicks"]=15;verifyRejected(bad);
    bad=snapshot;bad["actors"][0]["pickupTicks"]=16;verifyRejected(bad);
    for(int state:{19,25,29}){bad=snapshot;bad["actors"][0]["pickupState"]=state;verifyRejected(bad);}
    {auto source=mission;source.weapons[1]={1,10,{}};
        for(int delay=0;delay<6;delay++){lp::Campaign expected;expected.reset(source,world);expected.enableCoop(world);
            expected.tick(world,{0,0,0,0,lp::Pickup},{0,0,0,0,lp::Pickup});for(int i=0;i<delay;i++)expected.tick(world,{},{});
            check(expected.pendingSwap==1&&expected.actor(1).pendingSwap==1,"Snapshot missed pending swaps for independent actors");lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(expected));
            auto baseline=lp::campaignState(resumed),invalid=baseline;invalid["actors"][0]["pickupTicks"]=9;bool rejected=false;
            try{lp::restoreCampaignState(resumed,invalid);}catch(const std::exception&){rejected=true;}check(rejected&&lp::campaignState(resumed)==baseline,"Committed-time pending swap was accepted or mutated the world");
            invalid=baseline;invalid["actors"][0]["pickupState"]=21;rejected=false;
            try{lp::restoreCampaignState(resumed,invalid);}catch(const std::exception&){rejected=true;}check(rejected&&lp::campaignState(resumed)==baseline,"Pending swap accepted ground-pickup animation state");
            for(int i=0;i<16;i++){expected.tick(world,{},{});resumed.tick(world,{},{});check(lp::campaignState(expected)==lp::campaignState(resumed),"Pending two-player swap diverged after a checkpoint");}
        }
    }
    for(int state:{20,21,22,23,24,26,27,28}){auto source=mission;source.weapons[1]={1,10,{}};
        lp::Campaign expected;expected.reset(source,world);expected.enableCoop(world);expected.pickupState=state;expected.pickupTicks=12;
        expected.actor(1).pickupState=state==20?21:20;expected.actor(1).pickupTicks=12;lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(expected));
        for(int i=0;i<13;i++){for(int actor=0;actor<2;actor++){lp::Campaign::ActorScope expectedActor(expected,actor),resumedActor(resumed,actor);auto before=expected.playerAnimation(0),after=resumed.playerAnimation(0);
                check(before.upper.action==after.upper.action&&before.upper.frame==after.upper.frame,"Checkpoint lost independent pickup poses");}
            expected.tick(world,{},{});resumed.tick(world,{},{});check(lp::campaignState(expected)==lp::campaignState(resumed),"Pickup continuation diverged after a checkpoint");}}
    bad=snapshot;bad["actors"][1]["player"]["quickTurnState"]["phase"]=3;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["player"]["quickTurnState"]["target"]=181;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["anchorStep"]["x"]=501;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["anchorTicks"]=1;bad["actors"][1]["player"]["velocityY"]=1e100;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["anchorPhase"]=7;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["anchorLaunch"]["x"]=1e8;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["anchorYaw"]=std::numeric_limits<double>::infinity();verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["anchorPitch"]=1.1;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["definition"]["enabled"]=1;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["hitPending"]=1;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["soldierAimHistory"]=9;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["soldierLook"]=80;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["worm"]["walkTicks"]=-1;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["worm"]["serialFrame"]=34;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["worm"]["walkTicks"]=1;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["worm"]["visual"]["motion"]["poseFrame"]=21;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["queen"]["startCount"]=22;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["queen"]["serialFrame"]=89;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["queen"]["visual"]["motion"]["pose"]=16;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["queen"]["visual"]["motion"]["substep"]=3;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["suit"]["landingFrames"]=16;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["suit"]["motion"]["upper"]=-101;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["suit"]["jumpFrame"]=1;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["suit"]["previousPoseFrame"]=20;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["suit"]["previousPose"]=25;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["mantis"]["motion"]["substep"]=3;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["mantis"]["motion"]["upper"]=-101;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["mantis"]["motion"]["pose"]=11;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["mantis"]["motion"]["poseFrame"]=32;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["spider"]["alertFrames"]=31;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["spider"]["visual"]["motion"]["poseFrame"]=24;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["spider"]["serialFrame"]=36;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["spider"]["surface"]=9;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["spider"]["deathSplash"]["x"]=std::numeric_limits<double>::infinity();verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["spider"]["angles"]["z"]=180;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["bodyAngles"]["x"]=180;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["spider"]["fromAngles"]["x"]=std::numeric_limits<double>::infinity();verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["spider"]["attackHeading"]=180;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["spider"]["visual"]["motion"]["substep"]=3;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["worm"]["motion"]["substep"]=3;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["cyclops"]["substep"]=3;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["cyclops"]["frame"]=-1;verifyRejected(bad);
    bad=snapshot;bad["enemies"][0]["cyclops"]["previousAction"]=1199;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["gravityUpper"]=-101;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["gravityUpper"]=401;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["vehicleVerticalTicks"]=3;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["vehicleVerticalStep"]=1000001;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["hitReactionAction"]=1021;verifyRejected(bad);
    bad=snapshot;bad["actors"][1]["hitReactionAction"]=1040;bad["actors"][1]["hitReactionTicks"]=40;verifyRejected(bad);
    for(auto [action,duration]:{std::pair{1020,42},std::pair{1030,51},std::pair{1040,39}}){
        auto suit=snapshot;suit["actors"][0]["hitReactionAction"]=action;suit["actors"][0]["hitReactionTicks"]=duration;
        lp::Campaign state;lp::restoreCampaignState(state,suit);check(lp::campaignState(state)==suit,"Suit reaction was not retained by authoritative snapshots");}
    {
        lp::CollisionWorld floorWorld;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-20000,0,-20000},lp::Vec3{20000,0,-20000},lp::Vec3{0,0,20000}};
        floor.minimum={-20000,0,-20000};floor.maximum={20000,0,20000};floorWorld.layers[0].push_back(floor);
        floorWorld.layers[0][0].expanded=floor.vertices;floorWorld.layers[0][0].normal={0,4096,0};
        auto jumpingMission=mission;jumpingMission.life=100000;jumpingMission.spawn={0,0,-5000};
        jumpingMission.enemies[0].type=22;jumpingMission.enemies[0].enabled=1;jumpingMission.enemies[0].yaw=180;
        lp::Campaign expected;expected.reset(jumpingMission,floorWorld);expected.missionKey="8-1";expected.enableCoop(floorWorld);expected.enemies[0].action=909;
        for(int tick=0;tick<24;tick++)expected.tick(floorWorld,{},{});
        check(expected.enemies[0].position.y>0,"Checkpoint fixture did not capture an airborne suit");
        lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(expected));
        for(int tick=0;tick<180;tick++){expected.tick(floorWorld,{},{});resumed.tick(floorWorld,{},{});
            check(lp::campaignState(expected)==lp::campaignState(resumed),"Restored suit jump diverged from authoritative continuation");}
    }
    {
        lp::Campaign turning;turning.reset(mission,world);turning.enableCoop(world);
        turning.tick(world,{0,0,0,0,lp::QuickTurn},{0,0,0,0,lp::QuickTurn});
        check(turning.player.quickTurnState.active&&turning.actor(1).player.quickTurnState.phase==1,"Snapshot fixture missed an in-progress quick turn");
        lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(turning));
        for(int tick=0;tick<12;tick++){turning.tick(world,{},{});resumed.tick(world,{},{});check(lp::campaignState(turning)==lp::campaignState(resumed),"Restored two-player turn diverged");}
    }
    for(const auto& malformed:std::vector<std::vector<unsigned char>>{{0x9b,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff},{0xfa,0x7f,0x80,0,0},{0x9f,0xff},{0x00,0x00}}){
        bool rejected=false;try{lp::decodeBoundedCbor(malformed);}catch(const std::exception&){rejected=true;}check(rejected,"Malformed CBOR accepted");}
    std::vector<unsigned char> deep(40,0x81);deep.push_back(0);bool rejected=false;try{lp::decodeBoundedCbor(deep);}catch(const std::exception&){rejected=true;}check(rejected,"Excessive CBOR nesting accepted");
    if(argc>1){auto root=std::filesystem::path(argv[1]);auto manifest=lp::readJson(root/"manifest.json");auto hash=lp::gameplayFingerprint(root,manifest);check(hash.size()==64&&lp::gameplayFingerprint(root,manifest)==hash,"Gameplay fingerprint unstable");
        std::cout<<"Gameplay fingerprint: "<<hash<<'\n';}
    std::cout<<"Native checkpoints, independent/downed state, atomic rejection, bounded CBOR and SHA256 passed; payload="<<bytes.size()<<" bytes\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
