#include "campaign.hpp"
#include "state_codec.hpp"
#include "java_random.hpp"
#include "source_collision.hpp"
#include "arena.hpp"
#include <iomanip>
#include <set>
#include <iostream>
#include <fstream>
#include <sstream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
lp::CollisionWorld floorWorld(){lp::CollisionWorld world;lp::CollisionTriangle ground;
    ground.vertices={lp::Vec3{-100000,0,-100000},lp::Vec3{100000,0,-100000},lp::Vec3{0,0,100000}};ground.expanded=ground.vertices;ground.normal={0,1,0};ground.minimum={-100000,0,-100000};ground.maximum={100000,0,100000};world.layers[0].push_back(ground);return world;}
lp::Campaign autonomousGame(const std::filesystem::path& assets,const lp::Json& manifest,const lp::CollisionWorld& world,int scenario){
    auto arena=lp::loadArena(assets,manifest);std::vector<lp::MissionEnemy> guards;for(auto enemy:arena.mission.enemies)if(enemy.type==23&&enemy.enabled)guards.push_back(enemy);
    check(!guards.empty(),"Original arena has no enabled guardians");arena.mission.enemies={guards[scenario%guards.size()]};
    lp::Campaign game;game.reset(arena.mission,world,12345+scenario);game.enableCoop(world);
    auto& guard=game.enemies[0];guard.guardState=2;guard.action=1200;guard.cyclops={};guard.shotCooldown=1000;
    return game;
}
int autonomousPostOwner(int age){return age<80?-1:age<160?0:age<240?1:-1;}
void autonomousPlayers(lp::Campaign& game,int scenario,int age,int substep){
    constexpr int dx[]{500,1500,3500,-1000,1000,2500},dz[]{0,700,0,-600,-1000,900};int phase=(age/40)%6;auto home=game.enemies[0].definition.position;
    game.posts.at(game.enemies[0].definition.number).owner=autonomousPostOwner(age);
    if(substep==0&&age==160)game.enemies[0].cyclops.hit=true;
    for(int id=0;id<2;id++){auto& actor=game.actor(id);auto point=home;point.x+=id?-700:dx[phase];point.z+=id?-900:dz[phase];
        if(scenario==3){const auto& enemy=game.enemies[0];point=enemy.position;double range=(age%240==200?500:1500)+id*200;point.x+=std::sin(enemy.yaw)*range;point.z-=std::cos(enemy.yaw)*range;}
        actor.player.position=actor.player.previous=actor.player.attempted=point;actor.player.velocityY=0;actor.player.grounded=true;
        actor.gravityUpper=actor.vehicleVerticalTicks=0;actor.testing.invincible=true;}
}
int main(int argc,char** argv){try{
    if(argc==4&&std::string(argv[1])=="--autonomy-inputs"){
        auto assets=std::filesystem::path(argv[2]);auto manifest=lp::readJson(assets/"manifest.json");auto world=lp::CollisionWorld::decode(lp::readBinary(assets/lp::assetByKey(manifest.at("assets"),"stage.jar!/stage8Area1.elv").at("file").get<std::string>()));
        std::ofstream file(argv[3]);check(file.good(),"Cannot write AI input replay");file<<std::setprecision(17);
        auto vector=[&](lp::Vec3 p){file<<','<<p.x<<','<<p.y<<','<<p.z;};
        for(int scenario=0;scenario<4;scenario++){
            auto game=autonomousGame(assets,manifest,world,scenario);const auto& guard=game.enemies[0];const lp::MissionObject* boundary=nullptr;for(const auto& object:game.mission.objects)if(object.type==6)boundary=&object;check(boundary,"Original arena boundary missing");
            file<<"start,"<<scenario<<','<<12345+scenario;vector(guard.position);vector(guard.definition.position);file<<','<<guard.yaw*180/3.141592653589793<<','<<boundary->range;vector(boundary->position);file<<'\n';
            for(int age=0;age<(scenario==3?800:320);age++){
                for(int sub=0;sub<3;sub++){autonomousPlayers(game,scenario,age,sub);game.tick(world,{},{});
                    if(sub==0){file<<"frame,"<<scenario<<','<<age<<','<<autonomousPostOwner(age);vector(game.actor(0).player.position);vector(game.actor(1).player.position);file<<','<<(age==160)<<'\n';}}
            }
        }
        std::cout<<"Recorded 1760 scripted player poses for autonomous original-AI replay; no enemy outcomes supplied\n";return 0;
    }
    if(argc==4&&std::string(argv[1])=="--terrain"){
        auto assets=std::filesystem::path(argv[3]);auto manifest=lp::readJson(assets/"manifest.json");
        auto world=lp::CollisionWorld::decode(lp::readBinary(assets/lp::assetByKey(manifest.at("assets"),"stage.jar!/stage8Area1.elv").at("file").get<std::string>()));
        std::ifstream input(argv[2]);check(input.good(),"Missing original authored-terrain trace");std::string line;int steps=0,walls=0,floors=0,callbacks=0,chains=0,boundaries=0,activeChain=-1;
        auto point=[](const lp::Json& value){return lp::Vec3{value[0],value[1],value[2]};};
        auto close=[](lp::Vec3 a,lp::Vec3 b){return std::max({std::abs(a.x-b.x),std::abs(a.y-b.y),std::abs(a.z-b.z)})<.005;};
        auto objects=[](int range){return std::vector<lp::MissionObject>{{6,1,1,0,0,{}},{6,range,0,0,0,{}}};};
        lp::Campaign chain,recovery,autonomous;int cycles=0,recoveryCallbacks=0,recovered=0,autoScenario=-1,autoFrames=0,targetCases=0,ownerSwitches=0,lastOwner=-2,postGates=0;bool armyAudited=false;std::uint64_t recoveryRng{},autoRng{};std::set<int> autoActions;
        while(std::getline(input,line))if(line.starts_with("{")){
            auto row=lp::Json::parse(line);int range=row.value("range",32000);
            if(row.contains("guardianArmyAudit")){
                check(row.at("classes")==79&&row.at("zeroInitializers")==1&&row.at("externalWrites")==0&&row.at("reflectiveWrites")==0,"Original bytecode does not prove guardian neutrality");armyAudited=true;continue;
            }
            if(row.contains("targetCase")){
                check(row.at("view")==row.at("target"),"Post ownership changed the original neutral guardian target");++targetCases;continue;
            }
            if(row.contains("postGate")){
                lp::Mission source;source.life=1000;source.heat=500;source.objects={{1,0,1,0,0,{}}};if(row.at("overlap").get<bool>())source.objects.push_back({1,0,1,0,0,{}});
                lp::MissionEnemy guard;guard.type=23;guard.number=0;guard.enabled=row.at("enabled").get<bool>();guard.life=1000;source.enemies={guard};lp::Campaign game;game.reset(source,world);
                if(row.at("mode").get<int>()!=0)game.enableDuel(world,{10000,0,0},0,90,false);
                game.enemies[0].action=row.at("action");game.posts[0].owner=row.at("ownership").get<int>()==0?-1:0;game.posts[0].active=row.at("ownership").get<int>()==1;game.player.position=point(row.at("position"));
                check(game.nearbyPost()==row.at("selected").get<int>(),"Original post gate, recovery exclusion or first-post priority differs");++postGates;continue;
            }
            if(row.contains("autonomous")){
                int scenario=row.at("autonomous"),age=row.at("age"),owner=row.at("owner");
                if(scenario!=autoScenario){check(age==0,"Autonomous chain has no initial frame");autoScenario=scenario;autonomous=autonomousGame(assets,manifest,world,scenario);autoRng=lp::javaRandomSeed(12345+scenario);lastOwner=owner;}
                if(owner!=lastOwner){++ownerSwitches;lastOwner=owner;}
                auto previous=autonomous.enemies[0].position;int selected=-1;
                for(int sub=0;sub<3;sub++){
                    autonomousPlayers(autonomous,scenario,age,sub);lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(autonomous));autonomous.tick(world,{},{});resumed.tick(world,{},{});
                    check(lp::campaignState(autonomous)==lp::campaignState(resumed),"Autonomous AI chain changed after partial-step checkpoint");
                    if(sub==0){auto a=autonomous.actor(0).player.position,b=autonomous.actor(1).player.position;selected=std::hypot(a.x-previous.x,a.z-previous.z)<=std::hypot(b.x-previous.x,b.z-previous.z)?0:1;}
                }
                for(const auto& draw:row.at("draws"))check(lp::javaNextInt(autoRng,draw[0])==draw[1].get<int>(),"Original autonomous random value differs");
                auto& enemy=autonomous.enemies[0];auto& brain=enemy.cyclops;bool open=enemy.guardState==2||enemy.guardState==3;
                if(selected!=row.at("target").get<int>()||enemy.action!=row.at("action").get<int>()||brain.frame!=row.at("frame").get<int>()||!close(enemy.position,point(row.at("position")))||!close(autonomous.cyclopsLastPosition,point(row.at("last")))||
                    std::abs(std::remainder(enemy.yaw-row.at("angle").get<double>()*3.141592653589793/180,6.283185307179586))>1e-5||brain.previousAction!=row.at("previousAction").get<int>()||brain.found!=row.at("found").get<bool>()||brain.hit!=row.at("hit").get<bool>()||open!=row.at("open").get<bool>()||brain.active!=row.at("active").get<bool>()||autonomous.rng!=autoRng)
                    throw std::runtime_error("Original autonomous guardian chain differs: "+row.dump()+" native="+lp::Json({selected,enemy.action,brain.frame,enemy.position.x,enemy.position.y,enemy.position.z,enemy.yaw*180/3.141592653589793,brain.previousAction,brain.found,brain.hit,open,brain.active}).dump());
                autoActions.insert(enemy.action);++autoFrames;continue;
            }
            if(row.contains("recovery")){
                int age=row.at("age"),action=row.at("action"),frame=row.at("frame");
                if(age==0){
                    ++cycles;lp::Mission source;source.life=1000;source.heat=500;source.footOffset=7;source.spawn={0,500,0};source.objects=objects(32000);source.weapons[0].type=source.weapons[1].type=-1;
                    lp::MissionEnemy guard;guard.type=23;guard.life=1000;guard.enabled=1;source.enemies={guard,guard};source.enemies[1].enabled=0;recovery.reset(source,world,12345);recoveryRng=lp::javaRandomSeed(12345);
                    auto& enemy=recovery.enemies[0];enemy.position=enemy.previous=enemy.definition.position=point(row.at("start"));enemy.yaw=enemy.previousYaw=0;
                    enemy.roll=enemy.previousRoll=row.at("initialRoll").get<double>()*3.141592653589793/180;enemy.dead=true;enemy.guardState=4;enemy.action=1212;enemy.cyclops.active=true;
                    auto& writer=recovery.enemies[1];writer.position=writer.previous={24000,400,25000};writer.yaw=writer.previousYaw=0;writer.action=1205;writer.cyclops.active=true;
                    recovery.cyclopsLastPosition={28000,123,29000};
                }
                recovery.enemies[1].definition.enabled=age==10;
                for(int tick=0;tick<3;tick++){
                    recovery.player.position=recovery.player.previous={0,500,0};recovery.player.velocityY=0;double previousRoll=recovery.enemies[0].roll;
                    lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(recovery));recovery.tick(world,{});resumed.tick(world,{});
                    check(lp::campaignState(recovery)==lp::campaignState(resumed),"Shared guardian recovery position diverged after partial-step checkpoint");
                    check(std::abs(std::remainder(recovery.enemies[0].roll-previousRoll,6.283185307179586))<14*3.141592653589793/180,"Guardian roll interpolation took the long arc");
                }
                if(action==1212)lp::javaNextInt(recoveryRng,10);
                auto& enemy=recovery.enemies[0];
                if(enemy.action!=action||!close(enemy.position,point(row.at("position")))||!close(recovery.cyclopsLastPosition,point(row.at("last")))||
                    std::abs(std::remainder(enemy.roll-row.at("roll").get<double>()*3.141592653589793/180,6.283185307179586))>1e-5||
                    enemy.cyclops.frame!=frame+1||enemy.cyclops.upCount!=row.at("up").get<int>()||enemy.dead!=row.at("down").get<bool>()||enemy.cyclops.active==row.at("ending").get<bool>()||recovery.rng!=recoveryRng)
                    throw std::runtime_error("Original guardian recovery differs: "+row.dump()+" native="+lp::Json({enemy.position.x,enemy.position.y,enemy.position.z,enemy.roll*180/3.141592653589793,enemy.cyclops.frame,enemy.cyclops.upCount,enemy.dead,recovery.cyclopsLastPosition.x,recovery.cyclopsLastPosition.z}).dump());
                ++recoveryCallbacks;if(action==1211&&row.at("ending").get<bool>())++recovered;continue;
            }
            if(row.contains("step")){
                lp::Mission source;source.footOffset=7;source.objects=objects(range);
                auto actual=lp::sourceCyclopsStep(point(row.at("start")),point(row.at("previous")),point(row.at("delta")),world,source);
                if(!close(actual.position,point(row.at("position")))||actual.grounded!=row.at("grounded").get<bool>()||actual.wallHit!=row.at("wall").get<bool>())
                    throw std::runtime_error("Original authored Cyclops collision differs: "+row.dump()+" native="+lp::Json({actual.position.x,actual.position.y,actual.position.z,actual.grounded,actual.wallHit,actual.boundary}).dump());
                ++steps;walls+=actual.wallHit;floors+=actual.grounded;boundaries+=actual.boundary;continue;
            }
            int id=row.at("chain").get<int>(),action=row.at("action"),frame=row.at("frame");
            if(id!=activeChain){
                check(frame==0,"Original terrain chain has no starting frame");activeChain=id;++chains;
                lp::Mission source;source.life=1000;source.heat=500;source.spawn={0,500,0};source.objects=objects(range);source.weapons[0].type=source.weapons[1].type=-1;
                lp::MissionEnemy guard;guard.type=23;guard.life=500;guard.enabled=1;source.enemies={guard};chain.reset(source,world);
                auto& enemy=chain.enemies[0];enemy.position=enemy.previous=point(row.at("start"));enemy.definition.position=point(row.at("home"));enemy.yaw=enemy.previousYaw=137.25*3.141592653589793/180;
                enemy.action=action;enemy.guardState=0;enemy.cyclops.active=true;enemy.cyclops.frame=0;enemy.shotCooldown=1000;
            }
            for(int tick=0;tick<3;tick++){
                chain.player.position=chain.player.previous={0,500,0};chain.player.velocityY=0;
                lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(chain));chain.tick(world,{});resumed.tick(world,{});
                check(lp::campaignState(chain)==lp::campaignState(resumed),"Authored-terrain partial-step checkpoint diverged");
            }
            auto& enemy=chain.enemies[0];
            if(!close(enemy.position,point(row.at("position")))||std::abs(std::remainder(enemy.yaw-row.at("angle").get<double>()*3.141592653589793/180,6.283185307179586))>1e-5||
                enemy.cyclops.active==row.at("ending").get<bool>()||enemy.cyclops.frame!=frame+1)
                throw std::runtime_error("Original authored Cyclops chain differs: "+row.dump()+" native="+lp::Json({enemy.position.x,enemy.position.y,enemy.position.z,enemy.yaw*180/3.141592653589793,enemy.cyclops.active,enemy.cyclops.frame}).dump());
            ++callbacks;
        }
        check(steps==20&&chains==32&&callbacks>=32&&walls>0&&floors>0&&boundaries>0,"Incomplete authored-terrain collision/chain coverage");
        check(cycles==6&&recovered==6&&recoveryCallbacks>1200,"Incomplete original down/recovery cycles");
        check(armyAudited&&targetCases==6&&postGates==360&&autoFrames==1760&&ownerSwitches==12&&autoActions==std::set<int>{1200,1202,1203,1204,1205,1206,1207,1208,1210},"Incomplete autonomous order/ownership coverage");
        auto before=lp::campaignState(recovery),bad=before;bad["cyclopsLastPosition"]["x"]=1e8;bool rejected=false;
        try{lp::restoreCampaignState(recovery,bad);}catch(const std::exception&){rejected=true;}check(rejected&&lp::campaignState(recovery)==before,"Malformed shared guardian position corrupted the world");
        lp::writeJson(std::filesystem::path(std::string(argv[2])+".native.json"),{{"steps",steps},{"wallHits",walls},{"floorSnaps",floors},{"boundaryRejections",boundaries},{"chains",chains},{"callbacks",callbacks},{"nativeUpdates",callbacks*3},{"recoveryCycles",cycles},{"recoveryCallbacks",recoveryCallbacks},{"recoveryNativeUpdates",recoveryCallbacks*3},{"partialStepCheckpoints",true},{"atomicSharedPositionRejection",true},{"autonomousCallbacks",autoFrames},{"autonomousNativeUpdates",autoFrames*3},{"targetPolicyCases",targetCases},{"ownershipChanges",ownerSwitches},{"autonomousActions",autoActions},{"guardianArmyAudited",armyAudited},{"postEligibilityCases",postGates}});
        std::cout<<steps<<" original arena collision cases ("<<walls<<" walls, "<<floors<<" floors, "<<boundaries<<" boundaries) and "<<chains<<" supplied movement chains / "<<callbacks<<" callbacks matched; "<<cycles<<" down/recovery cycles / "<<recoveryCallbacks<<" callbacks, shared writer, shortest roll and atomic rejection passed\n";return 0;
    }
    if(argc==3&&std::string(argv[1])=="--actions"){
        std::ifstream input(argv[2]);check(input.good(),"Missing original Cyclops action trace");std::string line;int count=0,perceptions=0;
        while(std::getline(input,line))if(line.starts_with("{")){
            const auto row=lp::Json::parse(line);
            if(row.contains("perception")){
                auto world=floorWorld();double height=row.at("height");for(auto& triangle:world.layers[0]){for(auto& point:triangle.vertices)point.y=height;triangle.expanded=triangle.vertices;triangle.minimum.y=triangle.maximum.y=height;}
                lp::Mission mission;mission.life=1000;mission.heat=500;mission.spawn={0,height,-row.at("distance").get<double>()};mission.weapons[0].type=mission.weapons[1].type=-1;
                lp::MissionEnemy guard;guard.type=23;guard.life=500;guard.enabled=1;mission.enemies={guard};lp::Campaign game;game.reset(mission,world);
                auto& enemy=game.enemies[0];enemy.position=enemy.previous=enemy.definition.position={};enemy.yaw=enemy.previousYaw=row.at("yaw").get<double>()*3.141592653589793/180;enemy.shotCooldown=1000;
                enemy.cyclops.active=false;enemy.cyclops.found=row.at("found");enemy.cyclops.hit=row.at("hit");
                game.tick(world,{});check(enemy.cyclops.found==row.at("result").get<bool>()&&enemy.cyclops.hit==row.at("remainingHit").get<bool>(),"Cyclops perception cone/distance/hit latch differs from original");++perceptions;continue;
            }
            int action=row.at("action"),frame=row.at("frame"),variant=row.at("variant");double yaw=row.at("yaw");
            auto world=row.at("floor").get<bool>()?floorWorld():lp::CollisionWorld{};for(auto& triangle:world.layers[0]){for(auto& point:triangle.vertices)point.y=75;triangle.expanded=triangle.vertices;triangle.minimum.y=triangle.maximum.y=75;}
            lp::Mission mission;mission.life=1000;mission.heat=500;mission.weapons[0].type=mission.weapons[1].type=-1;
            auto target=row.at("player");mission.spawn={target[0],target[1],target[2]};lp::MissionEnemy guard;guard.type=23;guard.life=500;guard.enabled=1;mission.enemies={guard};
            lp::Campaign game;game.reset(mission,world);game.ticks=frame*3;game.seconds=game.ticks*lp::tickSeconds;game.player.position=game.player.previous=mission.spawn;game.playerHistory.assign(10,mission.spawn);
            auto& enemy=game.enemies[0];enemy.position=enemy.previous={137,50,299};enemy.definition.position={1137,50,-1201};enemy.yaw=enemy.previousYaw=yaw*3.141592653589793/180;
            enemy.roll=enemy.previousRoll=(action==1211?(variant==0?40:-40):0)*3.141592653589793/180;
            enemy.guardState=action==1211?5:action==1203||action!=1202&&variant==1?2:0;enemy.dead=action==1211;
            enemy.action=action;enemy.cyclops.active=true;enemy.cyclops.frame=frame;enemy.cyclops.upCount=frame==25?18:frame==18?7:3;enemy.shotCooldown=1000;
            for(int tick=0;tick<3;tick++){lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));game.tick(world,{});resumed.tick(world,{});check(lp::campaignState(game)==lp::campaignState(resumed),"Cyclops partial-step action checkpoint diverged");}
            auto point=row.at("position");bool open=enemy.guardState==2||enemy.guardState==3;
            if(std::max({std::abs(enemy.position.x-point[0].get<double>()),std::abs(enemy.position.y-point[1].get<double>()),std::abs(enemy.position.z-point[2].get<double>())})>.003||
                std::abs(std::remainder(enemy.yaw-row.at("angle").get<double>()*3.141592653589793/180,6.283185307179586))>1e-5||std::abs(enemy.roll-row.at("roll").get<double>()*3.141592653589793/180)>1e-5||
                enemy.cyclops.active==row.at("ending").get<bool>()||(action!=1211&&open!=row.at("open").get<bool>())||(action==1211&&(enemy.cyclops.upCount!=row.at("up").get<int>()||enemy.dead!=row.at("down").get<bool>())))
                throw std::runtime_error("Original Cyclops action differs: "+row.dump()+" native="+lp::Json({enemy.position.x,enemy.position.y,enemy.position.z,enemy.yaw*180/3.141592653589793,enemy.roll*180/3.141592653589793,enemy.cyclops.active,enemy.cyclops.upCount}).dump());
            ++count;
        }
        check(count==336&&perceptions==200,"Incomplete Cyclops action/perception reference");std::cout<<count<<" original Cyclops action states / 1008 native updates and checkpoints; "<<perceptions<<" perception cases matched\n";return 0;
    }
    if(argc>1){std::ifstream input(argv[1]);check(input.good(),"Missing original Cyclops trace");std::string line;int count=0,aims=0,boxes=0,flights=0,down=0;
        while(std::getline(input,line)){
        if(line.starts_with("cyclopsDown,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int yaw,frame,choice,count;
            check(static_cast<bool>(row>>tag>>yaw>>frame>>choice>>count),"Malformed original down-effects row");
            std::vector<std::pair<lp::EffectKind,lp::Vec3>> expected;
            for(int i=0;i<count;i++){int type;lp::Vec3 point;check(static_cast<bool>(row>>type>>point.x>>point.y>>point.z),"Truncated original down effect");
                check(type==6||type==8,"Unexpected original down effect");expected.emplace_back(type==6?lp::EffectKind::MiddleExplosion:lp::EffectKind::FireFlash,point);}
            std::uint64_t seed=0,after;for(;;++seed){after=lp::javaRandomSeed(seed);if(lp::javaNextInt(after,10)==choice)break;}
            for(bool coop:{false,true}){
                lp::CollisionWorld empty;lp::Mission source;source.life=1000;source.heat=500;source.spawn={5000,0,0};source.weapons[0].type=source.weapons[1].type=-1;
                lp::MissionEnemy guard;guard.type=23;guard.life=500;guard.enabled=1;guard.position={137,200,-299};guard.yaw=yaw;source.enemies={guard};
                lp::Campaign actual;actual.reset(source,empty,seed);if(coop)actual.enableCoop(empty);
                // The oracle supplies a live pose, after the loader's +300
                // hover and resource-bearing conversion have already happened.
                auto& enemy=actual.enemies[0];enemy.position=enemy.previous={137,200,-299};enemy.yaw=enemy.previousYaw=yaw*3.141592653589793/180;
                enemy.action=1212;enemy.dead=true;enemy.guardState=4;enemy.cyclops.active=true;enemy.cyclops.frame=frame;actual.ticks=frame*3;
                actual.tick(empty,{},{});check(actual.rng==after,"Guardian death did not consume exactly one original RNG draw");
                check(actual.effects.active.size()==expected.size(),"Guardian death effect count differs from original");
                for(size_t i=0;i<expected.size();i++){auto effect=actual.effects.active[i];auto point=expected[i].second;
                    if(effect.kind!=expected[i].first||std::max({std::abs(effect.position.x-point.x),std::abs(effect.position.y-point.y),std::abs(effect.position.z-point.z)})>=.001)
                        throw std::runtime_error("Guardian death effect differs: "+line+" actual="+lp::Json({static_cast<int>(effect.kind),effect.position.x,effect.position.y,effect.position.z}).dump());}
                auto emissions=actual.effects.emitted;lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(actual));
                for(int i=0;i<2;i++){actual.tick(empty,{},{});resumed.tick(empty,{},{});check(lp::campaignState(actual)==lp::campaignState(resumed),"Guardian effects diverged after snapshot continuation");
                    check(actual.effects.emitted==emissions&&actual.rng==after,"Guardian emitted effects/consumed RNG between source boundaries");}
            }
            ++down;continue;
        }
        if(line.starts_with("flightSummary,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int height,hits;check(static_cast<bool>(row>>tag>>height>>hits),"Malformed original flight summary");
            lp::CollisionWorld empty;lp::Mission source;source.life=1000;source.heat=200;source.weapons[0].type=source.weapons[1].type=-1;
            lp::Campaign flight;flight.reset(source,empty);double dy=height-310,length=std::hypot(1500.,dy);
            flight.projectiles.push_back({{0,310,-1500},{0,310,-1500},{0,dy*4000/length,1500*4000/length},2,300,1,false,3,0,-1});
            // Keep the original stationary body during this collision-only
            // replay; this is not an ordinary-input gameplay acceptance run.
            for(int tick=0;tick<20;tick++){flight.player.position=flight.player.previous={};flight.player.velocityY=0;flight.player.grounded=true;flight.tick(empty,{});}
            check(flight.damageTaken==(hits?300:0),"Native projectile hit/miss differs from original subdivided box queries");
            std::cout<<"Original flight target Y="<<height<<": "<<hits<<" body-face intersections\n";++flights;continue;}
        if(line.starts_with("playerBox,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int suit,hit;lp::Vec3 feet,from,to,result;
            check(static_cast<bool>(row>>tag>>suit>>feet.x>>feet.y>>feet.z>>from.x>>from.y>>from.z>>to.x>>to.y>>to.z>>hit>>result.x>>result.y>>result.z),"Malformed original player box sample");
            lp::Campaign query;lp::PlayerState actor;actor.health=1000;actor.player.position=feet;actor.mountedVehicle=suit?0:-1;
            auto actual=query.playerProjectileIntersection(actor,from,to);auto expected=suit?result:feet;
            if(actual.has_value()!=(hit!=0)||actual&&std::max({std::abs(actual->x-expected.x),std::abs(actual->y-expected.y),std::abs(actual->z-expected.z)})>.02)
                throw std::runtime_error("Original player/suit game-space box differs: "+line);
            ++boxes;continue;}
        if(line.starts_with("cyclopsAim,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int history,height,offset;lp::Vec3 from,to;
            check(static_cast<bool>(row>>tag>>history>>height>>offset>>from.x>>from.y>>from.z>>to.x>>to.y>>to.z),"Malformed original Cyclops aiming row");
            std::uint64_t seed=0,after;for(;;++seed){after=lp::javaRandomSeed(seed);if(lp::javaNextInt(after,9)==history)break;}
            for(int target:{0,1})for(bool cooling:{false,true}){
                lp::CollisionWorld empty;lp::Mission source;source.life=1000;source.heat=200;source.spawn={5000,1000,0};source.weapons[0].type=source.weapons[1].type=-1;
                lp::MissionEnemy guard;guard.type=23;guard.life=500;guard.enabled=1;guard.position={from.x,from.y-10,from.z};source.enemies={guard};
                lp::Campaign shot;shot.reset(source,empty,seed);if(target==1)shot.enableCoop(empty);
                for(int i=0;i<10;i++)shot.actor(target).playerHistory[i]={1000.+i*25,height+i*7.,-2000.+i*31};
                if(target==1){shot.actor(0).playerHistory.assign(10,{30000,30000,30000});shot.actor(0).player.position={30000,1000,30000};shot.actor(1).player.position={1000,1000,-2000};}
                auto& enemy=shot.enemies[0];enemy.position=guard.position;enemy.action=1204;enemy.cyclops.active=true;enemy.shotCooldown=cooling?1000:0;
                shot.tick(empty,{},{});check(shot.rng==after,"Cyclops did not consume exactly one historical-target draw");
                if(cooling)check(shot.projectiles.empty(),"Cooling Cyclops fired another projectile");
                else{check(shot.projectiles.size()==1,"Recovered Cyclops firing path failed to create a projectile");const auto& bullet=shot.projectiles[0];
                    auto close=[](lp::Vec3 a,lp::Vec3 b){return std::max({std::abs(a.x-b.x),std::abs(a.y-b.y),std::abs(a.z-b.z)})<1e-6;};
                    check(close(bullet.position,from),"Cyclops launch point differs from original query");
                    double length=std::hypot(std::hypot(to.x-from.x,to.z-from.z),to.y-from.y);
                    lp::Vec3 velocity{(to.x-from.x)*4000/length,(to.y-from.y)*4000/length,(to.z-from.z)*4000/length};
                    check(close(bullet.velocity,velocity)&&bullet.weapon==3&&bullet.team==-1,"Neutral Cyclops projectile did not use the selected player's original historical feet point");}
            }++aims;continue;
        }
        if(line.starts_with("cyclopsDecision,")&&!line.starts_with("cyclopsDecision,found")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int found,open,previous,distance,home,choice,expected;
            check(static_cast<bool>(row>>tag>>found>>open>>previous>>distance>>home>>choice>>expected),"Malformed original Cyclops row");
            check(lp::cyclopsDecision(found!=0,open!=0,previous,distance,home,choice)==expected,"Cyclops decision differs from original method");++count;
        }}check((count==33600&&aims==0&&boxes==0&&flights==0&&down==0)||(count==0&&aims==36&&boxes==200&&flights==2&&down==60),"Incomplete original Cyclops comparison");std::cout<<count<<" original Cyclops decisions, "<<aims<<" original aiming segments, "<<boxes<<" world-converted player/suit boxes and "<<down<<" down-effect cases matched\n";
    }
    auto world=floorWorld();lp::Mission mission;mission.life=1000;mission.heat=100;mission.spawn={5000,0,0};mission.weapons[0].type=mission.weapons[1].type=-1;
    lp::MissionEnemy guard;guard.type=23;guard.life=500;guard.enabled=1;mission.enemies={guard};lp::Campaign game;game.reset(mission,world);
    auto force=[&](int action){game.reset(mission,world);auto& enemy=game.enemies[0];enemy.action=action;enemy.cyclops.active=true;enemy.guardState=action==1203?2:0;enemy.shotCooldown=1000;};
    {auto firing=mission;firing.spawn={0,20,0};firing.enemies[0].position={0,300,-1500};game.reset(firing,world);game.player.position=game.player.previous=firing.spawn;game.playerHistory.assign(10,{0,150,0});
        auto& enemy=game.enemies[0];enemy.position=firing.enemies[0].position;enemy.action=1204;enemy.cyclops.active=true;
        game.tick(world,{});check(game.projectiles.size()==1,"Cyclops could not shoot toward feet above the ground");
        enemy.shotCooldown=1000;for(int i=0;i<20;i++)game.tick(world,{});if(game.damageTaken!=300)throw std::runtime_error("Cyclops feet-directed projectile missed body: damage="+std::to_string(game.damageTaken)+" bullets="+std::to_string(game.projectiles.size())+" phase="+std::to_string(static_cast<int>(game.phase))+" playerY="+std::to_string(game.player.position.y));}
    force(1202);for(int i=0;i<9;i++)game.tick(world,{});check(game.enemies[0].guardState==1,"Cyclops opened before source frame 3");game.tick(world,{});
    check(game.enemies[0].guardState==2&&game.damageEnemy(0,1),"Cyclops did not become vulnerable on opening frame 3");
    force(1203);game.tick(world,{});check(game.enemies[0].guardState==3&&game.damageEnemy(0,1),"Closing Cyclops lost original vulnerability");
    for(int i=1;i<10;i++)game.tick(world,{});check(game.enemies[0].guardState==0&&!game.damageEnemy(0,1),"Cyclops stayed vulnerable after closing frame 3");
    force(1205);for(int i=0;i<90;i++)game.tick(world,{});
    check(std::abs(game.enemies[0].position.x+30)<1e-6&&game.enemies[0].position.y==300,"Cyclops lost 14/16 source-frame strafe directions or invented gravity");
    auto wall=[](double z){lp::CollisionTriangle triangle;triangle.vertices={lp::Vec3{-1000,-1000,z},lp::Vec3{1000,-1000,z},lp::Vec3{0,2000,z}};
        triangle.expanded=triangle.vertices;triangle.normal={0,0,1};triangle.minimum={-1000,-1000,z};triangle.maximum={1000,2000,z};return triangle;};
    for(int layer:{2,3,4}){auto collision=world;collision.layers[layer].push_back(wall(-10));force(1208);game.enemies[0].definition.position={0,300,-5000};
        for(int i=0;i<3;i++)game.tick(collision,{});check(std::abs(game.enemies[0].position.z-(layer==2?-20:60))<1e-6,"Cyclops body used visible-only walls or lost source normal separation");}
    {auto collision=world;collision.layers[4].push_back(wall(-15));collision.layers[3].push_back(wall(-5));force(1208);game.enemies[0].definition.position={0,300,-5000};
        for(int i=0;i<3;i++)game.tick(collision,{});check(std::abs(game.enemies[0].position.z-55)<1e-6,"Cyclops lost PLAYER-before-INVISIBLE collision priority");}
    for(int partial:{1,2,10,35}){
        force(1205);for(int i=0;i<partial;i++)game.tick(world,{});lp::Campaign copy;lp::decodeCampaignState(copy,lp::encodeCampaignState(game));
        for(int i=0;i<180;i++){game.tick(world,{});copy.tick(world,{});check(lp::campaignState(copy)==lp::campaignState(game),"Cyclops partial action changed across snapshot/checkpoint");}
    }
    force(1206);game.player.position=game.player.previous={40000,0,0};for(int i=0;i<900;i++)game.tick(world,{});
    check(game.enemies[0].cyclops.frame>=300,"Long Cyclops approach fixture ended unexpectedly");
    {lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(game));check(lp::campaignState(restored)==lp::campaignState(game),"Long committed Cyclops action was rejected by checkpoint validation");}
    force(1202);for(int i=0;i<10;i++)game.tick(world,{});check(game.damageEnemy(0,1000),"Open Cyclops could not be downed");
    check(game.enemies[0].health==500&&game.enemies[0].dead&&game.enemies[0].guardState==4,"Cyclops down did not retain original restored life and disabled body");
    for(int i=0;i<600;i++)game.tick(world,{});check(game.enemies[0].dead&&game.enemies[0].guardState==4,"Cyclops recovered before its 200-source-frame down wait");
    for(int i=0;i<120;i++)game.tick(world,{});check(!game.enemies[0].dead&&game.enemies[0].guardState<4,"Cyclops failed to right itself and recover");
    lp::Json reference;for(int fps:{30,60,144,1000}){game.reset(mission,world);lp::Clock clock;for(int frame=0;frame<fps*4;frame++)for(int steps=clock.advance(1./fps);steps>0;steps--)game.tick(world,{});
        auto state=lp::campaignState(game);if(reference.is_null())reference=state;else check(state==reference,"Cyclops simulation depends on presentation rate");}
    std::cout<<"Cyclops opening/closing vulnerability, source strafe, hover, down/recovery, partial checkpoints and display independence passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
