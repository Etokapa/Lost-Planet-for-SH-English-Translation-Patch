#include "campaign.hpp"
#include "state_codec.hpp"
#include <iostream>
#include <fstream>
#include <sstream>

void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc==3&&std::string(argv[1])=="--original-triggers"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original enemy trigger trace");std::string line;int compared=0,objects=0;
        lp::Campaign game,resumed;lp::CollisionWorld world;
        while(std::getline(file,line))if(line.starts_with("enemyTrigger,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int mode,type,state,lifetime,call,flags,emptyCount;
            check(static_cast<bool>(row>>tag>>mode>>type>>state>>lifetime>>call>>flags>>emptyCount),"Malformed original enemy trigger row");
            if(call==0){lp::Mission mission;mission.life=1000;mission.heat=500;mission.spawn={0,0,0};mission.weapons[0].type=mission.weapons[1].type=-1;
                lp::MissionEnemy enemy;enemy.type=type;enemy.life=100;enemy.enabled=state&1;mission.enemies={enemy};
                mission.triggers.push_back({0,0,4,{mode,0,2,0,0,0},lifetime});mission.events.push_back({0,20,{1,1,0,0,0,0},0,{}});game.reset(mission,world);
                auto& actor=game.enemies[0];actor.dead=state==0;actor.removed=state==0&&type!=23;actor.reservedSpawn=(state&2)!=0;
                actor.definition.enabled=(state&1)&&!(state&2);
                actor.hitPending=(state&1)!=0;
                if(type==23&&actor.dead){actor.guardState=4;actor.action=1212;actor.cyclops.active=true;}
                game.kills=state;lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));
            }
            if(mode==0&&call==2)game.enemies[0].hitPending=resumed.enemies[0].hitPending=(state&1)!=0;
            for(int substep=0;substep<3;substep++){
                // Preserve trigger inputs while keeping live actors away from
                // contact. Native reservations are disabled pending admission;
                // enabled+reserved source input has the same nonempty outcome.
                for(auto* run:{&game,&resumed}){run->eventFlags=0;auto& actor=run->enemies[0];actor.definition.enabled=(state&1)&&!(state&2);actor.reservedSpawn=(state&2)!=0;
                    actor.position=actor.previous={0,10000,0};actor.shotCooldown=1000;
                    if(type==10)actor.action=104;
                    run->tick(world,{},{});}
                check(game.eventFlags==static_cast<unsigned>(substep==0?flags:0),"Enemy trigger dispatch differs from original source cadence");
                check(lp::campaignState(game)==lp::campaignState(resumed),"Enemy trigger snapshot continuation diverged");
            }
            if((state&2)||((state&1)&&type!=13)){check(game.emptyEnemyTicks==0,"Active/reserved actor counted as empty");}
            else check(game.emptyEnemyTicks==std::min(9,emptyCount*3),"Original empty-source counter differs");
            ++compared;
        }
        else if(line.starts_with("objectTrigger,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int type,initial,condition,lifetime,call,enabled,active,flags,latch;
            check(static_cast<bool>(row>>tag>>type>>initial>>condition>>lifetime>>call>>enabled>>active>>flags>>latch),"Malformed original object toggle/trigger row");
            if(call==0){lp::Mission source;source.life=1000;source.heat=500;source.weapons[0].type=source.weapons[1].type=-1;source.objects.push_back({type,10,1,0,0,{}});
                source.events={{0,6,{0,1,0,0,0,0},0,{}},{0,20,{1,1,0,0,0,0},0,{}}};
                source.triggers={{0,0,3,{-1,0,0,0,0,0},1},{0,1,7,{1,0,0,0,0,0},lifetime}};
                game.reset(source,world);game.objectInside[0]=initial!=0;lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));}
            for(auto* run:{&game,&resumed}){run->mission.events[0].parameters[1]=call==2?2:enabled;run->triggerRemaining[0]=1;}
            for(int substep=0;substep<3;substep++){
                for(auto* run:{&game,&resumed}){run->eventFlags=0;run->player.position=run->player.previous={(type==4?active:!active)?0.:200.,0,0};run->player.velocityY=0;run->tick(world,{});}
                if(game.eventFlags!=static_cast<unsigned>(substep==0?flags:0)||game.objectInside[0]!=(latch!=0))throw std::runtime_error("Object toggle/entry latch differs from original: "+line);
                check(lp::campaignState(game)==lp::campaignState(resumed),"Disabled object latch diverged after snapshot continuation");}
            ++objects;
        }
        check(compared==1024&&objects==192,"Incomplete original enemy/object trigger comparison");
        auto notificationMission=[](int type){lp::Mission source;source.life=1000;source.heat=500;source.spawn={5000,0,0};source.weapons[0].type=source.weapons[1].type=-1;
            lp::MissionEnemy enemy;enemy.type=type;enemy.life=500;enemy.enabled=1;source.enemies={enemy};
            source.triggers.push_back({0,0,4,{1,0,0,0,0,0},-1});source.events.push_back({0,20,{1,1,0,0,0,0},0,{}});return source;};
        for(int type:{10,11,14,15,20,22,31}){game.reset(notificationMission(type),world);game.enemies[0].dead=true;game.enemies[0].health=0;
            game.tick(world,{});check(game.eventFlags==0,"Dying enemy notified before its death sequence ended");
            game.enemies[0].removed=true;game.enemies[0].definition.enabled=0;
            for(int i=0;i<3;i++)game.tick(world,{});check(game.eventFlags==1,"Finished enemy death notification was lost");}
        game.reset(notificationMission(23),world);
        for(int cycle=0;cycle<2;cycle++){auto& guardian=game.enemies[0];guardian.dead=false;guardian.guardState=2;guardian.health=500;
            check(game.damageEnemy(0,1000),"Guardian notification fixture did not down its target");game.eventFlags=0;game.tick(world,{});
            check(game.eventFlags==1&&guardian.deathNotified&&!guardian.removed,"Guardian down notification was delayed/lost on reused actor");
            game.eventFlags=0;game.tick(world,{});game.tick(world,{});check(game.eventFlags==0,"Guardian down notification duplicated between source calls");}
        for(int actor:{0,1})for(int defence:{0,1000}){
            auto source=notificationMission(15);source.triggers[0].parameters[0]=0;source.enemies[0].life=10000;source.enemies[0].defence=defence;
            game.reset(source,world);if(actor)game.enableCoop(world);
            {lp::Campaign::ActorScope owner(game,actor);game.damageEnemy(0,10);game.damageEnemy(0,10);}
            check(game.enemies[0].hitPending,"Valid/defended damage did not latch the hit event");
            auto health=game.enemies[0].health;game.tick(world,{},{});check(game.eventFlags==1&&!game.enemies[0].hitPending,"Two pre-boundary hits were lost/not coalesced");
            check(health==(defence?10000:9980),"Hit notification changed armour/damage arithmetic");
            for(int i=0;i<2;i++){game.eventFlags=0;game.tick(world,{},{});check(game.eventFlags==0,"Hit notification repeated without a new hit");}
            game.triggerRemaining[0]=0;{lp::Campaign::ActorScope owner(game,actor);game.damageEnemy(0,10);}
            game.tick(world,{},{});check(game.enemies[0].hitPending&&game.eventFlags==0,"Disabled trigger discarded a pending hit");
            lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));game.triggerRemaining[0]=resumed.triggerRemaining[0]=-1;
            for(int i=0;i<3;i++){game.tick(world,{},{});resumed.tick(world,{},{});check(lp::campaignState(game)==lp::campaignState(resumed),"Pending host/guest hit diverged after snapshot");}
            check(game.eventFlags==1&&!game.enemies[0].hitPending,"Restored pending hit did not reach its re-enabled trigger");
        }
        {auto source=notificationMission(15);source.triggers[0].parameters[0]=0;source.triggers[0].lifetime=0;
            source.triggers.push_back({0,1,4,{2,0,1,0,0,0},1});source.events.push_back({0,3,{0,1,0,0,0,0},0,{}});
            game.reset(source,world);game.damageEnemy(0,10);game.kills=1;game.tick(world,{});
            check(game.enemies[0].reservedSpawn&&game.enemies[0].hitPending,"Slot re-enable discarded the original unconsumed hit latch");
            game.triggerRemaining[0]=-1;for(int i=0;i<3;i++)game.tick(world,{});
            check(game.eventFlags==1&&!game.enemies[0].hitPending,"Reused slot lost its pending hit notification");}
        std::cout<<compared<<" original enemy trigger calls and "<<objects<<" object toggle/entry calls matched native substep/checkpoint continuation; delayed deaths, repeated guardian downs and host/guest hit latches passed\n";return 0;
    }
    if(argc==3&&std::string(argv[1])=="--original-events"){
        std::ifstream source(argv[2]);check(source.good(),"Missing original event trace");std::string line;int compared=0;
        while(std::getline(source,line))if(line.starts_with("eventFlags,")&&!line.starts_with("eventFlags,initial")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int initial,flag,value,named,root,flags,success,failure;
            check(static_cast<bool>(row>>tag>>initial>>flag>>value>>named>>root>>flags>>success>>failure),"Malformed original event row");
            lp::Mission mission;mission.life=1000;mission.heat=100;mission.weapons[0].type=mission.weapons[1].type=-1;
            mission.objects.push_back({4,100,1,0,0,{}});mission.triggers.push_back({1,0,7,{1,0,0,0,0,0},1});
            mission.events={{0,root,{},1,{}},{0,20,{flag,value,0,0,0,0},1,{}},
                {0,22,{flag,0,0,0,0,named?-200:2},named?-100:1,{}},{100,2,{1,0,0,0,0,0},0,{}},{200,2,{},0,{}}};
            lp::Campaign game;lp::CollisionWorld world;game.reset(mission,world);game.eventFlags=static_cast<std::uint32_t>(initial);game.tick(world,{});
            check(game.eventFlags==static_cast<std::uint32_t>(flags)&&game.pendingSuccess==(success!=0)&&game.pendingFailure==(failure!=0),"Native event flags/relative/named branch differs from original method");++compared;
        }
        check(compared==2560,"Incomplete original flag/branch comparison");std::cout<<compared<<" original event flags, both branches and named/relative chains matched\n";return 0;
    }
    // Small linked-slot fixture: killed children can respawn, dead generators
    // cannot; broken generator art is not an enemy or an objective blocker.
    lp::Mission fixture;fixture.life=1000;fixture.heat=200;fixture.weapons[0].rounds=100;
    lp::MissionEnemy generator;generator.type=12;generator.life=1000;generator.enabled=1;generator.cycle=5;generator.parent=1;
    lp::MissionEnemy debris;debris.type=13;debris.life=100;
    lp::MissionEnemy child;child.type=10;child.life=500;child.parent=0;
    fixture.enemies={generator,debris,child};lp::CollisionWorld empty;lp::Campaign game;game.reset(fixture,empty);
    for(int i=0;i<15;i++)game.tick(empty,{});
    check(game.enemies[2].definition.enabled&&game.enemies[2].action==104,"Generator did not activate its linked child at its original cycle");
    game.damageEnemy(2,1000);for(int i=0;i<90;i++)game.tick(empty,{});
    check(!game.enemies[2].dead&&game.enemies[2].health==500,"Generator failed to reuse the dead child slot");
    game.damageEnemy(0,2000);check(game.enemies[0].removed&&game.enemies[1].definition.enabled,"Generator death did not enable original broken model");
    check(!game.damageEnemy(1,2000),"Broken generator accepted weapon damage");
    game.damageEnemy(2,1000);for(int i=0;i<120;i++)game.tick(empty,{});
    check(game.enemies[2].dead,"Destroyed generator continued spawning");
    if(argc>1){
        std::filesystem::path root=argv[1];auto manifest=lp::readJson(root/"manifest.json");
        auto world=lp::CollisionWorld::decode(lp::readBinary(root/lp::assetByKey(manifest.at("assets"),"stage.jar!/stage1Area1.elv").at("file").get<std::string>()));
        auto load=[&](int number){return lp::Mission::decode(lp::readBinary(root/lp::assetByKey(manifest.at("assets"),"mission.jar!/mis_1_"+std::to_string(number)+".mdt").at("file").get<std::string>()));};
        std::array<int,2> referenceTicks{-1,-1};
        for(int number:{3,4})for(int fps:{30,60,144,1000}){
            auto mission=load(number);lp::Campaign run;run.reset(mission,world);run.missionKey="1-"+std::to_string(number);
            for(auto& enemy:run.enemies)enemy.definition.power[0]=enemy.definition.power[1]=0;
            if(number==4){run.player.position=run.player.previous=run.mission.objects[3].position;}
            lp::Clock clock;int frames=0,referenceHits=0;
            while(!run.missionCompleted&&frames++<fps*25){
                for(int ticks=clock.advance(1.0/fps);ticks>0;ticks--){
                    if(run.phase==lp::CampaignPhase::Dialogue){run.tick(world,{0,0,0,0,lp::Confirm});continue;}
                    if(run.missionCompleted)break;
                    if(number==3){
                        // Distinct generator deaths must dispatch each named
                        // dialogue/flag event without clearing the level early.
                        if(run.ticks%30==0){for(size_t i=0;i<4;i++)if(!run.enemies[i].dead){run.damageEnemy(i,5000);break;}}
                        if(run.ticks>150)for(size_t i=4;i<run.enemies.size();i++)run.damageEnemy(i,5000);
                    }else{
                        if(run.ticks==1)check(run.enemies[0].definition.enabled&&run.enemies[0].action==200,"Boss appearance event was not dispatched");
                        if(run.ticks>=30&&!run.enemies[0].dead){if(run.damageEnemy(0,50000))++referenceHits;}
                        if(run.mission.objects[4].enabled){check(run.mission.objects[5].enabled==0,"Boss exit warning was not disabled");
                            run.player.position=run.player.previous=run.mission.objects[4].position;}
                    }
                    run.tick(world,{});run.cues.clear();
                }
            }
            check(run.missionCompleted,"Chapter objective fixture failed to complete");
            auto& reference=referenceTicks[number-3];if(reference<0)reference=run.ticks;
            check(run.ticks==reference,"Chapter objective timing depends on presentation FPS");
            // After the first generator advice, the other branches stop on
            // its flag. These are dialogue suppression, not objective flags.
            if(number==3)check(run.eventFlags==1,"Generator death advice/flag branches differ from the original script");
            else check(referenceHits==1&&run.mission.music==1&&run.ticks>=198,"Boss death animation/event/music/exit chain did not execute once");
            run.acknowledge();check(run.phase==lp::CampaignPhase::Menu,"Chapter results continuation softlocked");
            std::cout<<fps<<" FPS Mission "<<number<<" script fixture: ticks="<<run.ticks<<" kills="<<run.kills<<" flags="<<run.eventFlags<<'\n';
        }
    }
    std::cout<<"Generator lifecycle, linked slots, chapter events and results passed (script fixtures, not traversal parity)\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
