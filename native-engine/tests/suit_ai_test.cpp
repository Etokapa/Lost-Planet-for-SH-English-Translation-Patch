#include "campaign.hpp"
#include "suit_ai.hpp"
#include "java_random.hpp"
#include "enemy_muzzle.hpp"
#include "enemy_death.hpp"
#include "state_codec.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <tuple>
#include <limits>
#include "suit_jump_test.hpp"
#include "suit_idle_test.hpp"
#include "suit_contact_test.hpp"
#include "suit_arm_test.hpp"
#include "suit_order_test.hpp"
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc>2&&std::string(argv[1])=="--shots"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original enemy-shot trace");std::string line;int count=0,muzzles=0,deaths=0,moves=0,jumpWalls=0,jumps=0,jumpSequenceFrames=0,idles=0,senses=0,contacts=0,orders=0,ranges=0,mixedOrders=0;
        lp::test::SuitArmComparison armComparison;
        while(std::getline(file,line)){
            if(lp::test::compareMixedOrders(line,mixedOrders))continue;
            if(lp::test::compareSuitOrder(line,orders,ranges))continue;
            if(armComparison.compare(line))continue;
            if(lp::test::compareSuitContact(line,contacts))continue;
            if(lp::test::compareSuitIdle(line,idles,senses))continue;
            if(lp::test::compareJumpSequence(line,jumpSequenceFrames))continue;
            if(lp::test::compareJumpReference(line,jumpWalls,jumps))continue;
            if(line.starts_with("suitMove,")){
                std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int type,action,frame,bearing,upper,floor,wall,boundary,nextUpper,pose,poseFrame,active,clock;double facing;lp::Vec3 expected;
                check(static_cast<bool>(row>>tag>>type>>action>>frame>>bearing>>upper>>floor>>wall>>boundary>>expected.x>>expected.y>>expected.z>>nextUpper>>pose>>poseFrame>>active>>clock>>facing),"Malformed original suit movement row");
                lp::CollisionWorld world;
                if(floor){lp::CollisionTriangle t;t.vertices={lp::Vec3{-1000,75.75,-1000},lp::Vec3{1000,75.75,-1000},lp::Vec3{0,75.75,1000}};t.expanded=t.vertices;t.normal={0,4096,0};t.minimum={-1000,75.75,-1000};t.maximum={1000,75.75,1000};world.layers[0].push_back(t);}
                if(wall){lp::CollisionTriangle t;t.vertices={lp::Vec3{10,-1000,-1000},lp::Vec3{10,1000,-1000},lp::Vec3{10,0,1000}};t.expanded=t.vertices;t.normal={-4096,0,0};t.minimum={10,-1000,-1000};t.maximum={10,1000,1000};world.layers[4].push_back(t);}
                double yaw=bearing*3.141592653589793/180;lp::Mission source;source.life=10000;source.heat=1000;source.footOffset=7;source.spawn={std::sin(yaw)*10000,100,-std::cos(yaw)*10000};source.weapons[0].type=source.weapons[1].type=-1;
                lp::MissionObject limit;limit.type=6;limit.range=boundary?1:10000;source.objects.push_back(limit);lp::MissionEnemy definition;definition.type=type;definition.life=1000;definition.enabled=1;source.enemies.push_back(definition);
                lp::Campaign game;game.reset(source,world);game.ticks=clock*3;auto& enemy=game.enemies[0];enemy.position=enemy.previous={0,100,0};enemy.yaw=enemy.previousYaw=yaw;enemy.action=action;enemy.stateTime=frame*.1;enemy.soldierAlert=true;enemy.soldierWalkFrames=5;enemy.suit.motion.upper=upper;enemy.shotCooldown=1000;for(auto& arm:enemy.suit.arms)arm.ready=false;
                game.tick(world,{});const auto& motion=enemy.suit.motion;
                check(std::abs(std::remainder(enemy.yaw*180/3.141592653589793-facing,360.))<.003,"Original suit pre/post-collision facing differs");
                if(std::max({std::abs(motion.target.x-expected.x),std::abs(motion.target.y-expected.y),std::abs(motion.target.z-expected.z)})>.003||motion.upper!=nextUpper||motion.pose!=pose||motion.poseFrame!=poseFrame||motion.ending==(active!=0)){
                    std::ostringstream message;message<<"Original suit endpoint/pose differs: "<<line<<" native="<<motion.target.x<<','<<motion.target.y<<','<<motion.target.z<<','<<motion.upper<<','<<motion.pose<<','<<motion.poseFrame<<','<<!motion.ending;throw std::runtime_error(message.str());}
                lp::Campaign resumed;lp::restoreCampaignState(resumed,lp::campaignState(game));
                for(int substep=0;substep<2;substep++){game.tick(world,{});resumed.tick(world,{});check(lp::campaignState(game)==lp::campaignState(resumed),"Enemy suit mid-motion checkpoint diverged");}
                check(std::max({std::abs(enemy.position.x-expected.x),std::abs(enemy.position.y-expected.y),std::abs(enemy.position.z-expected.z)})<.003,"Suit did not reach its source endpoint in three updates");++moves;continue;
            }
            if(line.starts_with("enemyDeath,")){
                std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int type,yaw,frame,enabled,action,count;
                double animationFrame;check(static_cast<bool>(row>>tag>>type>>yaw>>frame>>enabled>>action>>animationFrame>>count),"Malformed original suit death row");
                std::vector<lp::Vec3> expected;for(int i=0;i<count;i++){int splash;lp::Vec3 point;check(static_cast<bool>(row>>splash>>point.x>>point.y>>point.z)&&splash==1,"Unexpected/truncated suit death explosion");expected.push_back(point);}
                for(bool coop:{false,true}){
                    lp::CollisionWorld empty;lp::Mission source;source.life=1000;source.heat=500;source.spawn={5000,0,0};source.weapons[0].type=source.weapons[1].type=-1;
                    lp::MissionEnemy definition;definition.type=type;definition.life=1000;definition.enabled=1;source.enemies={definition};
                    lp::Campaign game;game.reset(source,empty);if(coop)game.enableCoop(empty);game.ticks=frame*3;
                    auto& enemy=game.enemies[0];enemy.position=enemy.previous={137,200,-299};enemy.yaw=enemy.previousYaw=yaw*3.141592653589793/180;
                    enemy.dead=true;enemy.health=0;enemy.stateTime=enemy.age=frame*.1;auto rng=game.rng;
                    game.tick(empty,{},{});check(enemy.definition.enabled==enabled&&enemy.removed==!enabled,"Suit disappearance differs from original source frame");
                    auto pose=enemy.animation(0);check(pose.first==action&&std::abs(pose.second-animationFrame)<1e-6,"Suit death animation differs from original source pose");
                    check(game.effects.active.size()==expected.size(),"Suit death explosion cadence differs from original");
                    for(size_t i=0;i<expected.size();i++){const auto& effect=game.effects.active[i];auto point=expected[i];
                        if(effect.kind!=lp::EffectKind::Explosion||std::max({std::abs(effect.position.x-point.x),std::abs(effect.position.y-point.y),std::abs(effect.position.z-point.z)})>.001)
                            throw std::runtime_error("Suit death explosion differs from original: "+line);}
                    auto emissions=game.effects.emitted;lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));
                    for(int i=0;i<2;i++){game.tick(empty,{},{});resumed.tick(empty,{},{});check(game.effects.emitted==emissions&&game.rng==rng,"Suit death emitted between source updates/consumed RNG");
                        check(lp::campaignState(game)==lp::campaignState(resumed),"Suit death continuation diverged after snapshot");}
                }
                ++deaths;continue;
            }
            if(line.starts_with("enemyMuzzle,")){
                std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int type,yaw,side;lp::Vec3 root,expected;
                check(static_cast<bool>(row>>tag>>type>>yaw>>side>>root.x>>root.y>>root.z>>expected.x>>expected.y>>expected.z),"Malformed original suit muzzle row");
                double angle=yaw*3.141592653589793/180.;auto close=[](lp::Vec3 a,lp::Vec3 b){return std::max({std::abs(a.x-b.x),std::abs(a.y-b.y),std::abs(a.z-b.z)})<1e-6;};
                check(close(lp::enemySuitMuzzle(root,angle,side),expected),"Local suit offset differs from original isolated transform");
                for(int actor:{0,1}){
                    lp::CollisionWorld empty;lp::Mission source;source.life=10000;source.heat=1000;
                    source.spawn={root.x+std::sin(angle)*6000,1000,root.z-std::cos(angle)*6000};source.weapons[0].type=source.weapons[1].type=-1;
                    lp::MissionEnemy definition;definition.type=type;definition.life=1000;definition.enabled=1;definition.position=root;source.enemies={definition};
                    lp::Campaign game;game.reset(source,empty);if(actor){game.enableCoop(empty);game.actor(0).player.position={30000,1000,30000};game.actor(1).player.position=source.spawn;game.actor(1).playerHistory.assign(10,source.spawn);}
                    auto& enemy=game.enemies[0];enemy.action=type==22?903:1103;game.ticks=side==0?6:0;game.tick(empty,{},{});
                    auto liveAngle=lp::sourceGameBearing(root,source.spawn)*3.141592653589793/180;
                    auto liveMuzzle=lp::enemySuitMuzzle(root,liveAngle,side);
                    check(std::abs(std::remainder(enemy.yaw-liveAngle,6.283185307179586))<1e-6&&game.projectiles.size()==1&&close(game.projectiles[0].position,liveMuzzle),"Actual host/guest suit projectile did not use source bearing and actor-owned muzzle");
                }++muzzles;continue;
            }
            if(!line.starts_with("enemyShot,"))continue;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;
            int type,frame,history,ready,block,found,fired,draws,ground,visible;lp::Vec3 target;
            check(static_cast<bool>(row>>tag>>type>>frame>>history>>ready>>block>>found>>fired>>draws>>ground>>visible>>target.x>>target.y>>target.z),"Malformed original enemy-shot sample");
            check(ground==(type==22?0:type==31?2:found)&&visible==(type==15?found:0),"Original query policy changed");
            for(int actor:{0,1})for(int contactPower:{0,100}){
                lp::CollisionWorld world;if(block){lp::CollisionTriangle wall;wall.vertices={lp::Vec3{-1000,-1000,-1000},lp::Vec3{1000,-1000,-1000},lp::Vec3{0,2000,-1000}};
                    wall.expanded=wall.vertices;wall.normal={0,0,1};wall.minimum={-1000,-1000,-1000};wall.maximum={1000,2000,-1000};world.layers[block==1?0:2].push_back(wall);}
                std::uint64_t seed=0,after;for(;;++seed){after=lp::javaRandomSeed(seed);if(lp::javaNextInt(after,9)==history)break;}
                lp::Mission mission;mission.life=100000;mission.heat=1000;mission.spawn={0,125,-6000};mission.weapons[0].type=mission.weapons[1].type=-1;
                lp::MissionEnemy definition;definition.type=type;definition.life=1000;definition.enabled=1;definition.power[0]=contactPower;definition.yaw=180;mission.enemies={definition};
                lp::Campaign game;game.reset(mission,world,seed);if(actor){game.enableCoop(world);game.actor(0).player.position={30000,1000,30000};game.actor(0).playerHistory.assign(10,{30000,30000,30000});}
                game.actor(actor).player.position=game.actor(actor).player.previous=mission.spawn;
                for(int i=0;i<10;i++)game.actor(actor).playerHistory[i]={i*13.,125.+i*7,-6000.+i*19};
                auto& enemy=game.enemies[0];enemy.position={};enemy.action=type==15?717:type==22?903:1103;enemy.soldierAlert=found!=0;
                enemy.shotCooldown=ready?0:1000;for(auto& arm:enemy.suit.arms)arm.ready=ready!=0;game.ticks=frame*3;
                game.tick(world,{},{});check(game.rng==(draws?after:lp::javaRandomSeed(seed)),"Enemy history RNG draw differs from original firing routine");
                if(game.projectiles.size()!=static_cast<size_t>(fired))throw std::runtime_error("Native fire request differs from original: "+line);
                if(fired){const auto& bullet=game.projectiles[0];auto delta=lp::Vec3{target.x-bullet.position.x,target.y-bullet.position.y,target.z-bullet.position.z};double length=std::hypot(std::hypot(delta.x,delta.z),delta.y);
                    auto speed=lp::weaponDefinition(bullet.weapon).speed;
                    check(std::max({std::abs(bullet.velocity.x-delta.x*speed/length),std::abs(bullet.velocity.y-delta.y*speed/length),std::abs(bullet.velocity.z-delta.z*speed/length)})<1e-6,"Native enemy shot did not aim at the original historical point");
                    if(type!=15)check(enemy.shotSide==((frame&2)==2?0:1),"Enemy suit selected the wrong original arm phase");}
                // A shot/cooling/blocked path may not sample another history
                // or start another shot in the two intervening 30-Hz updates.
                auto rng=game.rng,sequence=game.shotSequence;game.tick(world,{},{});game.tick(world,{},{});
                check(game.rng==rng&&game.shotSequence==sequence,"Enemy firing request escaped its original-rate boundary");
            }++count;
}check(count==432&&muzzles==16&&deaths==152&&moves==2976&&jumpWalls==108&&jumps==2688&&jumpSequenceFrames==136&&idles==132&&senses==336&&contacts==50&&armComparison.count==320&&armComparison.weaponClockFrames==64&&orders==384&&ranges==9&&mixedOrders==256,"Incomplete original firing/muzzle/death/movement/jump/idle/contact comparison");
std::cout<<mixedOrders<<" original mixed-group order/shot RNG cases matched\n";
std::cout<<orders<<" original suit request/RNG states and "<<ranges<<" planar ranges matched\n";
std::cout<<armComparison.weaponClockFrames<<" original paused player/vehicle readiness and flash samples matched\n";
std::cout<<armComparison.count<<" original serial arm-clock/draw samples matched\n";
std::cout<<contacts<<" original suit body-contact cases matched 100 native solo/guest cases\n";
std::cout<<idles<<" original suit idle/watch poses and "<<senses<<" old-suit awareness cases matched\n";
std::cout<<jumpWalls<<" original jump-wall and "<<jumps<<" real-bearing jump/landing/plume endpoints, plus "<<jumpSequenceFrames<<" serial jump source frames matched\n";
std::cout<<moves<<" original suit movement/collision/pose endpoints and checkpoint continuations matched\n";
std::cout<<count<<" original firing/target decisions, "<<muzzles<<" isolated muzzle transforms and "<<deaths<<" death poses/effects matched actual solo/co-op simulation\n";
    }
    else if(argc>1){std::ifstream file(argv[1]);check(file.good(),"Missing original suit trace");std::string line;int count=0;
        while(std::getline(file,line))if(line.starts_with("oldSuitDecision,")&&line.size()>16&&line[16]>='0'&&line[16]<='9'){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int x,z,alert,choice,crowd,expected;
            check(static_cast<bool>(row>>tag>>x>>z>>alert>>choice>>crowd>>expected),"Malformed original suit row");
            check(lp::oldSuitDecision(static_cast<int>(std::hypot(x,z)),alert!=0,choice,crowd)==expected,"Old suit decision differs from original JAR");++count;
        }check(count==5700,"Incomplete original suit trace");std::cout<<count<<" original old-suit decisions matched\n";
        file.clear();file.seekg(0);count=0;
        while(std::getline(file,line))if(line.starts_with("newSuitDecision,")&&line.size()>16&&line[16]>='0'&&line[16]<='9'){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int x,z,chapter,choice,expected;
            check(static_cast<bool>(row>>tag>>x>>z>>chapter>>choice>>expected),"Malformed original new-suit row");
            check(lp::newSuitDecision(static_cast<int>(std::hypot(x,z)),chapter,choice)==expected,"New suit decision differs from original JAR");++count;
        }check(count==1600,"Incomplete original new-suit trace");std::cout<<count<<" original new-suit decisions matched\n";
    }
    lp::CollisionWorld world;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-20000,0,-20000},lp::Vec3{20000,0,-20000},lp::Vec3{0,0,20000}};
    floor.minimum={-20000,0,-20000};floor.maximum={20000,0,20000};world.layers[0].push_back(floor);
    world.layers[0][0].expanded=floor.vertices;world.layers[0][0].normal={0,4096,0};
    lp::Mission mission;mission.life=100000;mission.heat=1000;mission.spawn={0,0,-5000};mission.weapons[0].type=mission.weapons[1].type=-1;
    lp::MissionEnemy enemy;enemy.type=31;enemy.life=10000;enemy.enabled=1;enemy.yaw=180;enemy.power[0]=100;mission.enemies={enemy};
    for(int type:{22,31}){
        auto contactMission=mission;contactMission.spawn={-100,0,0};contactMission.enemies[0].type=type;contactMission.enemies[0].power[0]=137;
        lp::Campaign contact;contact.reset(contactMission,world);contact.enableCoop(world);contact.actor(1).player.position=contact.actor(1).player.previous={100,0,0};
        contact.enemies[0].action=type==22?903:1103;for(auto& arm:contact.enemies[0].suit.arms)arm.ready=false;contact.tick(world,{},{});
        for(int id:{0,1})check(contact.actor(id).health==contactMission.life-(type==31?500:137)&&contact.actor(id).damageTaken==137,"Suit body contact did not independently damage both nearby partners");
        auto saved=lp::encodeCampaignState(contact);lp::Campaign resumed;lp::decodeCampaignState(resumed,saved);
        for(int i=0;i<5;i++){contact.tick(world,{},{});resumed.tick(world,{},{});check(lp::campaignState(contact)==lp::campaignState(resumed),"Simultaneous co-op contact resume diverged");}
        for(int id:{0,1})check(contact.actor(id).damageTaken==137,"Held suit contact bypassed partner invulnerability");
    }
    for(auto [root,yaw,side]:{std::tuple{lp::Vec3{},0.,-1},std::tuple{lp::Vec3{},0.,2},std::tuple{lp::Vec3{1e30,0,0},0.,0},std::tuple{lp::Vec3{},std::numeric_limits<double>::infinity(),0}}){
        bool rejected=false;try{(void)lp::enemySuitMuzzle(root,yaw,side);}catch(const std::exception&){rejected=true;}check(rejected,"Invalid muzzle pose was accepted");}
    for(double yaw:{-.7,0.,1.1,3.14})for(int side:{0,1}){
        auto first=lp::enemySuitMuzzle({125,70,-225},yaw,side);(void)lp::enemySuitMuzzle({-500,800,900},yaw+1,side^1);
        auto again=lp::enemySuitMuzzle({125,70,-225},yaw,side);
        check(first.x==again.x&&first.y==again.y&&first.z==again.z&&first.y==460,"Suit muzzle depended on another actor's transform");
        check(std::abs(std::hypot(first.x-125,first.z+225)-std::hypot(150.,30.))<1,"Quantized muzzle offset lost its local dimensions");}
    for(int fps:{30,60,144,1000})for(int action:{1104,1105,1106,1107}){lp::Campaign game;game.reset(mission,world);game.enemies[0].action=action;lp::Clock clock;
        for(int frame=0;frame<fps;frame++)for(int n=clock.advance(1./fps);n>0;n--)game.tick(world,{});
        auto position=game.enemies[0].position;
        check(std::abs(position.x-(action==1106?-400:action==1107?400:0))<1e-6,"Suit strafe speed/direction changed");
        check(std::abs(position.z-(action==1104?-800:action==1105?400:0))<1e-6,"Suit approach/retreat pace changed");
        check(game.shotSequence==0,"Suit fired outside shooting actions");
        auto pose=game.enemies[0].animation(0);check(pose.first==(action==1104||action==1105?1:action==1106?3:4),"Suit action selected wrong lower-body pose");
    }
    lp::Campaign alert;mission.spawn={0,0,-1500};alert.reset(mission,world);alert.tick(world,{});check(alert.enemies[0].soldierAlert,"Suit did not detect forward player");
    alert.reset(mission,world);alert.player.position={0,0,1500};alert.tick(world,{});check(!alert.enemies[0].soldierAlert,"Suit detected player behind it without hit");
    alert.reset(mission,world);alert.player.position={0,0,1500};alert.damageEnemy(0,1);alert.tick(world,{});check(alert.enemies[0].soldierAlert,"Suit ignored damage alert");
    alert.reset(mission,world);alert.enemies[0].soldierAlert=true;alert.player.position={0,2900,50};alert.tick(world,{});
    check(alert.enemies[0].soldierAlert,"Old suit invented elevation-based loss while alerted");
    alert.reset(mission,world);alert.enemies[0].soldierAlert=true;alert.player.position={0,3000,0};alert.tick(world,{});
    check(!alert.enemies[0].soldierAlert,"Old suit retained awareness at original strict 3000-unit boundary");
    // LookAroundCnt belongs to the one-frame watch action, not its serial
    // action frame. It may exceed 79; checkpoint restore must not wrap it.
    alert.reset(mission,world);alert.ticks=300;alert.enemies[0].action=1108;alert.enemies[0].soldierLook=80;alert.tick(world,{});
    {lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(alert));
        check(resumed.enemies[0].soldierLook==81,"Old-suit watch counter was truncated on restore");
        auto valid=lp::campaignState(alert);for(int value:{-1,181}){auto invalid=valid;invalid["enemies"][0]["soldierLook"]=value;bool rejected=false;
            try{lp::restoreCampaignState(alert,invalid);}catch(const std::exception&){rejected=true;}
            check(rejected&&lp::campaignState(alert)==valid,"Invalid suit watch counter accepted or partially restored");}}
    mission.enemies[0].type=22;mission.spawn={0,0,-5000};
    for(int fps:{30,60,144,1000})for(int action:{904,905,906,907}){lp::Campaign game;game.reset(mission,world);game.enemies[0].action=action;lp::Clock clock;
        for(int frame=0;frame<fps;frame++)for(int n=clock.advance(1./fps);n>0;n--)game.tick(world,{});
        auto position=game.enemies[0].position;
        check(std::abs(position.x-(action==906?-500:action==907?500:0))<1e-6,"New suit strafe speed/direction changed");
        check(std::abs(position.z-(action==904?-600:action==905?800:0))<1e-6,"New suit approach/retreat pace changed");
        check(game.shotSequence==0,"New suit fired during committed movement");
    }
    for(int fps:{30,60,144,1000}){lp::Campaign jump;jump.reset(mission,world);jump.enemies[0].action=909;jump.missionKey="8-1";lp::Clock clock;double maximum=0;bool landed=false;
        for(int frame=0;frame<fps*8&&!landed;frame++)for(int n=clock.advance(1./fps);n>0&&!landed;n--){jump.tick(world,{});maximum=std::max(maximum,jump.enemies[0].position.y);const auto& suit=jump.enemies[0].suit;landed=suit.jumpFrame>=15&&suit.motion.ending&&suit.landingFrames==0;}
        check(maximum>500&&landed&&std::abs(jump.enemies[0].position.y)<1e-7,"New suit jump did not rise, land and finish");
        check(jump.shotSequence==0,"Jumping suit fired outside source shot state");
    }
    {lp::EnemyState sample;sample.definition.type=22;sample.action=909;sample.suit.previousPose=22;sample.suit.previousPoseFrame=0;sample.suit.motion.pose=22;sample.suit.motion.poseFrame=1;sample.suit.motion.substep=1;
        check(sample.animation(0).second==0&&std::abs(sample.animation(.5).second-1./6)<1e-8&&std::abs(sample.animation(1).second-1./3)<1e-8,"Jump wind-up did not render intermediate source poses");
        sample.suit.previousPoseFrame=sample.suit.motion.poseFrame=4;for(int phase=0;phase<3;phase++){sample.suit.motion.substep=phase;check(sample.animation(.5).second==4,"Jump invented motion during the original held pose");}}
    lp::Campaign dying;dying.reset(mission,world);dying.damageEnemy(0,1000000);for(int tick=0;tick<72;tick++)dying.tick(world,{});
    check(!dying.enemies[0].removed&&dying.enemies[0].animation(0).second==12,"New suit wreck did not hold final pose through source death duration");
    dying.tick(world,{});check(dying.enemies[0].removed,"New suit did not disappear on original source frame 24");
    lp::Campaign distant;distant.reset(mission,world);distant.player.position={0,0,-6000};distant.enemies[0].action=903;
    distant.tick(world,{});check(distant.shotSequence==1,"New suit invented a pre-shot range limit absent from source");
    check(!distant.projectiles.empty()&&distant.projectiles[0].charge==300,"New suit lost the original full-energy projectile charge");
    auto valid=lp::campaignState(distant);
    for(auto [field,value]:{std::pair{"substep",3},std::pair{"upper",1},std::pair{"pose",25},std::pair{"poseFrame",20}}){
        auto invalid=valid;invalid["enemies"][0]["suit"]["motion"][field]=value;bool rejected=false;
        try{lp::restoreCampaignState(distant,invalid);}catch(const std::exception&){rejected=true;}
        check(rejected&&lp::campaignState(distant)==valid,"Invalid suit motion state was accepted or partially restored");
    }
    for(int type:{22,31}){auto samplingMission=mission;samplingMission.enemies[0].type=type;samplingMission.spawn={0,0,-6000};
        lp::Campaign sampling;sampling.reset(samplingMission,world);auto expected=sampling.rng;
        for(int i=0;i<10;i++)lp::javaNextInt(expected,9);
        for(int tick=0;tick<30;tick++){sampling.enemies[0].action=type==22?903:1103;sampling.enemies[0].stateTime=0;sampling.enemies[0].suit.motion.ending=false;sampling.tick(world,{});}
        check(sampling.rng==expected,"Suit did not sample historical aim on source updates independently of cooldown/visibility");
    }
    for(int type:{22,31}){lp::Json reference;
        for(int fps:{30,60,1000}){auto source=mission;source.enemies[0].type=type;lp::Campaign death;death.reset(source,world);death.damageEnemy(0,1000000);
            lp::Clock clock;for(int frame=0;frame<fps*3;frame++)for(int n=clock.advance(1./fps);n>0;n--)death.tick(world,{});
            check(death.effects.emitted[static_cast<int>(lp::EffectKind::Explosion)]==(type==22?5:3),"Damage-driven suit death omitted/duplicated explosions");
            check(death.enemies[0].removed&&death.kills==1,"Suit death failed to retire model/retain one kill");
            auto state=lp::campaignState(death);if(reference.is_null())reference=state;else check(reference==state,"Suit death depends on presentation FPS");}
    }
    std::cout<<"Old suit recovered choices, perception, no-fire movement states, movement pace, lower-body poses and damage-driven death sequences passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
