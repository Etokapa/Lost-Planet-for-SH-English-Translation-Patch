#include "campaign.hpp"
#include "worm_ai.hpp"
#include "worm_physics.hpp"
#include "state_codec.hpp"
#include "worm_reference_test.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc>1&&std::string_view(argv[1])!="--assets"){std::ifstream input(argv[1]);check(input.good(),"Missing original-JAR worm trace");std::string line;int count=0;lp::test::WormReference reference;
        while(std::getline(input,line)){if(reference.compare(line))continue;if(line.starts_with("wormDecision,")&&line.size()>13&&line[13]>='0'&&line[13]<='9'){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int dx,dz,home,walk,high,frame,index,expected;
            check(static_cast<bool>(row>>tag>>dx>>dz>>home>>walk>>high>>frame>>index>>expected),"Malformed original worm decision row");
            int actual=lp::wormDecision(static_cast<int>(std::hypot(dx,dz)),home,lp::originalDecisionDistance({static_cast<double>(dx),0,static_cast<double>(dz)},{}),walk,high!=0,frame,index);
            if(actual!=expected)throw std::runtime_error("Original worm decision mismatch: "+line);++count;}}
        check((count==11700&&reference.actions==0&&reference.sequences==0&&reference.contacts==0&&reference.damages==0&&reference.effects==0&&reference.lifecycles==0&&reference.signals==0)||(count==0&&reference.actions==6610&&reference.effects==6610&&reference.sequences==1080&&reference.contacts==320&&reference.damages==16&&reference.lifecycles==180&&reference.signals==96),"Incomplete original-JAR worm trace");std::cout<<count<<" worm decisions, "<<reference.actions<<" actions/effect records, "<<reference.sequences<<" serial updates, "<<reference.contacts<<" contacts, "<<reference.damages<<" damage/death cases, "<<reference.lifecycles<<" lifecycle states and "<<reference.signals<<" death signals match untouched original JAR\n";
    }
    check(lp::wormDecision(2500,3000,0,31,true,0,0)==501,"Worm distance/gate boundary changed");
    check(lp::wormDecision(2501,3000,0,31,true,0,0)==504&&lp::wormDecision(2500,3001,0,31,true,0,0)==504,"Worm lost real-distance return thresholds");
    check(lp::wormDecision(1000,0,400,0,false,0,0)==500&&lp::wormDecision(1000,0,475,0,false,0,0)==501,"Worm stroll/attack bands changed");
    lp::CollisionWorld world;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-20000,0,-20000},lp::Vec3{20000,0,-20000},lp::Vec3{0,0,20000}};
    floor.minimum={-20000,0,-20000};floor.maximum={20000,0,20000};floor.expanded=floor.vertices;floor.normal={0,1,0};world.layers[0].push_back(floor);
    check(lp::keepTrilidAboveGround(world,{0,-400,0},200).y==140&&lp::keepTrilidAboveGround(world,{0,200,0},200).y==200,"Trilid did not recover from a buried flight position");
    {auto decks=world;auto upper=floor;
        for(auto& vertex:upper.vertices)vertex.y=1500;
        upper.expanded=upper.vertices;upper.minimum.y=upper.maximum.y=1500;decks.layers[0].push_back(upper);
        check(lp::keepTrilidAboveGround(decks,{0,100,0},1700).y==1640&&lp::keepTrilidAboveGround(decks,{0,200,0},300).y==200,
            "Trilid recovered to the wrong floor of a stacked level");}
    lp::Mission mission;mission.life=10000;mission.heat=1000;mission.spawn={1000,0,-1000};mission.weapons[0].type=mission.weapons[1].type=-1;
    lp::MissionEnemy source;source.type=14;source.life=1000;source.enabled=1;source.range=2048;mission.enemies={source};
    for(int fps:{30,60,144,1000}){lp::Campaign game;game.reset(mission,world);lp::Clock clock;
        for(int frame=0;frame<fps*2;frame++)for(int n=clock.advance(1./fps);n>0;n--){if(game.ticks==30)game.player.position={-1000,0,-1000};game.tick(world,{});}
        const auto& worm=game.enemies[0];check(std::abs(worm.position.x-420)<1e-6&&std::abs(worm.position.z+420)<1e-6,"Worm source fixed-point 30-unit endpoints changed across display rates");
        check(std::abs(worm.yaw-3.141592653589793/4)<1e-8&&worm.worm.fixedTarget,"Worm invented continuous homing instead of its source fixed heading");
        check(worm.worm.walkTicks==60&&std::abs(worm.animation(1).second-2)<1e-7,"Worm walk animation restarted at each forced source decision");
    }
    mission.spawn={3000,0,0};lp::Campaign home;home.reset(mission,world);for(int i=0;i<30;i++)home.tick(world,{});
    check(home.enemies[0].action==504&&std::abs(home.enemies[0].position.x)<1e-6&&std::abs(home.enemies[0].position.z+300)<1e-6,"Worm return lost source truncation of the fractional lateral input");
    {auto loopMission=mission;loopMission.spawn={1000,0,-1000};lp::Campaign loop;loop.reset(loopMission,world);
        bool crossed=false;for(int step=0;step<90;step++){loop.tick(world,{});const auto& pose=loop.enemies[0].worm.visual;
            if(pose.motion.pose==0&&pose.previousPose==0&&pose.previousPoseFrame==16&&pose.motion.poseFrame==0){auto sample=loop.enemies[0].animation(.5);check(sample.second>16&&sample.second<17,"Worm animation loop interpolated backwards through its entire clip");crossed=true;break;}}
        check(crossed,"Natural worm sequence never crossed the walking animation loop");}
    for(int checkpoint:{1,2,4,5}){
        lp::Campaign expected;expected.reset(mission,world);for(int tick=0;tick<checkpoint;tick++)expected.tick(world,{});
        lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(expected));
        for(int tick=0;tick<90;tick++){expected.tick(world,{});resumed.tick(world,{});check(lp::campaignState(expected)==lp::campaignState(resumed),"Worm partial source step changed after checkpoint");}
    }
    lp::CollisionWorld empty;lp::WormMotion motion;lp::Vec3 airborne{0,200,0};
    for(int tick=0;tick<30;tick++)airborne=lp::advanceWormMotion(motion,airborne,0,world);
    check(airborne.y==200&&airborne.z==-300,"Worm invented ground following/height correction");
    motion={};lp::Vec3 falling{0,200,0};
    for(int tick=0;tick<6;tick++)falling=lp::advanceWormDeath(motion,falling,world);
    check(falling.y==120,"Worm death must descend 40 units per source update, not use gravity");
    for(int tick=0;tick<12;tick++)falling=lp::advanceWormDeath(motion,falling,world);
    check(falling.y==0,"Worm death must stop at original ground elevation");
    motion={};falling={0,200,0};for(int tick=0;tick<12;tick++)falling=lp::advanceWormDeath(motion,falling,empty);
    check(falling.y==200,"Failed original death-floor query must retain height");
    lp::CollisionTriangle wall;wall.vertices={lp::Vec3{-1000,-1000,-20},lp::Vec3{1000,-1000,-20},lp::Vec3{0,2000,-20}};
    wall.expanded=wall.vertices;wall.normal={0,0,1};wall.minimum={-1000,-1000,-20};wall.maximum={1000,2000,-20};
    for(int layer:{0,1,2,3,4}){
        auto blocked=empty;blocked.layers[layer].push_back(wall);motion={};lp::Vec3 point{};
        for(int tick=0;tick<3;tick++)point=lp::advanceWormMotion(motion,point,0,blocked);
        check(point.z==((layer==0||layer==2||layer==4)?50:-30),"Worm collision used wrong layers or lost 70-unit separation");
    }
    auto contactMission=mission;contactMission.spawn={};contactMission.enemies[0].position={0,0,-250};contactMission.enemies[0].power[0]=37;
    lp::Campaign contact;contact.reset(contactMission,world);contact.enemies[0].action=506;contact.enemies[0].worm.active=true;
    auto life=contact.health;contact.tick(world,{});check(contact.health==life-37,"Worm contact lost the original 300-unit sphere");
    contactMission.vehicles.push_back({0,4000,500,180,0,0,{}});contact.reset(contactMission,world);check(contact.mountOrExit(),"Worm ram fixture could not mount suit");
    contact.enemies[0].action=506;contact.enemies[0].worm.active=true;
    for(int tick=0;tick<3;tick++)contact.tick(world,{});
    check(contact.enemies[0].health==800&&contact.vehicles[0].health==4000&&contact.health==life,"Suit ram must damage worm by 200 once per source update, not its pilot");
    contactMission.vehicles.clear();contactMission.spawn={5000,0,5000};contact.reset(contactMission,world);contact.enableCoop(world);contact.actor(1).player.position={0,0,-250};
    contact.tick(world,{},{});check(contact.health==life&&contact.actor(1).health==life-37,"Worm contact must check guest independently of selected AI target");
    for(int phase=0;phase<3;phase++){
        lp::Campaign dying;dying.reset(mission,world);dying.ticks=phase;dying.enemies[0].position.y=200;
        check(dying.damageEnemy(0,10000),"Worm fatal fixture rejected hit");check(dying.cues.empty(),"Worm death sound emitted outside its action callback");
        int wait=(3-phase)%3;for(int step=0;step<wait;step++){dying.tick(world,{});check(dying.enemies[0].worm.serialFrame==0&&dying.cues.empty(),"Worm death advanced off source boundary");}
        dying.tick(world,{});check(dying.enemies[0].worm.serialFrame==1&&dying.cues.size()==1&&dying.cues[0].kind==lp::Cue::SpiderDeath,"Worm source frame zero did not own death sound");
        lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(dying));
        for(int step=0;step<27;step++){dying.tick(world,{});restored.tick(world,{});check(lp::campaignState(dying)==lp::campaignState(restored),"Natural worm death checkpoint differs");}
        check(dying.enemies[0].removed&&dying.enemies[0].worm.frozen&&dying.enemies[0].worm.serialFrame==10&&dying.effects.emitted[static_cast<int>(lp::EffectKind::AkridSplash)]==1&&dying.effects.emitted[static_cast<int>(lp::EffectKind::AkridDissolve)]==2,"Worm source death removal/material/splash events differ");
    }
    // A consumed original isDead notification is independent of whether this
    // reused slot is already alive again. No duplicate death trigger on resume.
    for(int phase=0;phase<3;phase++){
        auto signalMission=mission;signalMission.spawn={5000,700,5000};signalMission.enemies[0].position={0,100,0};
        signalMission.events={{1,20,{1,1,0,0,0,0},0,{}}};signalMission.triggers={{1,0,4,{1,0,0,0,0,0},-1}};
        lp::Campaign signal;signal.reset(signalMission,{});signal.ticks=phase;signal.enemies[0].worm.deadSignal=true;
        lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(signal));
        for(int i=0;i<4;i++){signal.tick({},{});resumed.tick({},{});check(lp::campaignState(signal)==lp::campaignState(resumed),"Retained worm death notification changed after checkpoint");}
        check(!signal.enemies[0].dead&&!signal.enemies[0].worm.deadSignal&&signal.eventFlags==1,"Alive reused worm lost its unconsumed original death notification");
        signal.eventFlags=0;for(int i=0;i<4;i++)signal.tick({},{});check(signal.eventFlags==0,"Worm death notification fired twice");
    }
    {
        auto pendingMission=mission;pendingMission.spawn={0,700,0};pendingMission.enemies[0].enabled=0;pendingMission.enemies[0].position={0,100,0};
        lp::Campaign pending;pending.reset(pendingMission,{});pending.enemies[0].reservedSpawn=true;pending.tick({},{});
        pending.player.position.x=3000;pending.tick({},{});pending.tick({},{});
        check(!pending.enemies[0].definition.enabled,"Worm reservation was admitted between original source callbacks");
        pending.tick({},{});check(pending.enemies[0].definition.enabled&&pending.enemies[0].action==0&&pending.enemies[0].worm.deferOrder,"Reserved worm skipped its original order/DriveEnemy boundary");
        lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(pending));
        for(int i=0;i<5;i++){pending.tick({},{});resumed.tick({},{});check(lp::campaignState(pending)==lp::campaignState(resumed),"Deferred worm order did not survive a partial checkpoint");}
        check(pending.enemies[0].action==504&&pending.enemies[0].worm.serialFrame==1,"Admitted worm did not resume its source action on the next source callback");
    }
    if(argc>1&&std::string_view(argv[1])=="--assets"){
        check(argc>=3,"Supply converted assets for worm audit");std::filesystem::path root=argv[2];auto manifest=lp::readJson(root/"manifest.json");lp::Json report=lp::Json::array();
        auto input=[&](const std::string& key){return lp::readBinary(root/lp::assetByKey(manifest.at("assets"),key).at("file").get<std::string>());};
        auto source51=lp::Mission::decode(input("mission.jar!/mis_5_1.mdt"));
        auto hive=lp::CollisionWorld::decode(input("stage.jar!/stage"+std::to_string(source51.map+1)+"Area1.elv"));
        auto trilid=std::find_if(source51.enemies.begin(),source51.enemies.end(),[](const auto& e){return e.type==14&&e.enabled;});
        check(trilid!=source51.enemies.end(),"Mission 5-1 lacks its active Trilid");
        auto hiveFloor=hive.ground(trilid->position,32767);
        check(hiveFloor.has_value(),"Missing Mission 5-1 flight terrain");
        auto hiveMission=mission;hiveMission.enemies={*trilid};
        lp::Campaign hiveFlight;hiveFlight.reset(hiveMission,hive);
        auto& flyer=hiveFlight.enemies.front();flyer.position=trilid->position;flyer.position.y=*hiveFloor-200;
        flyer.action=506;flyer.worm.active=true;flyer.worm.home.y=trilid->position.y+300;
        hiveFlight.tick(hive,{});
        check(flyer.position.y>=*hiveFloor&&flyer.previous.y>=*hiveFloor,"Mission 5-1 Trilid stayed under its actual flight surface");
        int total=0,enables=0,reuse=0,generators=0;
        for(const auto& asset:manifest.at("assets")){auto key=asset.at("key").get<std::string>();if(!key.ends_with(".mdt"))continue;
            auto source=lp::Mission::decode(lp::readBinary(root/asset.at("file").get<std::string>()));int worms=0,enabled=0,calls=0,reused=0;
            generators+=static_cast<int>(std::count_if(source.enemies.begin(),source.enemies.end(),[](const auto& enemy){return enemy.type==16;}));
            for(size_t index=0;index<source.enemies.size();index++)if(source.enemies[index].type==14){
                const auto& worm=source.enemies[index];check(worm.range>0,"Authored worm has invalid modulo range");++worms;enabled+=worm.enabled!=0;int count=0;
                for(const auto& event:source.events)if(event.type==3&&event.parameters[0]==static_cast<int>(index)&&event.parameters[1]==1)++count;
                calls+=count;reused+=count>1||(worm.enabled&&count>0);
            }
            if(worms){total+=worms;enables+=calls;reuse+=reused;report.push_back({{"mission",key},{"worms",worms},{"initiallyEnabled",enabled},{"enableEvents",calls},{"potentiallyReused",reused}});}
        }
        std::cout<<"Authored worm audit: "<<total<<" actors, "<<enables<<" enable events, "<<reuse<<" potentially reused slots, "<<generators<<" type-16 generators\n";
        if(argc>3)lp::writeJson(argv[3],{{"missions",report},{"actors",total},{"enableEvents",enables},{"potentiallyReused",reuse},{"generators",generators},{"assetManifestSha256",lp::sha256(lp::readBinary(root/"manifest.json"))}});
    }
    std::cout<<"Worm source decision bands/gates, locked heading, return, source walk counter and FPS-independent movement passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
