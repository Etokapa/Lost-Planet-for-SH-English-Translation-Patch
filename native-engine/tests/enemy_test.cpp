#include "campaign.hpp"
#include "queen_ai.hpp"
#include "source_collision.hpp"
#include "queen_reference_test.hpp"
#include <fstream>
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc>1){std::ifstream input(argv[1]);check(input.good(),"Missing original Queen trace");lp::test::QueenReference reference;if(argc>2)reference.assets=argv[2];std::string line;while(std::getline(input,line))reference.compare(line);
        check(reference.actions==9252&&reference.orders==1584&&reference.damages==384&&reference.contacts==8640,"Incomplete original Queen trace");
        std::cout<<reference.actions<<" original Queen actions, "<<reference.orders<<" decisions/RNG, "<<reference.damages<<" damage and "<<reference.contacts<<" authored contact cases matched\n";}
    lp::CollisionWorld world;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-20000,0,-20000},lp::Vec3{20000,0,-20000},lp::Vec3{0,0,20000}};floor.minimum={-20000,0,-20000};floor.maximum={20000,0,20000};floor.expanded=floor.vertices;floor.normal={0,4096,0};world.layers[0].push_back(floor);
    lp::Mission mission;mission.life=10000;mission.heat=1000;mission.weapons[0].type=mission.weapons[1].type=-1;
    lp::MissionEnemy enemy;enemy.life=10000;enemy.enabled=1;enemy.power[0]=90;enemy.position={0,0,-1500};enemy.weapon=0;enemy.movement=11;mission.enemies={enemy};
    for(int type:{15,22,31})for(int fps:{30,60,144,1000}){
        mission.enemies[0].type=type;lp::Campaign game;game.reset(mission,world);lp::Clock clock;int count=0;
        for(int frame=0;frame<fps*2;frame++)for(int remaining=clock.advance(1.0/fps);remaining>0;remaining--){
            if(type==31||type==22){game.enemies[0].action=type==31?1103:903;game.enemies[0].stateTime=0;}
            game.tick(world,{});for(auto cue:game.cues)if(cue.kind==lp::Cue::Shot){check(cue.weapon==lp::enemyWeaponType(type,0),"NPC ignored runtime weapon override");++count;}game.cues.clear();
        }
        // Each suit arm is selected by original (gameFrame & 2), so a ready
        // arm waits for its next two-source-frame window after its .6 s gate.
        if(count!=(type==15?4:6))throw std::runtime_error("NPC shot count type="+std::to_string(type)+" FPS="+std::to_string(fps)+" shots="+std::to_string(count));
        check(game.playerHistory.size()==10,"Original 10-position aim history not bounded");
    }
    for(int type:{22,31})for(int fps:{30,60,144,1000}){
        mission.enemies[0].type=type;mission.enemies[0].routine=1;mission.enemies[0].position={0,0,-5000};
        lp::Campaign game;game.reset(mission,world);lp::Clock clock;
        if(type==31){game.enemies[0].action=1104;game.enemies[0].yaw=3.141592653589793;}
        if(type==22){game.enemies[0].action=904;game.enemies[0].yaw=3.141592653589793;}
        for(int frame=0;frame<fps;frame++)for(int count=clock.advance(1.0/fps);count>0;count--)game.tick(world,{});
        double speed=type==22?600:800;
        check(std::abs(game.enemies[0].position.z-(-5000+speed))<1e-6,"NPC movement did not retain recovered per-second pace");
        check(game.enemies[0].position.y==0,"Suit lost ground height during movement");
    }
    mission.enemies[0].type=23;mission.enemies[0].position.y=170;lp::Campaign hovering;hovering.reset(mission,world);
    check(hovering.enemies[0].position.y==470,"Cyclops did not preserve original authored altitude plus 300");
    // Authored-size face with the fields required by the recovered collision
    // routine. The old giant generic-ray fixture had no normal/expanded face
    // and exceeded its original 32-bit cross/dot arithmetic envelope.
    lp::CollisionTriangle wall;wall.vertices={lp::Vec3{-500,-100,-1000},lp::Vec3{500,-100,-1000},lp::Vec3{0,1000,-1000}};wall.expanded=wall.vertices;wall.normal={0,0,1};wall.minimum={-500,-100,-1000};wall.maximum={500,1000,-1000};world.layers[2].push_back(wall);
    check(lp::sourceCollision(world,{0,150,-1500},{0,150,0},2).has_value(),"NPC obstruction fixture does not intersect its intended shot");
    mission.enemies[0].type=15;mission.enemies[0].position={0,0,-1500};lp::Campaign blocked;blocked.reset(mission,world);for(int i=0;i<90;i++)blocked.tick(world,{});
    check(blocked.shotSequence==0,"NPC fired through a visible wall");
    auto spiderMission=mission;spiderMission.enemies[0].type=10;spiderMission.enemies[0].range=1000;spiderMission.enemies[0].position={0,0,-150};spiderMission.enemies[0].power[0]=20;spiderMission.enemies[0].power[1]=10;
    lp::Campaign spider;spider.reset(spiderMission,world);spider.tick(world,{});
    check(spider.enemies[0].action==101,"Original zero-valued decision random should request a close spider attack immediately");
    spiderMission.enemies[0].position={0,0,-5000};spider.reset(spiderMission,world);spider.tick(world,{});
    check(spider.enemies[0].action==101,"Spider decision lost original X-only PointDistance behavior");
    spiderMission.enemies[0].position={5000,0,-5000};spider.reset(spiderMission,world);auto start=spider.enemies[0].position;
    for(int tick=0;tick<120;tick++)spider.tick(world,{});
    check(spider.enemies[0].position.x==start.x&&spider.enemies[0].position.z==start.z,"Strolling spider ignored original continuously renewed pause");
    spider.reset(spiderMission,world);spider.enemies[0].action=104;
    for(int tick=0;tick<62;tick++)spider.tick(world,{});
    check(spider.enemies[0].emerging(),"Generated spider emergence ended before 21 source frames");
    check(!spider.damageEnemy(0,100)&&spider.enemies[0].health==spiderMission.enemies[0].life,"Emerging spider accepted damage");
    auto emergingPosition=spider.enemies[0].position;
    check(!spider.enemyIntersection(spider.enemies[0],{emergingPosition.x-1000,emergingPosition.y+150,emergingPosition.z},{emergingPosition.x+1000,emergingPosition.y+150,emergingPosition.z}),"Emerging spider absorbed a projectile");
    check(!spider.enemyBlastIntersection(spider.enemies[0],emergingPosition,800),"Emerging spider accepted a blast hit");
    auto emergence=spider.enemies[0].animation(0);check(emergence.first==0&&emergence.second<=20,"Generated spider uses the wrong emergence animation");
    spider.tick(world,{});check(spider.enemies[0].spider.visual.motion.ending,"Spider emergence did not finish its 21 source samples");
    spider.tick(world,{});check(!spider.enemies[0].emerging(),"Spider did not leave emergence at the next source dispatch");
    check(spider.damageEnemy(0,100),"Spider remained invulnerable after emergence");
    auto spawned=spiderMission;spawned.enemies[0].enabled=0;spawned.objects.push_back({4,100,1,0,0,{}});
    spawned.events.push_back({0,3,{0,1,0,0,0,0},0,{}});spawned.triggers.push_back({0,0,7,{1,0,0,0,0,0},1});
    spider.reset(spawned,world);spider.tick(world,{});
    check(spider.enemies[0].reservedSpawn&&!spider.enemies[0].definition.enabled,"MDT spawn did not reserve its actor");spider.tick(world,{});
    check(spider.enemies[0].definition.enabled&&spider.enemies[0].emerging(),"MDT-spawned spider bypassed its original emergence state");
    spawned.enemies[0].position={0,0,-100};spider.reset(spawned,world);spider.tick(world,{});
    for(int tick=0;tick<12;tick++)spider.tick(world,{});
    check(spider.enemies[0].reservedSpawn&&!spider.enemies[0].definition.enabled&&spider.emptyEnemyTicks==0,"Nearby reserved actor spawned early or counted as all enemies dead");
    spider.enableCoop(world);spider.player.position={2000,0,2000};spider.actor(1).player.position={0,0,-100};spider.tick(world,{},{});
    check(spider.enemies[0].reservedSpawn,"Reserved actor spawned on top of the co-op guest");
    spider.actor(1).player.position={0,0,2000};spider.tick(world,{},{});check(spider.enemies[0].reservedSpawn,"Spawn admission invented a Z component absent from original PointDistance");
    spider.actor(1).player.position={2000,0,2000};spider.tick(world,{},{});check(!spider.enemies[0].reservedSpawn&&spider.enemies[0].definition.enabled,"Reserved actor did not spawn when both players passed its source admission threshold");
    auto wormMission=spiderMission;wormMission.enemies[0].type=14;wormMission.enemies[0].position={0,0,-100};
    wormMission.enemies[0].power[0]=37;wormMission.enemies[0].power[1]=999;
    lp::Campaign worm;worm.reset(wormMission,world);int originalHealth=worm.health;worm.tick(world,{});
    check(worm.health==originalHealth-37,"Walking worm contact must use power_1, not spider power_2");
    worm.reset(wormMission,world);worm.enemies[0].action=501;worm.enemies[0].worm.active=true;worm.enemies[0].worm.serialFrame=10;worm.enemies[0].yaw=0;
    worm.enemies[0].worm.attacking=true;
    worm.enemies[0].position={2000,0,-500};worm.player.position={0,1000,0};worm.tick(world,{});
    check(worm.enemies[0].position.x==2000&&worm.enemies[0].position.z<-500,"Attacking worm retargeted instead of retaining its entry heading");
    check(worm.enemies[0].position.y==0,"Worm invented altitude changes from unused Java scratch coordinates");
    check(worm.enemies[0].animation(0).second<11,"Worm attack animation did not wrap its original 11-frame cycle");
    auto mantisMission=wormMission;mantisMission.enemies[0].type=11;mantisMission.enemies[0].position={};
    lp::Campaign mantis;mantis.reset(mantisMission,world);mantis.enemies[0].action=205;mantis.enemies[0].yaw=0;mantis.player.position={2000,0,0};
    for(int tick=0;tick<3;tick++)mantis.tick(world,{});
    check(std::abs(mantis.enemies[0].yaw-3.141592653589793*.05)<1e-7,"Mantis turn did not preserve original 10-percent source-frame easing");
    mantis.reset(mantisMission,world);mantis.enemies[0].action=200;mantis.player.position={2000,0,0};mantis.tick(world,{});
    check(std::abs(mantis.enemies[0].position.y+1000)<1e-7&&mantis.enemies[0].emerging(),"Mantis entrance did not begin below its authored position");
    check(!mantis.damageEnemy(0,1000),"Mantis took damage during entrance");
    for(int tick=0;tick<14;tick++)mantis.tick(world,{});
    check(mantis.enemies[0].position.y<0&&mantis.enemies[0].animation(1).second==4,"Mantis entrance did not advance height and animation together");
    for(int tick=0;tick<3;tick++)mantis.tick(world,{});
    check(mantis.enemies[0].mantis.motion.ending&&mantis.enemies[0].position.y==0,"Mantis entrance did not restore its authored height after six source frames");
    check(mantis.enemies[0].emerging(),"Mantis lost immunity before the next source dispatch");mantis.tick(world,{});
    check(!mantis.enemies[0].emerging(),"Mantis did not leave its completed entrance at the next source dispatch");
    check(mantis.effects.emitted[static_cast<size_t>(lp::EffectKind::SnowBurst)]==9,"Mantis entrance snow bursts repeated or missed original source-frame events");
    for(int type:{11,20}){auto death=mantisMission;death.enemies[0].type=type;lp::Campaign dying;dying.reset(death,world);dying.damageEnemy(0,100000);dying.cues.clear();int count=0;
        for(int tick=0;tick<30;tick++){dying.tick(world,{});for(auto cue:dying.cues)if(cue.kind==lp::Cue::SourceEffect&&cue.weapon==(type==11?21:22)){++count;check(tick==(type==11?14:15),"Boss death sound did not occur at source frame five");}dying.cues.clear();}
        check(count==1,"Boss death sound missing or repeated");}
    auto queenMission=mantisMission;queenMission.enemies[0].type=20;lp::Campaign queen;queen.reset(queenMission,world);
    queen.player.position={2000,0,0};queen.enemies[0].action=602;queen.enemies[0].queen.active=true;queen.enemies[0].queen.startCount=21;queen.enemies[0].yaw=0;
    for(int tick=0;tick<72;tick++)queen.tick(world,{});
    check(queen.enemies[0].action==602&&std::abs(queen.enemies[0].yaw-72*3.141592653589793/180)<1e-7&&queen.enemies[0].position.y==100,"Queen 90-degree turn lost its authored movement phase/root position");
    for(int tick=0;tick<18;tick++)queen.tick(world,{});
    check(queen.enemies[0].action==602&&std::abs(queen.enemies[0].yaw-72*3.141592653589793/180)<1e-7,"Queen turn did not retain its source-frame pause");
    for(int tick=0;tick<3;tick++)queen.tick(world,{});
    check(std::abs(queen.enemies[0].yaw-lp::queenBearing({0,100,0},queen.player.position)*3.141592653589793/180)<1e-6,"Queen delayed alignment lost the original bearing function");
    queen.reset(queenMission,world);queen.player.position={0,0,-4000};queen.enemies[0].queen.startCount=21;queen.enemies[0].yaw=0;auto rng=queen.rng;queen.tick(world,{});
    check(queen.enemies[0].action==606&&queen.rng==rng,"Distant Queen decision invented a GRandom draw or failed to attack");
    queen.reset(queenMission,world);queen.player.position={1000,0,-std::sqrt(3000000.)};queen.enemies[0].action=606;queen.enemies[0].queen.active=true;queen.enemies[0].yaw=0;
    for(int tick=0;tick<3;tick++)queen.tick(world,{});
    check(std::abs(queen.enemies[0].yaw-21*3.141592653589793/180)<1e-7,"Queen sweep lost original 70-percent source-frame tracking");
    for(int fps:{30,60,144,1000}){
        auto startup=queenMission;startup.spawn={0,0,-4000};lp::Campaign game;game.reset(startup,world);lp::Clock clock;auto rng=game.rng;
        for(int frame=0;frame<fps*3;frame++)for(int n=clock.advance(1./fps);n>0;n--)game.tick(world,{});
        check(game.ticks==90&&game.enemies[0].queen.startCount==21&&game.enemies[0].action==606&&game.enemies[0].queen.serialFrame==9&&game.rng==rng,"Queen startup/action pace changed with presentation rate");
    }
    for(int phase=0;phase<3;phase++){
        auto fatal=queenMission;fatal.spawn={0,0,-5000};lp::Campaign game;game.reset(fatal,world);game.ticks=phase;check(game.damageEnemy(0,100000),"Queen fatal fixture rejected hit");
        int wait=(3-phase)%3;for(int step=0;step<wait;step++){game.tick(world,{});check(game.enemies[0].queen.serialFrame==0,"Queen death dispatched off source boundary");}
        game.tick(world,{});check(game.enemies[0].queen.serialFrame==1&&game.enemies[0].queen.showLife,"Queen death skipped its initial visible health bar");
        lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(game));int sound=0;
        for(int step=1;step<216;step++){game.tick(world,{});restored.tick(world,{});check(lp::campaignState(game)==lp::campaignState(restored),"Natural Queen death checkpoint differs");
            for(auto cue:game.cues)if(cue.kind==lp::Cue::SourceEffect&&cue.weapon==22){++sound;check(step==15,"Queen death sound missed source frame five");}game.cues.clear();
            if(step==15)check(!game.enemies[0].queen.showLife,"Queen health bar did not hide at source frame five");
            if(step==192)check(game.enemies[0].queen.frozen,"Queen untextured material did not start at source frame 64");}
        check(sound==1&&game.enemies[0].removed&&game.enemies[0].queen.serialFrame==72,"Queen death removal/sound repeated or ended early");
    }
    std::cout<<"Recovered soldier fire gate, suit weapon overrides/independent arms, historical aiming and line of sight passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
