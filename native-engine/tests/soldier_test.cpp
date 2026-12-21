#include "campaign.hpp"
#include "soldier_ai.hpp"
#include "enemy_death.hpp"
#include "state_codec.hpp"
#include "source_collision.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include "soldier_motion_reference.hpp"
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc==3&&std::string(argv[1])=="--fire-chain"){lp::test::SoldierReference::fireChain(argv[2]);return 0;}
    if(argc==3&&std::string(argv[1])=="--chain"){lp::test::SoldierReference::chain(argv[2]);return 0;}
    if(argc==3&&std::string(argv[1])=="--motion"){lp::test::SoldierReference::run(argv[2]);return 0;}
    std::vector<std::array<int,5>> deathSamples;
    struct PoseSample{int action{},found{},frame{},seed{},pose{},poseFrame{};double draw{};};std::vector<PoseSample> poseSamples;
    struct SenseSample{int type{},found{},hit{},expected{};lp::Vec3 player{};float facing{};};std::vector<SenseSample> worldSenses;
    auto flat=[](double y){lp::CollisionTriangle t;t.vertices={lp::Vec3{-20000,y,-20000},lp::Vec3{20000,y,-20000},lp::Vec3{0,y,20000}};t.expanded=t.vertices;t.normal={0,4096,0};t.minimum={-20000,y,-20000};t.maximum={20000,y,20000};return t;};
    auto wall=[](double x,double normal){lp::CollisionTriangle t;t.vertices={lp::Vec3{x,-1000,-1000},lp::Vec3{x,1000,-1000},lp::Vec3{x,0,1000}};t.expanded=t.vertices;t.normal={normal,0,0};t.minimum={x,-1000,-1000};t.maximum={x,1000,1000};return t;};
    if(argc>=3&&std::string(argv[1])=="--deaths"){
        std::ifstream input(argv[2]);check(input.good(),"Missing original soldier-death trace");std::string line;
        int walls=0,senses=0;while(std::getline(input,line))if(line.starts_with("soldierSense,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int found,hit,expected,action;float distance,bearing,facing;
            check(static_cast<bool>(row>>tag>>found>>hit>>distance>>bearing>>facing>>expected>>action),"Malformed original awareness sample");
            bool actual=lp::nevecPerception(found!=0,hit!=0,distance,bearing,facing);check(actual==(expected!=0)&&action==(actual?717:716),"Original awareness latch/bearing truncation differs");++senses;
        }else if(line.starts_with("worldSense,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;SenseSample sample;
            check(static_cast<bool>(row>>tag>>sample.type>>sample.found>>sample.hit>>sample.player.x>>sample.player.y>>sample.player.z>>sample.facing>>sample.expected),"Malformed original world-perception sample");
            check(lp::nevecWorldPerception(sample.found!=0,sample.hit!=0,sample.player,{},sample.facing)==(sample.expected!=0),"Original world-coordinate perception differs");worldSenses.push_back(sample);
        }else if(line.starts_with("soldierPose,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;PoseSample sample;
            check(static_cast<bool>(row>>tag>>sample.action>>sample.found>>sample.frame>>sample.seed>>sample.pose>>sample.poseFrame>>sample.draw),"Malformed original pose sample");poseSamples.push_back(sample);
        }else if(line.starts_with("soldierWall,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int mode,upper,boundary,nextUpper,hit,active;lp::Vec3 expected;
            check(static_cast<bool>(row>>tag>>mode>>upper>>boundary>>expected.x>>expected.y>>expected.z>>nextUpper>>hit>>active),"Malformed original wall sample");
            lp::CollisionWorld world;if(mode!=1)world.layers[0].push_back(flat(mode==2||mode==7?75.75:0));
            if(mode>=6){auto plane=flat(mode==6?0:80);for(auto& p:plane.vertices){p.x/=20;p.z/=20;}plane.expanded=plane.vertices;plane.minimum.x=plane.minimum.z=-1000;plane.maximum.x=plane.maximum.z=1000;plane.normal={0,-4096,0};world.layers[4].push_back(plane);}
            else{if(mode>=3)world.layers[4].push_back(wall(10,-4096));if(mode>=4)world.layers[3].push_back(wall(mode==4?10.25:5,4096));}
            lp::Mission mission;mission.footOffset=7;lp::MissionObject limit;limit.type=6;limit.range=boundary?1:10000;mission.objects.push_back(limit);
            auto result=lp::sourceEnemyStep({0,100,0},{0,100,0},{25,0,0},upper,world,mission);
            if(!(std::abs(result.position.x-expected.x)<.001&&std::abs(result.position.y-expected.y)<.001&&std::abs(result.position.z-expected.z)<.001&&result.upper==nextUpper&&result.wallHit==(hit!=0)&&active==!result.wallHit)){
                std::ostringstream message;message<<"Original soldier endpoint differs: "<<line<<" native="<<result.position.x<<','<<result.position.y<<','<<result.position.z<<','<<result.upper<<','<<result.wallHit;throw std::runtime_error(message.str());}++walls;
        }else if(line.starts_with("soldierDeath,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;std::array<int,5> sample{};row>>tag;
            for(auto& value:sample)check(static_cast<bool>(row>>value),"Malformed original soldier-death sample");deathSamples.push_back(sample);
        }check(deathSamples.size()==19&&walls==48&&senses==336&&poseSamples.size()==60,"Incomplete original soldier samples");
        std::cout<<senses<<" original awareness dispatch cases matched\n";
        std::cout<<walls<<" original moving-soldier collision endpoints matched\n";
    }else if(argc>1){std::ifstream input(argv[1]);check(input.good(),"Missing original-JAR decision trace");std::string line;int compared=0;
        while(std::getline(input,line))if(line.starts_with("decision,")&&line.size()>9&&line[9]>='0'&&line[9]<='2'){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int character,found,movement,dx,dz,grenade,choice,expected;
            check(static_cast<bool>(row>>tag>>character>>found>>movement>>dx>>dz>>grenade>>choice>>expected),"Malformed original-JAR trace row");
            int actual=lp::nevecDecision(character,found!=0,movement,lp::originalDecisionDistance({static_cast<double>(dx),0,static_cast<double>(dz)},{}),grenade!=0,choice);
            if(actual!=expected)throw std::runtime_error("Original decision mismatch: "+line);++compared;}
        check(compared==19200,"Incomplete original-JAR comparison");std::cout<<compared<<" soldier decisions match untouched original JAR\n";
    }
    for(int character=0;character<3;character++)for(int choice=0;choice<100;choice++){
        check(lp::nevecDecision(character,false,11,20,false,choice)==716,"Stationary soldier did not watch");
        check(lp::nevecDecision(character,true,11,1200,false,choice)==717,"Stationary alerted soldier did not shoot");
        check(lp::nevecDecision(character,false,0,500,false,choice)==716,"Unalerted soldier invented a long-range chase");
    }
    check(lp::nevecDecision(1,true,0,2000,false,95)==719,"Squad decision lost original switch fall-through");
    check(lp::nevecDecision(1,true,0,600,true,90)==721,"Original squad fall-through skipped the grenade escape check");
    check(lp::nevecDecision(0,true,0,800,true,40)==721&&lp::nevecDecision(2,true,0,800,true,40)==720,"Grenade escape did not use squad-specific duration");
    check(lp::nevecDecision(2,true,0,500,false,10)==724&&lp::nevecDecision(2,true,0,900,false,10)==726,"Lone soldier close/far decision changed");
    lp::Mission mission;mission.life=10000;mission.heat=1000;mission.weapons[0].type=mission.weapons[1].type=-1;
    lp::MissionEnemy source;source.type=15;source.life=1000;source.enabled=1;source.power[0]=10;source.movement=11;mission.enemies={source};
    lp::CollisionWorld world;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-20000,0,-20000},lp::Vec3{20000,0,-20000},lp::Vec3{0,0,20000}};
    floor.minimum={-20000,0,-20000};floor.maximum={20000,0,20000};world.layers[0].push_back(floor);
    world.layers[0][0].normal={0,4096,0};world.layers[0][0].expanded=floor.vertices;
    auto fresh=[&](){lp::Campaign game;game.reset(mission,world);return game;};
    int standardBearingDifferences=0;
    for(const auto& sample:worldSenses){
        float conventional=static_cast<float>(std::atan2(sample.player.x,-sample.player.z)*180/3.141592653589793);
        if(lp::nevecPerception(sample.found!=0,sample.hit!=0,static_cast<float>(std::hypot(std::hypot(sample.player.x,sample.player.z),sample.player.y)),conventional,sample.facing)!=(sample.expected!=0))++standardBearingDifferences;
        auto sensed=fresh();auto& enemy=sensed.enemies[0];enemy.definition.type=sample.type;enemy.position=enemy.previous={};enemy.yaw=sample.facing*3.141592653589793/180;
        enemy.soldierAlert=sample.found!=0;enemy.soldierHit=sample.hit!=0;enemy.action=0;enemy.stateTime=0;
        sensed.player.position=sensed.player.previous=sample.player;sensed.tick(world,{});
        check(enemy.soldierAlert==(sample.expected!=0)&&!enemy.soldierHit,"Live soldier/old-suit world perception differs from original dispatch");}
    if(!worldSenses.empty()){check(worldSenses.size()==864&&standardBearingDifferences>0,"Incomplete world-perception trace or missing conventional-atan counterexample");std::cout<<worldSenses.size()<<" original world-coordinate soldier/old-suit sensing and live dispatch cases matched; "<<standardBearingDifferences<<" conventional-atan detection differences\n";}
    for(const auto& sample:poseSamples){auto posed=fresh();auto& enemy=posed.enemies[0];enemy.action=sample.action;enemy.stateTime=sample.frame*.1;enemy.soldierAlert=sample.found!=0;enemy.soldierLook=7;enemy.nevec.pose=sample.seed;enemy.nevec.poseFrame=7;
        constexpr double pi=3.141592653589793;enemy.yaw=150*pi/180;enemy.drawYaw=113*pi/180;posed.player.position=posed.player.previous={1000,0,0};
        posed.tick(world,{});auto pose=enemy.animation(0);check(pose.first==sample.pose&&std::abs(pose.second-sample.poseFrame)<1e-7&&std::abs(enemy.drawYaw-sample.draw*pi/180)<1e-6,"Original stationary soldier pose/draw facing differs");
        lp::Campaign restored;lp::restoreCampaignState(restored,lp::campaignState(posed));for(int tick=0;tick<2;tick++){posed.tick(world,{});restored.tick(world,{});check(lp::campaignState(posed)==lp::campaignState(restored),"Stationary soldier pose checkpoint diverged");}}
    if(!poseSamples.empty())std::cout<<poseSamples.size()<<" original stop/watch/fire poses and saved draw angles matched\n";
    for(const auto& sample:deathSamples)for(bool coop:{false,true}){
        auto dying=fresh();if(coop)dying.enableCoop(world);check(dying.damageEnemy(0,2000),"Soldier death fixture rejected damage");
        lp::Campaign resumed;int end=sample[0]*3+1;
        for(int tick=0;tick<end;tick++){
            dying.tick(world,{});if(tick==0)lp::restoreCampaignState(resumed,lp::campaignState(dying));
            else {resumed.tick(world,{});check(lp::campaignState(dying)==lp::campaignState(resumed),"Soldier death checkpoint diverged");}
        }
        const auto& enemy=dying.enemies[0];auto pose=enemy.animation(0);auto material=lp::soldierDeathSample(enemy.stateTime);
        check((enemy.definition.enabled!=0)==(sample[1]!=0)&&enemy.removed==(sample[1]==0),"Soldier corpse removal differs from original source frame");
        check(material.frozen==(sample[2]!=0)&&pose.first==sample[3]&&std::abs(pose.second-sample[4])<1e-7,"Soldier corpse material/pose differs from original source frame");
        check(dying.kills==1&&dying.heatDrops.size()==1,"Soldier corpse repeated kill/drop handling");
    }
    if(!deathSamples.empty())std::cout<<"19 original soldier death frames matched 38 solo/co-op pose/material/removal/checkpoint cases\n";
    auto game=fresh();game.player.position={0,300,1500};game.tick(world,{});
    check(game.enemies[0].soldierAlert&&game.enemies[0].action==717,"Soldier failed frontal detection within 2000 units");
    game=fresh();game.player.position={0,300,-1500};game.tick(world,{});
    check(!game.enemies[0].soldierAlert&&game.enemies[0].action==716,"Soldier detected player behind its view cone");
    check(game.damageEnemy(0,10),"Soldier hit rejected");for(int i=0;i<3;i++)game.tick(world,{});
    check(game.enemies[0].soldierAlert&&!game.enemies[0].soldierHit,"Hit did not alert soldier at its next decision boundary");
    game.player.position={0,300,-3100};for(int i=0;i<30;i++)game.tick(world,{});
    check(!game.enemies[0].soldierAlert,"Soldier did not lose target beyond 3000 units");
    game=fresh();game.enemies[0].action=710;game.enemies[0].soldierAlert=true;game.player.position={0,300,1500};
    for(int i=0;i<30;i++)game.tick(world,{});
    check(game.shotSequence==0&&game.enemies[0].action==710,"Stop action fired or ended before ten source frames");
    for(int i=0;i<15;i++)game.tick(world,{});
    check(game.enemies[0].action==717&&game.shotSequence==1,"Stop-to-shoot transition or five-source-frame firing gate changed");
    for(int fps:{30,60,144,1000}){game=fresh();game.enemies[0].action=724;game.enemies[0].soldierAlert=true;game.enemies[0].yaw=3.141592653589793;game.player.position={0,300,1500};
        lp::Clock clock;for(int frame=0;frame<fps;frame++)for(int n=clock.advance(1./fps);n>0;n--)game.tick(world,{});
        check(std::abs(game.enemies[0].position.z+250)<1e-6,"Shooting retreat did not preserve source 25-unit/100-ms pace");
        check(game.enemies[0].animation(0).first==1,"Retreat did not animate moving legs");
    }
    game=fresh();game.enemies[0].action=727;game.enemies[0].soldierAlert=true;game.enemies[0].yaw=3.141592653589793;game.player.position={0,300,1500};
    for(int i=0;i<15;i++)game.tick(world,{});
    check(std::abs(game.enemies[0].position.x+100)<1e-6&&game.enemies[0].animation(0).first==3,"Left strafe did not retain original direction, pace or action");
    double strafeDraw=lp::sourceGameWrap(lp::sourceGameBearing({0,300,0},{0,300,1500})+90)*3.141592653589793/180;
    check(std::abs(game.enemies[0].drawYaw-strafeDraw)<1e-7,"Strafing presentation did not use the original separate DrawAng");
    game.enemies[0].action=717;game.enemies[0].stateTime=0;game.tick(world,{});
    check(game.enemies[0].animation(0)==std::pair<int,double>{3,4}&&std::abs(game.enemies[0].drawYaw-strafeDraw)<1e-7,"Stationary fire discarded the preceding strafe pose/draw angle");
    game=fresh();game.enemies[0].position={};game.enemies[0].action=716;game.enemies[0].stateTime=.1;game.enemies[0].soldierAlert=true;game.player.position=game.player.previous={0,2999,0};game.tick(world,{});
    check(game.enemies[0].soldierAlert,"Native soldier invented an elevation-based loss of awareness");
    // A source wall recoil is planned once, not re-resolved on every 30-Hz
    // interpolation step. Resume in its middle and retain exact state.
    auto barrier=wall(10,-4096);for(auto& p:barrier.vertices){p={p.z,p.y,-p.x};}barrier.expanded=barrier.vertices;barrier.normal={0,0,4096};barrier.minimum={-1000,-1000,-10};barrier.maximum={1000,1000,-10};
    auto blocked=world;blocked.layers[4].push_back(barrier);game=fresh();game.enemies[0].action=724;game.enemies[0].soldierAlert=true;game.enemies[0].yaw=3.141592653589793;game.enemies[0].position=game.enemies[0].previous={0,0,0};game.player.position={0,300,1500};
    game.tick(blocked,{});check(std::abs(game.enemies[0].position.z-20)<.001&&game.enemies[0].nevec.ending,"Soldier did not begin interpolated source recoil");
    lp::Campaign resumed;lp::restoreCampaignState(resumed,lp::campaignState(game));
    for(int i=0;i<2;i++){game.tick(blocked,{});resumed.tick(blocked,{});check(lp::campaignState(game)==lp::campaignState(resumed),"Soldier mid-recoil checkpoint diverged");}
    check(std::abs(game.enemies[0].position.z-60)<.001&&game.enemies[0].nevec.substep==0,"Soldier reapplied collision inside a source frame");
    auto state=lp::campaignState(game);state["enemies"][0]["nevec"]["substep"]=3;bool rejected=false;try{lp::restoreCampaignState(resumed,state);}catch(...){rejected=true;}check(rejected,"Invalid soldier motion phase accepted");
    lp::Mission bounded;lp::MissionObject limit;limit.type=6;limit.range=1;limit.enabled=1;bounded.objects.push_back(limit);limit.range=100;limit.enabled=0;bounded.objects.push_back(limit);
    check(!lp::sourceEnemyStep({0,100,0},{0,100,0},{25,0,0},0,world,bounded).boundary,"Enemy boundary did not use the last record even when disabled");
    std::cout<<"Soldier perception, hit alert, squad decisions/fall-through, source action durations and FPS-independent retreat/strafe passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
