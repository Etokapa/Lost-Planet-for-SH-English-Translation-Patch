#include "campaign.hpp"
#include "world_presentation.hpp"
#include "state_codec.hpp"
#include "campaign_data.hpp"
#include "skeleton.hpp"
#include "player_shot.hpp"
#include <iostream>
#include <cmath>
#include <fstream>
#include <sstream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc==3&&std::string(argv[1])=="--cadence"){
        lp::CollisionWorld world;lp::CollisionTriangle face;face.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};face.expanded=face.vertices;face.minimum={-10000,0,-10000};face.maximum={10000,0,10000};face.normal={0,4096,0};world.layers[0].push_back(face);
        std::ifstream file(argv[2]);check(file.good(),"Missing original suit cadence trace");std::string line;std::array<lp::Campaign,2> games;int cases=0,checkpoints=0;
        while(std::getline(file,line))if(line.starts_with("suitCadence,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int type,sequence,frame,paused,pickup,buttons,hit,mounted,fired,rest,ready0,ready1,ammo0,ammo1;
            check(static_cast<bool>(row>>tag>>type>>sequence>>frame>>paused>>pickup>>buttons>>hit>>mounted>>fired>>rest>>ready0>>ready1>>ammo0>>ammo1),"Malformed original suit cadence row");
            for(int id=0;id<2;id++){
                auto& game=games[id];if(!frame){lp::Mission mission;mission.life=1000;mission.heat=1000;mission.yaw=180;mission.weapons={lp::MissionWeapon{0,600},lp::MissionWeapon{-1}};lp::MissionVehicle suit;suit.type=type;suit.life=4000;suit.heat=1000;mission.vehicles.push_back(suit);
                    game.reset(mission,world);game.enableCoop(world);game.actor(id).player.position={};game.actor(1-id).player.position={2000,0,2000};game.actor(id).mountedVehicle=0;game.vehicles[0].owner=id;}
                game.phase=paused?lp::CampaignPhase::Dialogue:lp::CampaignPhase::Playing;
                if(hit){lp::Campaign::ActorScope victim(game,id);game.damagePlayer(100);}
                int before=game.actor(id).shots;lp::CampaignInput input;input.held=((buttons&1)?lp::Attack:0)|((buttons&2)?lp::Grenade:0);if(pickup)input.pressed=lp::Pickup;
                for(int part=0;part<3;part++){
                    lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(game));auto controls=input;if(part)controls.pressed=0;
                    game.tick(world,id?lp::CampaignInput{}:controls,id?controls:lp::CampaignInput{});restored.tick(world,id?lp::CampaignInput{}:controls,id?controls:lp::CampaignInput{});
                    check(lp::campaignState(game)==lp::campaignState(restored),"Partial suit action/arm clock changed across checkpoint");++checkpoints;
                }
                const auto& actor=game.actor(id);const auto& suit=game.vehicles[0];int actual=actor.shots>before?actor.vehicleShotSide+1:0;
                if((actor.mountedVehicle>=0)!=(mounted!=0)||actual!=fired||actor.vehicleFireTicks!=rest*3||(suit.cooldown[0]<=1e-9)!=(ready0!=0)||(suit.cooldown[1]<=1e-9)!=(ready1!=0)||suit.missiles[0]!=ammo0||suit.missiles[1]!=ammo1)
                    throw std::runtime_error("Original rider/arm cadence differs: "+line+" native="+lp::Json({actor.mountedVehicle,actual,actor.vehicleFireTicks,suit.cooldown[0],suit.cooldown[1],suit.missiles[0],suit.missiles[1]}).dump());
            }++cases;
        }
        check(cases==600&&checkpoints==3600,"Incomplete original suit cadence trajectories");std::cout<<cases<<" original suit cadence callbacks, both actors, remount/park/interruption/pause and "<<checkpoints<<" partial checkpoints matched\n";return 0;
    }
    if(argc==3&&std::string(argv[1])=="--inputs"){
        lp::CollisionWorld world;lp::CollisionTriangle face;face.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};face.expanded=face.vertices;face.minimum={-10000,0,-10000};face.maximum={10000,0,10000};face.normal={0,4096,0};world.layers[0].push_back(face);
        std::ifstream file(argv[2]);check(file.good(),"Missing original suit input trace");std::string line;int count=0,contexts=0;
        while(std::getline(file,line))if(line.starts_with("suitInput,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int state,busy,weapons,ground,buttons,mounted,result,shot,left;
            check(static_cast<bool>(row>>tag>>state>>busy>>weapons>>ground>>buttons>>mounted>>result>>shot>>left),"Malformed original suit input row");
            for(int id=0;id<2;id++)for(int type=0;type<2;type++){
                lp::Mission mission;mission.life=1000;mission.heat=200;mission.grenades=10;mission.yaw=180;mission.weapons={lp::MissionWeapon{0,600},lp::MissionWeapon{weapons==2?1:-1,10}};
                lp::MissionVehicle suit;suit.type=type;suit.life=4000;suit.heat=100;mission.vehicles.push_back(suit);if(ground)mission.pickups.push_back({2,100,{}});
                if(state==80||state==82)mission.objects.push_back({1,100,1,0,0,{}});
                lp::Campaign game;game.reset(mission,world);game.enableCoop(world);game.actor(id).player.position={};game.actor(1-id).player.position={2000,0,2000};auto& actor=game.actor(id);actor.lifeSubTicks=busy*3;
                if(state>=1000){actor.mountedVehicle=0;game.vehicles[0].owner=id;}
                if(state==1013||state==1014){actor.vehicleShotSide=state-1013;actor.vehicleFireTicks=33;game.vehicles[0].cooldown[state-1013]=.6;}
                if(state==1020||state==1030){actor.hitReactionAction=state;actor.hitReactionTicks=state==1020?42:51;actor.hurtTicks=state==1020?60:69;}
                if(state==30){actor.hitReactionAction=24;actor.hitReactionTicks=18;actor.hurtTicks=54;}
                if(state==70){actor.anchorTicks=1;actor.anchorPhase=lp::AnchorPhase::Windup;}
                if(state==50)actor.reloadTicks=57;
                if(state==13)actor.grenadeTicks=39;
                if(state==20){actor.pickupState=20;actor.pickupTicks=15;actor.pendingSwap=weapons==2?1:-1;}
                if(state==80||state==82){actor.postAction=0;actor.postActionTicks=state==80?15:40;game.posts[0].activator=id;if(state==82){game.posts[0].rising=true;game.posts[0].owner=id;game.posts[0].raiseTicks=34;}}
                lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(game));lp::CampaignInput input;input.pressed=lp::Pickup;input.held=((buttons&1)?lp::Attack:0)|((buttons&2)?lp::Grenade:0);
                game.tick(world,id?lp::CampaignInput{}:input,id?input:lp::CampaignInput{});restored.tick(world,id?lp::CampaignInput{}:input,id?input:lp::CampaignInput{});
                check(lp::campaignState(game)==lp::campaignState(restored),"Suit input transfer changed across checkpoint");
                const auto& actual=game.actor(id);bool fires=shot||left;
                int selected=actual.mountedVehicle>=0?(actual.hitReactionTicks>0?actual.hitReactionAction:actual.vehicleFireTicks>0?1013+actual.vehicleShotSide:1000):actual.pickupTicks?actual.pickupState:actual.grenadeTicks?13:actual.reloadTicks?50:actual.anchorTicks?70:actual.hitReactionTicks?30:actual.shots?1:0;
                if((actual.mountedVehicle>=0)!=(mounted!=0)||(actual.shots>0)!=fires||selected!=result)
                    throw std::runtime_error("Original suit input ordering differs: "+line+" native="+lp::Json({actual.mountedVehicle,selected,actual.shots}).dump());
                if(fires)check(!game.projectiles.empty()&&game.projectiles.back().weapon==(mounted?1:0),"Transfer fired the previous body's weapon");
                if(mounted)check(actual.grenadeTicks==0&&actual.pickupTicks==0&&actual.pendingSwap<0&&!actual.reloadTicks,"Boarding retained an interrupted on-foot action");
                if(state==80||state==82)check(actual.postAction<0&&game.posts[0].rising==(state==82)&&(state==82||game.posts[0].activator<0),"Boarding kept an actor post action/reservation or cancelled committed auto-rise");
                ++contexts;
            }++count;
        }
        check(count==416&&contexts==1664,"Incomplete original suit input matrix");
        for(int id=0;id<2;id++){
            lp::Mission mission;mission.life=1000;mission.heat=200;mission.yaw=180;mission.grenades=10;lp::MissionVehicle suit;suit.life=4000;suit.heat=100;mission.vehicles.push_back(suit);
            lp::Campaign game;game.reset(mission,world);game.enableCoop(world);game.actor(id).player.position={};game.actor(1-id).player.position={0,0,100};game.actor(1-id).health=0;
            lp::CampaignInput pickup;pickup.pressed=lp::Pickup;game.tick(world,id?lp::CampaignInput{}:pickup,id?pickup:lp::CampaignInput{});
            check(game.actor(id).mountedVehicle<0&&game.actor(1-id).health==1000&&game.actor(id).reviveTicks>0,"Boarding stole a native one-press revive");
            game.reset(mission,world);game.enableCoop(world);game.actor(id).player.position={};game.actor(1-id).player.position={2000,0,2000};game.actor(id).grenadeTicks=lp::grenadeReleaseTicks(false);
            game.tick(world,id?lp::CampaignInput{}:pickup,id?pickup:lp::CampaignInput{});
            check(game.actor(id).mountedVehicle==0&&game.actor(id).grenades==10&&game.projectiles.empty(),"Boarding released an interrupted grenade");
            game.reset(mission,world);game.enableCoop(world);game.actor(id).player.position={};game.actor(1-id).player.position={2000,0,2000};game.vehicles[0].position={0,0,-310};pickup.forward=1;
            game.tick(world,id?lp::CampaignInput{}:pickup,id?pickup:lp::CampaignInput{});check(game.actor(id).mountedVehicle<0,"A late boarding pass acquired a suit reached during movement");
            for(bool hud:{false,true}){
                game.reset(mission,world);game.enableCoop(world);auto& owned=game.actor(id);owned.player.position={};owned.mountedVehicle=0;game.vehicles[0].owner=id;game.actor(1-id).player.position={2000,0,2000};
                if(hud)owned.lifeSubTicks=1;else{owned.hitReactionTicks=1;owned.hitReactionAction=1020;owned.hurtTicks=10;}
                pickup.forward=0;game.tick(world,id?lp::CampaignInput{}:pickup,id?pickup:lp::CampaignInput{});check(game.actor(id).mountedVehicle==0,"Late exit bypassed the start-of-callback hurt/HUD gate");
            }
            auto alternate=mission;alternate.vehicles.push_back(suit);game.reset(alternate,world);game.enableCoop(world);game.actor(id).player.position={};game.actor(id).mountedVehicle=0;game.vehicles[0].owner=id;game.vehicles[0].health=0;game.actor(1-id).player.position={2000,0,2000};
            game.tick(world,id?lp::CampaignInput{}:pickup,id?pickup:lp::CampaignInput{});check(game.actor(id).mountedVehicle<0&&game.vehicles[1].owner<0,"Automatic exit performed a second suit transfer on the same press");
        }
        std::cout<<count<<" original transfer/request cases in "<<contexts<<" actor/suit contexts, checkpoints and twelve native rescue/grenade/early-availability/exit-gate cases passed\n";return 0;
    }
    if(argc==3&&std::string(argv[1])=="--recovery"){
        lp::CollisionWorld floor;lp::CollisionTriangle face;face.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};face.expanded=face.vertices;face.minimum={-10000,0,-10000};face.maximum={10000,0,10000};face.normal={0,4096,0};floor.layers[0].push_back(face);
        std::ifstream file(argv[2]);check(file.good(),"Missing original suit recovery trace");std::string line;std::array<lp::Campaign,2> cycles;int count=0,checkpoints=0;
        while(std::getline(file,line))if(line.starts_with("suitRecovery,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int scenario,type,state,busy,exhausted,frame,mounted,life,heat,suitLife,suitHeat,ride,exited,failed,special;
            check(static_cast<bool>(row>>tag>>scenario>>type>>state>>busy>>exhausted>>frame>>mounted>>life>>heat>>suitLife>>suitHeat>>ride>>exited>>failed>>special),"Malformed original suit recovery row");
            for(int id=0;id<2;id++){
                auto& game=cycles[id];if(!frame){lp::Mission mission;mission.life=731;mission.heat=200;mission.yaw=180;lp::MissionVehicle suit;suit.type=type;suit.life=state==1040?0:3900;suit.heat=exhausted?0:100;mission.vehicles.push_back(suit);
                    game.reset(mission,floor);game.enableCoop(floor);auto& actor=game.actor(id);actor.mountedVehicle=0;game.vehicles[0].owner=id;actor.lifeSubTicks=busy*3;
                    if(state!=1000){actor.hitReactionAction=state;actor.hitReactionTicks=state==1040?39:state==1030?51:42;actor.hurtTicks=state==1040?57:state==1030?69:60;}}
                for(int part=0;part<3;part++){lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(game));game.tick(floor,{},{});restored.tick(floor,{},{});check(lp::campaignState(game)==lp::campaignState(restored),"Suit exit/HUD delay changed across partial checkpoint");++checkpoints;}
                const auto& actor=game.actor(id);const auto& suit=game.vehicles[0];
                if((actor.mountedVehicle>=0)!=(mounted!=0)||actor.health!=life||actor.heat!=heat||suit.health!=suitLife||suit.heat!=suitHeat||((suit.owner==id)!=(ride!=0))||failed)
                    throw std::runtime_error("Original suit recovery/ejection differs: "+line+" native="+lp::Json({actor.mountedVehicle,actor.health,actor.heat,suit.health,suit.heat,suit.owner}).dump());
            }++count;
        }
        check(count==1344&&checkpoints==8064,"Incomplete original suit recovery chronology");std::cout<<count<<" original suit recovery/exit callbacks, both actors and "<<checkpoints<<" partial checkpoints matched\n";
        return 0;
    }
    if(argc>=3&&std::string(argv[1])=="--original-entry"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original vehicle-entry trace");std::string line;int count=0,starts=0,vitalityCases=0,poseCases=0,toggleCases=0;
        lp::Campaign vitality;
        while(std::getline(file,line))if(line.starts_with("vehicleEntry,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int distance,height,ground,anchor,mounted,initial,candidate,entered,flags;
            check(static_cast<bool>(row>>tag>>distance>>height>>ground>>anchor>>mounted>>initial>>candidate>>entered>>flags),"Malformed original vehicle-entry row");
            lp::CollisionWorld empty;lp::Mission source;source.life=1000;source.heat=500;source.weapons[0].type=source.weapons[1].type=-1;
            lp::MissionVehicle suit;suit.type=0;suit.life=4000;suit.heat=100;suit.position={double(distance),double(height),0};source.vehicles={suit};
            source.triggers={{0,0,7,{0,0,0,0,0,0},1}};source.events={{0,20,{1,1,0,0,0,0},0,{}}};
            lp::Campaign game;game.reset(source,empty);game.player.grounded=ground!=0;game.mountedVehicle=mounted?0:-1;game.vehicles[0].owner=mounted?0:-1;game.vehicles[0].entered=initial!=0;
            if(anchor){game.anchorTicks=1;game.anchorPhase=lp::AnchorPhase::Windup;game.anchorDirection={0,0,-1};}
            check((game.nearbyVehicle()>=0)==(candidate!=0),"Vehicle candidate differs from original grounded/anchor/range predicate");
            game.tick(empty,{});if(game.vehicles[0].entered!=(entered!=0)||game.eventFlags!=static_cast<unsigned>(flags))throw std::runtime_error("Vehicle entry signal differs from original: "+line);
            ++count;
        }
        else if(line.starts_with("vehicleToggle,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int mounted,distance,height,yaw,riding,state,ignore,ignoreFrames;double x,y,z,angle;
            check(static_cast<bool>(row>>tag>>mounted>>distance>>height>>yaw>>x>>y>>z>>angle>>riding>>state>>ignore>>ignoreFrames),"Malformed original boarding/exit row");
            lp::Campaign game;game.player.position={7,5,-11};game.player.yaw=13*3.141592653589793/180;game.player.grounded=true;game.hurtTicks=9;
            lp::VehicleState suit;suit.position={double(7+distance),double(5+height),-11};suit.yaw=yaw*3.141592653589793/180;suit.health=4000;suit.heat=300000;
            if(mounted){game.mountedVehicle=0;suit.owner=0;suit.entered=true;}game.vehicles.push_back(suit);
            check(game.mountOrExit(),"Native manual boarding/exit was rejected");
            check(game.player.position.x==x&&game.player.position.y==y&&game.player.position.z==z&&std::abs(game.player.yaw-angle*3.141592653589793/180)<1e-8,"Boarding/exit changed player position or retained wrong facing");
            check((game.mountedVehicle>=0)==(riding!=0)&&game.hurtTicks==ignoreFrames&&ignore==0&&state==(mounted?0:1000)&&game.pickupTicks==0,"Boarding/exit retained immunity or introduced a pickup state");
            check(game.vehicles[0].position.x==x&&game.vehicles[0].position.y==y&&game.vehicles[0].position.z==z,"Native mounted/parked suit is not presented at the retained pilot position");++toggleCases;
        }
        else if(line.starts_with("vehiclePose,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int type,state,angle,walking,reverse,ground,frame,expectedAction,expectedFrame;
            check(static_cast<bool>(row>>tag>>type>>state>>angle>>walking>>reverse>>ground>>frame>>expectedAction>>expectedFrame),"Malformed original vehicle pose row");
            lp::VehicleState suit;suit.definition.type=type;suit.health=4000;suit.heat=100000;lp::PlayerState rider;
            rider.walking=walking!=0;rider.vehicleReverse=reverse!=0;rider.player.grounded=ground!=0;rider.walkFrames=frame;rider.cameraYawOffset=-angle*3.141592653589793/180;
            if(state==1013||state==1014){rider.vehicleShotSide=state-1013;rider.vehicleFireTicks=32-frame*3;rider.firing=true;}
            if(state>=1020){rider.hitReactionAction=state;rider.hitReactionTicks=(state==1040?39:state==1030?51:42)-frame*3;}
            auto pose=lp::vehicleAnimation(suit,&rider,0);
            check(pose.first==expectedAction&&std::abs(pose.second-expectedFrame)<1e-8,"Original Vital Suit pose selection/frame diverged");++poseCases;
        }
        else if(line.starts_with("vitality,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int mounted,deficit,energy,frame,initial,call,life,heat,latch;
            check(static_cast<bool>(row>>tag>>mounted>>deficit>>energy>>frame>>initial>>call>>life>>heat>>latch),"Malformed original vitality row");
            if(call==0){vitality=lp::Campaign{};vitality.health=mounted?1000:std::max(0,1000-deficit);vitality.heat=energy;vitality.autoRecover=initial!=0;
                if(mounted){lp::VehicleState suit;suit.health=std::max(0,4000-deficit);suit.heat=energy;suit.owner=0;vitality.vehicles.push_back(suit);vitality.mountedVehicle=0;}}
            vitality.ticks=(frame+call)*3+1;vitality.updateVitality();
            check((mounted?vitality.vehicles[0].health:vitality.health)==life&&(mounted?vitality.vehicles[0].heat:vitality.heat)==heat&&vitality.autoRecover==(latch!=0),"Original UseHeat/RecoverLife diverged");
            lp::Campaign resumed;lp::restoreCampaignState(resumed,lp::campaignState(vitality));
            for(int step=0;step<2;step++){++vitality.ticks;++resumed.ticks;vitality.updateVitality();resumed.updateVitality();check(lp::campaignState(vitality)==lp::campaignState(resumed),"Vitality checkpoint/substep changed source-frame outcome");}
            check((mounted?vitality.vehicles[0].health:vitality.health)==life&&(mounted?vitality.vehicles[0].heat:vitality.heat)==heat,"Vitality mutated between source callbacks");++vitalityCases;
        }
        else if(line.starts_with("vehicleStart,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int distance,height,ground,anchor,enabled,life,heat,expected;
            check(static_cast<bool>(row>>tag>>distance>>height>>ground>>anchor>>enabled>>life>>heat>>expected),"Malformed original startup predicate row");
            lp::CollisionWorld empty;lp::Mission source;source.life=1000;source.heat=500;source.weapons[0].type=source.weapons[1].type=-1;
            lp::MissionVehicle suit;suit.life=life*4000;suit.heat=heat*100;suit.position={double(distance),double(height),0};source.vehicles={suit};
            lp::Campaign game;game.reset(source,empty);game.vehicles[0].enabled=enabled!=0;game.player.grounded=ground!=0;if(anchor)game.anchorTicks=1;
            auto position=game.player.position;double yaw=game.player.yaw;
            check(game.initializeMissionVehicle()==(expected!=0),"Mission-start boarding predicate differs from original initialization list/exact-XZ test");
            check(game.player.position.x==position.x&&game.player.position.y==position.y&&game.player.position.z==position.z&&game.player.yaw==yaw,"Mission initialization moved the player/adopted a parked suit bearing");
            if(expected)check(game.mountedVehicle==0&&game.vehicles[0].owner==0&&game.vehicles[0].entered&&game.vehicles[0].yaw==yaw,"Startup did not initialize the selected suit's ownership/entry/bearing");
            else check(game.mountedVehicle<0&&!game.vehicles[0].entered,"Failed startup candidate changed vehicle state");
            ++starts;
        }
        check(count==128&&starts==256,"Incomplete original vehicle-entry/start comparison");std::cout<<count<<" original vehicle eligibility/entry-signal cases and "<<starts<<" startup predicates matched\n";
        check(vitalityCases==540,"Incomplete original vitality comparison");std::cout<<vitalityCases<<" original heat/recovery calls matched native source callbacks and checkpoint continuation\n";
        check(poseCases==462,"Incomplete original suit pose comparison");std::cout<<poseCases<<" original suit pose selections/frames matched, with old helper stopped at its first renderer call\n";
        check(toggleCases==16,"Incomplete original soft-key boarding/exit comparison");std::cout<<toggleCases<<" original soft-key boarding/exit positions, facing, idle and immunity outputs matched\n";
        if(argc>=4){std::filesystem::path assets=argv[3];auto manifest=lp::readJson(assets/"manifest.json");int actual=0;
            for(const char* key:{"3_1","7_2"}){auto source=lp::Mission::decode(lp::readBinary(assets/lp::assetByKey(manifest["assets"],std::string("mission.jar!/mis_")+key+".mdt")["file"].get<std::string>()));
                auto world=lp::CollisionWorld::decode(lp::readBinary(assets/lp::assetByKey(manifest["assets"],"stage.jar!/stage"+std::to_string(source.map+1)+"Area1.elv")["file"].get<std::string>()));
                lp::Campaign game;game.reset(source,world);game.initializeMissionEntities(world);auto position=game.player.position;double yaw=game.player.yaw;
                check(game.initializeMissionVehicle()&&game.mountedVehicle==0&&game.vehicles[0].owner==0,"Authored startup suit was not boarded");
                check(game.vehicles[0].health==source.vehicles[0].life&&game.vehicles[0].heat==source.vehicles[0].heat*1000&&game.health==source.life&&game.heat==source.heat*1000,"Startup altered authored independent resources");
                check(game.player.position.x==position.x&&game.player.position.y==position.y&&game.player.position.z==position.z&&game.vehicles[0].yaw==yaw,"Authored startup pose/bearing changed");
                lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));game.enableCoop(world);resumed.enableCoop(world);
                check(game.actor(0).mountedVehicle==0&&game.actor(1).mountedVehicle<0&&game.vehicles[0].owner==0,"Co-op bootstrap lost independent startup ownership");
                for(int i=0;i<3;i++){game.tick(world,{},{});resumed.tick(world,{},{});check(lp::campaignState(game)==lp::campaignState(resumed),"Authored mounted startup diverged after checkpoint/co-op bootstrap");}++actual;
            }
            std::cout<<actual<<" authored mounted mission starts retained pose/resources and co-op checkpoint continuation\n";
            for(int type:{0,1}){const auto& rig=lp::enemyRig(type==0?31:22);
                auto mesh=lp::readJson(assets/lp::assetByKey(manifest["models"],std::string("los_objs.jar!/")+rig.model+".mbac")["file"].get<std::string>());
                auto animation=lp::readJson(assets/lp::assetByKey(manifest["animations"],std::string("los_objs.jar!/")+rig.animation+".mtra")["file"].get<std::string>());lp::Skeleton skeleton(mesh);
                lp::VehicleState suit;suit.definition.type=type;suit.health=4000;suit.heat=100000;lp::PlayerState rider;rider.walking=true;rider.walkFrames=4;
                for(bool reverse:{false,true}){rider.vehicleReverse=reverse;auto a=lp::vehicleAnimation(suit,&rider,0),b=lp::vehicleAnimation(suit,&rider,.5);
                    auto first=skeleton.pose(&animation,a.first,a.second),middle=skeleton.pose(&animation,b.first,b.second);double change=0;
                    for(size_t i=0;i<first.size();i++)change+=std::abs(first[i].x-middle[i].x)+std::abs(first[i].y-middle[i].y)+std::abs(first[i].z-middle[i].z);
                    check(change>1e-6,"Authored suit pose did not interpolate between simulation updates");}}
        }
    }
    lp::CollisionWorld world;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-20000,0,-20000},lp::Vec3{20000,0,-20000},lp::Vec3{0,0,20000}};floor.expanded=floor.vertices;floor.normal={0,1,0};floor.minimum={-20000,0,-20000};floor.maximum={20000,0,20000};world.layers[0].push_back(floor);
    lp::Mission mission;mission.life=1000;mission.heat=200;mission.yaw=180;mission.weapons[0].type=mission.weapons[1].type=-1;
    lp::MissionVehicle vehicle;vehicle.type=0;vehicle.life=4000;vehicle.heat=300;vehicle.yaw=180;mission.vehicles.push_back(vehicle);
    mission.events={{1,7,{1,2,0,0,0,0},0,{}}};mission.triggers={{1,0,7,{0,0,0,0,0,0},1}};
    for(int layer:{2,3,4}){
        auto barrier=world;lp::CollisionTriangle wall;wall.vertices={lp::Vec3{-1000,-100,-400},lp::Vec3{1000,-100,-400},lp::Vec3{0,1000,-400}};
        wall.minimum={-1000,-100,-400};wall.maximum={1000,1000,-400};barrier.layers[layer].push_back(wall);
        lp::Campaign moving;moving.reset(mission,barrier);check(moving.mountOrExit(),"Collision fixture could not mount suit");
        for(int tick=0;tick<30;tick++)moving.tick(barrier,{1,0,0});
        check(layer==2?moving.player.position.z<-700:moving.player.position.z>-310,"Mounted player used camera geometry instead of authored body barriers");
        check(moving.vehicles[0].position.z==moving.player.position.z,"Suit body barrier desynchronized pilot/vehicle positions");
    }
    {
        lp::Campaign turning;turning.reset(mission,world);check(turning.mountOrExit(),"Turning fixture could not mount suit");
        double initial=turning.player.yaw;turning.tick(world,{0,0,0,0,lp::QuickTurn});
        check(turning.player.quickTurnState.active&&turning.player.quickTurnState.vehicle&&turning.player.yaw==turning.vehicles[0].yaw,"Mounted quick turn did not drive the real suit pose");
        for(int tick=1;tick<9;tick++)turning.tick(world,{});
        check(!turning.player.quickTurnState.active&&std::abs(turning.player.yaw-initial+3.141592653589793)<1e-7,"Mounted quick turn failed to settle at the recovered heading");
    }
    for(int fps:{30,60,144,1000}){
        lp::Campaign game;game.reset(mission,world);check(game.pickupOrSwap()&&game.mountedVehicle==0,"Pickup did not enter nearby suit");
        lp::Clock clock;for(int frame=0;frame<fps;frame++)for(int ticks=clock.advance(1.0/fps);ticks>0;ticks--)game.tick(world,{1,0,0});
        check(std::abs(game.player.position.z+800)<.001,"Vital Suit movement pace depends on display rate");
        check(game.vehicles[0].heat==290000&&game.heat==200000,"Mounted heat is not independent of player T-ENG");
        check(game.mission.music==2&&game.triggerRemaining[0]==0,"First-entry event did not execute once");
        auto before=game.player.position;game.tick(world,{1,0,0,lp::Attack,lp::Grenade});
        check(game.vehicles[0].missiles[0]==4&&game.vehicles[0].missiles[1]==5&&game.grenades==0,"Suit ignored primary-arm priority or independent ammunition");
        check(game.player.position.z==before.z&&!game.walking,"Suit moved during the original firing state");
        double facing=game.player.yaw;game.tick(world,{0,0,0,0,lp::QuickTurn});
        check(game.player.yaw==facing,"Suit accepted quick turn during committed firing");
        for(int tick=0;tick<31;tick++)game.tick(world,{1,0,0,lp::Grenade});
        check(game.vehicles[0].missiles[1]==5&&game.player.position.z==before.z,"Firing state ended before eleven source frames");
        game.tick(world,{0,0,0,lp::Grenade});check(game.vehicles[0].missiles[1]==4,"Held second arm did not fire when the shared action finished");
        game.damagePlayer(100);check(game.vehicles[0].health==3900&&game.health==1000,"Suit damage applied to on-foot health");
        check(game.hitReactionAction==1020&&game.hitReactionTicks==42&&game.hurtTicks==60,"Front suit reaction/immunity differs from source");
        check(!game.mountOrExit(),"Suit reaction could be interrupted by exiting");
        for(int tick=0;tick<42;tick++)game.tick(world,{});
        check(game.mountOrExit()&&game.mountedVehicle<0,"Suit exit failed");
        check(game.vehicles[0].entered&&game.vehicles[0].missiles[0]==4,"Suit exit reset stored resources");
    }
    lp::Campaign game;game.reset(mission,world);game.player.position.x=400;check(!game.pickupOrSwap(),"Distant suit was mountable");
    game.player.position={};game.pickupOrSwap();game.damagePlayer(5000);
    game.tick(world,{});check(game.mountedVehicle<0&&game.vehicles[0].heat>0&&game.health==1000&&game.vehicles[0].enabled,"Destroyed suit killed its pilot or discarded independent suit heat");
    check(!game.mountOrExit()&&lp::vehicleAnimation(game.vehicles[0],nullptr,0)==std::pair{9,12.},"Destroyed suit did not retain an unmountable final wreck pose");
    game.reset(mission,world);game.mountOrExit();game.damagePlayer(1,-1,lp::Vec3{0,0,100});
    check(game.hitReactionAction==1030&&game.hitReactionTicks==51&&game.hurtTicks==69,"Rear suit reaction/immunity differs from source");
    for(int type:{0,1})for(auto [state,duration]:{std::pair{1020,42},std::pair{1030,51},std::pair{1040,39}}){
        lp::VehicleState suit;suit.definition.type=type;suit.health=4000;suit.heat=100000;suit.cooldown={1.1,1.1};lp::PlayerState rider;rider.walking=true;rider.hitReactionAction=state;rider.hitReactionTicks=duration-3;
        auto [action,frame]=lp::vehicleAnimation(suit,&rider,.5);
        check(action==(type==0?7:19)+(state==1030?1:state==1040?2:0)&&std::abs(frame-7./6)<1e-8,"Suit reaction did not override its walking/firing pose with interpolation");
        check(lp::vehicleAnimation(suit,nullptr,0)==std::pair{0,0.},"Unoccupied suit inherited viewed player's animation");}
    for(int type:{0,1}){lp::VehicleState suit;suit.definition.type=type;suit.health=4000;suit.heat=0;
        check(lp::vehicleAnimation(suit,nullptr,.5)==std::pair{type==0?9:21,12.},"Exhausted suit did not retain the source inactive model pose");}
    auto aimedMission=mission;lp::MissionEnemy target;target.type=12;target.life=100;target.enabled=1;target.position={0,0,-1500};aimedMission.enemies.push_back(target);
    game.reset(aimedMission,world);game.mountOrExit();
    // Test a settled auto-aim lock. The initial original request is at -50;
    // its retained +200 update arrives at the next 100-ms targeting boundary.
    // Firing in the first acquisition tick used to hit only because the native
    // generator box was oversized. Do not inflate that recovered box again.
    game.tick(world,{});check(game.autoAim.locked()&&game.autoAim.locked()->position.y==-50,"Initial generator aim request changed");
    for(int tick=0;tick<3;tick++)game.tick(world,{});
    check(game.autoAim.locked()&&game.autoAim.locked()->position.y==150,"Suit lock did not retain the original target-height refresh");
    game.tick(world,{0,0,0,lp::Attack});
    check(!game.projectiles.empty()&&game.projectiles[0].velocity.y<0,"Mounted auto-aim fired above a low target");
    for(int tick=0;tick<12;tick++)game.tick(world,{});check(game.enemies[0].dead,"Mounted aimed missile never hit its target");
    game.reset(mission,world);game.mountOrExit();game.aimPitch=.4;game.tick(world,{0,0,0,lp::Attack|lp::MoveCamera});
    check(game.projectiles[0].velocity.y>2000,"Mounted manual pitch was ignored");
    {auto source=mission;source.events={{0,20,{1,1,0,0,0,0},0,{}}};source.triggers[0].lifetime=-1;
        game.reset(source,world);auto step=[&](bool pickup){game.eventFlags=0;lp::CampaignInput command;if(pickup)command.pressed=lp::Pickup;game.tick(world,command);return game.eventFlags;};
        check(step(true)==1&&game.mountedVehicle==0,"Actual mount press did not notify the source-frame vehicle trigger");
        check(step(false)==0&&step(false)==0,"Vehicle entry trigger repeated between source calls");
        check(step(true)==1&&game.mountedVehicle<0&&game.vehicles[0].entered,"Exit frame lost the original still-latched entry signal");
        check(step(false)==0&&step(false)==0,"Exit signal dispatched outside source cadence");
        lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));
        check(step(false)==0&&!game.vehicles[0].entered,"Nearby on-foot selection did not clear stale entry signal");resumed.tick(world,{});
        check(lp::campaignState(game)==lp::campaignState(resumed),"Entry-signal clearing diverged after checkpoint restore");
        while(game.ticks<19)check(step(false)==0,"Parked suit triggered another entry without boarding");
        check(step(true)==0&&game.mountedVehicle==0,"Second mount press was lost outside source boundary");
        check(step(false)==0&&step(false)==1,"Reboarding did not notify at the next source callback");}
    for(bool mounted:{false,true}){
        lp::Campaign vitality;vitality.reset(mission,world);if(mounted)check(vitality.mountOrExit(),"Recovery fixture could not mount");
        vitality.autoRecover=true;vitality.damagePlayer(20);check(!vitality.autoRecover,"Damage did not cancel recovery");
        for(int i=0;i<37;i++)vitality.tick(world,{});
        check((mounted?vitality.vehicles[0].health:vitality.health)==(mounted?3980:980),"Health recovered before the thirteenth elapsed source frame");
        lp::Campaign resumed;lp::restoreCampaignState(resumed,lp::campaignState(vitality));
        for(int i=0;i<3;i++){vitality.tick(world,{});resumed.tick(world,{});check(lp::campaignState(vitality)==lp::campaignState(resumed),"Recovery-delay checkpoint diverged");}
        check((mounted?vitality.vehicles[0].health:vitality.health)==(mounted?4000:1000),"Recovery did not restore twenty HP at source frame thirteen");
        check((mounted?vitality.vehicles[0].heat:vitality.heat)==(mounted?284000:191700),"Source-rate depletion/recovery cost differs");
    }
    {lp::Campaign transfer;transfer.reset(mission,world);check(transfer.mountOrExit(),"Co-op clock fixture could not mount");
        lp::CampaignInput fire;fire.held=lp::Attack;transfer.tick(world,fire);check(transfer.vehicleFireTicks>0,"Suit firing action did not start");
        transfer.enableCoop(world);check(transfer.actor(0).vehicleFireTicks>0&&transfer.actor(1).vehicleFireTicks==0,"New on-foot partner inherited the rider firing action");
        lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(transfer));
        check(transfer.mountOrExit(),"Co-op clock fixture could not exit");transfer.actor(0).player.position={};auto& partner=transfer.actor(1);partner.player.position={0,0,100};partner.health=0;partner.vehicleFireTicks=12;
        lp::CampaignInput revive;revive.pressed=lp::Pickup;transfer.tick(world,revive,{});
        check(partner.health>0&&partner.vehicleFireTicks==0,"Revival retained a stale rider action");
        lp::decodeCampaignState(restored,lp::encodeCampaignState(transfer));}
    {lp::Campaign vitality;vitality.reset(mission,world);vitality.enableCoop(world);vitality.damagePlayer(20);
        {lp::Campaign::ActorScope guest(vitality,1);vitality.damagePlayer(60);}
        for(int i=0;i<40;i++)vitality.tick(world,{},{});
        check(vitality.actor(0).health==1000&&vitality.actor(1).health==960,"Co-op recovery shared health or recovery latches");
        vitality.actor(1).health=0;vitality.actor(1).autoRecover=true;for(int i=0;i<30;i++)vitality.tick(world,{},{});
        check(vitality.actor(1).health==0,"Downed co-op partner recovered without revival");}
    {lp::Campaign vitality;vitality.reset(mission,world);vitality.health=980;vitality.heat=0;vitality.ticks=39;
        vitality.spawnHeat(vitality.player.position,3000,0,0,0);vitality.tick(world,{});
        check(vitality.health==1000&&vitality.heat==550,"Collected heat was not available before depletion/recovery");}
    {lp::Campaign poses;poses.reset(mission,world);poses.mountOrExit();
        for(int i=0;i<9;i++)poses.tick(world,{1,0,0});
        poses.tick(world,{});check(!poses.walking&&std::abs(poses.walkFrames-1./3)<1e-8,"Suit idle transition did not reset its movement cycle");
        poses.tick(world,{-1,0,0});check(poses.walking&&poses.vehicleReverse&&std::abs(poses.walkFrames-1./3)<1e-8,"Suit backing-up transition lost its reverse cycle");
        lp::Campaign resumed;lp::restoreCampaignState(resumed,lp::campaignState(poses));
        for(int i=0;i<50;i++){poses.tick(world,{-1,0,0});resumed.tick(world,{-1,0,0});check(lp::campaignState(poses)==lp::campaignState(resumed),"Reverse suit pose checkpoint diverged");}
        auto a=lp::vehicleAnimation(poses.vehicles[0],&poses,0),b=lp::vehicleAnimation(poses.vehicles[0],&poses,.5);
        check(a.first==1&&b.second<a.second,"Suit backing-up presentation did not run its walk cycle in reverse");
        poses.player.grounded=false;double shallowY=120;
        check(lp::placeVitalStrideForDisplay(shallowY,90)&&shallowY==90,"Shallow terrain did not support the rendered suit");
        check(lp::vehicleAnimation(poses.vehicles[0],&poses,.5,true)==b,"A shallow descent interrupted the suit's walk cycle");
        double fallenY=250;
        check(!lp::placeVitalStrideForDisplay(fallenY,90)&&fallenY==250&&lp::vehicleAnimation(poses.vehicles[0],&poses,.5).first==10,"A true drop lost the airborne pose");}
    int shotCases=0;
    for(lp::Vec3 position:{lp::Vec3{},lp::Vec3{7,5,-11}})for(lp::Vec3 axis:{lp::Vec3{1,0,0},lp::Vec3{-1,0,0},lp::Vec3{0,1,0},lp::Vec3{0,-1,0},lp::Vec3{0,0,1},lp::Vec3{0,0,-1}})for(bool mounted:{false,true}){
        lp::Vec3 camera{position.x+50,position.y+240,position.z+525},aim{camera.x+axis.x*4096,camera.y+axis.y*4096,camera.z+axis.z*4096};
        auto start=lp::playerShotStart(position,camera,aim,mounted);
        check(start.x==(mounted?position.x:camera.x)+axis.x*100&&start.y==camera.y+axis.y*100&&start.z==(mounted?position.z:camera.z)+axis.z*100,"Recovered camera-based player launch rule changed");++shotCases;
    }
    for(int quarter=0;quarter<4;quarter++){
        auto primary=lp::playerSuitMuzzle({7,5,-11},quarter*3.141592653589793/2,0);
        check(primary.x==157&&primary.y==395&&primary.z==-161,"Primary source muzzle unexpectedly rotates");
        constexpr std::array<lp::Vec3,4> offsets{{{-150,390,-150},{150,390,-150},{150,390,150},{-150,390,150}}};
        auto secondary=lp::playerSuitMuzzle({},quarter*3.141592653589793/2,1);
        check(secondary.x==offsets[quarter].x&&secondary.y==offsets[quarter].y&&secondary.z==offsets[quarter].z,"Secondary source muzzle did not retain its rotated local offset");
    }
    {auto start=lp::playerShotStart({7,5,-11},{50,240,525},{50,240,525},true);check(start.x==7&&start.y==240&&start.z==-11,"Zero aim direction invented a displacement");}
    for(bool mounted:{false,true}){
        auto cover=world;lp::CollisionTriangle wall;double height=mounted?350:200;
        wall.vertices={lp::Vec3{-1000,0,-100},lp::Vec3{1000,0,-100},lp::Vec3{0,height,-100}};wall.expanded=wall.vertices;wall.normal={0,0,4096};wall.minimum={-1000,0,-100};wall.maximum={1000,height,-100};cover.layers[2].push_back(wall);
        auto source=mission;source.weapons[0].type=0;source.weapons[0].rounds=600;lp::MissionEnemy target;target.type=12;target.life=100;target.enabled=1;target.position={0,0,-1200};source.enemies={target};
        lp::Campaign firing;firing.reset(source,cover);if(mounted)firing.mountOrExit();
        for(int i=0;i<4;i++)firing.tick(cover,{});firing.tick(cover,{0,0,0,lp::Attack});
        check(!firing.projectiles.empty()&&firing.projectiles[0].previous.y>(mounted?400:200),"Actual player projectile still collides from its visible muzzle");
        if(mounted){auto effect=std::find_if(firing.effects.active.begin(),firing.effects.active.end(),[](const auto& effect){return effect.kind==lp::EffectKind::MissileMuzzle;});
            check(effect!=firing.effects.active.end()&&effect->position.x==150&&effect->position.y==390&&effect->position.z==-150,"Mounted launch did not separate visible muzzle from collision ray");}
        lp::Campaign resumed;lp::restoreCampaignState(resumed,lp::campaignState(firing));
        for(int i=0;i<20;i++){firing.tick(cover,{0,0,0,lp::Attack});resumed.tick(cover,{0,0,0,lp::Attack});check(lp::campaignState(firing)==lp::campaignState(resumed),"Camera-launched projectile checkpoint diverged");}
        check(firing.enemies[0].dead,"Camera-based player shot failed to clear low cover and hit its target");
    }
    std::cout<<shotCases<<" native source-derived launch-axis cases, eight muzzle cases and two actual cover/checkpoint cases passed (not original camera/device numeric parity)\n";
    int fallCases=0;
    for(int fps:{30,60,144,1000})for(int type:{-1,0,1})for(int offset:{0,20}){
        auto source=mission;source.footOffset=offset;source.vehicles[0].type=std::max(0,type);lp::Campaign falling;falling.reset(source,world);
        falling.player.position.y=falling.vehicles[0].position.y=600;if(type>=0)check(falling.mountOrExit(),"Fall fixture did not mount");falling.player.grounded=false;
        lp::Campaign resumed;bool saved=false;lp::Clock clock;std::array<int,10> heights{600,550,450,350,250,150,50,-offset,-offset,-offset};
        for(int display=0;display<fps;display++)for(int updates=clock.advance(1./fps);updates>0;updates--){
            falling.tick(world,{});if(saved){resumed.tick(world,{});check(lp::campaignState(falling)==lp::campaignState(resumed),"In-flight suit checkpoint diverged");}
            if(falling.ticks==4)check(std::abs(falling.player.position.y-(600-50./3))<1e-8,"Suit fall did not advance an intermediate 30-Hz position");
            if(falling.ticks%3==0)check(std::abs(falling.player.position.y-heights[falling.ticks/3-1])<1e-8,"Suit gravity/landing endpoint differs from original source rule");
            if(type>=0)check(falling.player.position.y==falling.vehicles[0].position.y,"Mounted suit and pilot separated vertically");
            if(falling.ticks==5){lp::restoreCampaignState(resumed,lp::campaignState(falling));saved=true;}
        }
        check(falling.ticks==30&&falling.player.grounded&&falling.gravityUpper==-100,"Suit gravity or landing depends on display rate");++fallCases;
    }
    for(int offset:{0,20}){
        auto source=mission;source.footOffset=offset;lp::Campaign host;host.reset(source,world);host.enableCoop(world);
        host.actor(1).player.position.y=600;host.actor(1).player.grounded=false;
        lp::Campaign guest;lp::restoreCampaignState(guest,lp::campaignState(host));
        for(int i=0;i<30;i++){lp::CampaignInput input{.7,.2,.1};host.tick(world,{},input);guest.predictMovement(world,input,1);
            const auto& authoritative=host.actor(1);const auto& predicted=guest.actor(1);
            check(authoritative.player.position.x==predicted.player.position.x&&authoritative.player.position.y==predicted.player.position.y&&authoritative.player.position.z==predicted.player.position.z,
                "Guest on-foot height/movement diverged from authority before reconciliation");
            check(authoritative.gravityUpper==predicted.gravityUpper&&authoritative.vehicleVerticalTicks==predicted.vehicleVerticalTicks&&authoritative.player.grounded==predicted.player.grounded,
                "Guest height accumulator/phase diverged from authority");
        }
    }
    for(bool mounted:{false,true}){
        lp::CollisionWorld empty;lp::Campaign floating;floating.reset(mission,empty);
        if(mounted){floating.player.grounded=true;check(floating.mountOrExit(),"No-floor fixture did not mount");}
        floating.player.position.y=123;floating.player.grounded=false;
        for(int i=0;i<12;i++)floating.tick(empty,{1,0,0});
        check(floating.player.position.z<0&&floating.player.position.y==123&&!floating.player.grounded&&floating.gravityUpper==-100,
            "Common no-floor query invented a height or grounded state");
    }
    {auto ledges=world;auto platform=floor;for(auto& vertex:platform.vertices){vertex.y=300;if(vertex.z<0)vertex.z=0;}platform.expanded=platform.vertices;platform.minimum.y=platform.maximum.y=300;platform.minimum.z=0;ledges.layers[0].push_back(platform);
        lp::Campaign falling;falling.reset(mission,ledges);falling.player.position={0,300,80};falling.vehicles[0].position=falling.player.position;falling.mountOrExit();falling.gravityUpper=-100;
        for(int i=0;i<24;i++)falling.tick(ledges,{1,0,0});
        check(falling.player.position.z<0&&falling.player.position.y==0&&falling.player.grounded,"Suit did not leave a ledge and land on the lower ground");}
    {lp::CollisionWorld voidWorld;lp::Campaign floating;floating.reset(mission,voidWorld);floating.player.grounded=true;floating.mountOrExit();
        for(int i=0;i<12;i++)floating.tick(voidWorld,{1,0,0});
        check(floating.player.position.z<0&&floating.player.position.y==0,"No-floor suit query invented a height or blocked horizontal movement");}
    {auto bounded=mission;bounded.objects.push_back({6,1,1,0,0,{0,0,0}});lp::Campaign stopped;stopped.reset(bounded,world);stopped.mountOrExit();stopped.tick(world,{1,0,0});
        check(stopped.wallHit&&stopped.player.position.z==0&&stopped.vehicles[0].position.z==0,"Mission boundary detached the suit from its pilot");}
    int destroyedFalls=0;
    for(int type:{0,1})for(int pilot:{0,1}){
        auto source=mission;source.vehicles[0].type=type;lp::Campaign falling;falling.reset(source,world);falling.enableCoop(world);
        {lp::Campaign::ActorScope owned(falling,pilot);falling.player.position.y=falling.vehicles[0].position.y=2000;falling.mountOrExit();falling.player.grounded=false;falling.gravityUpper=-100;falling.damagePlayer(5000);}
        auto originalPosition=falling.actor(pilot).player.position;
        lp::Campaign resumed;lp::restoreCampaignState(resumed,lp::campaignState(falling));lp::CampaignInput attempt{1,0,0,lp::Attack|lp::Grenade,lp::Pickup};
        for(int i=0;i<39;i++){
            auto step=[&](lp::Campaign& game){game.tick(world,{},{});};step(falling);step(resumed);
            check(lp::campaignState(falling)==lp::campaignState(resumed),"Destroyed airborne suit checkpoint diverged");
            const auto& actor=falling.actor(pilot);check(actor.player.position.x==originalPosition.x&&actor.player.position.z==originalPosition.z&&actor.shots==0,"Destroyed suit accepted horizontal or weapon input");
            check(actor.health==1000&&actor.mountedVehicle<0,"Destroyed suit did not eject a living pilot");
        }
        check(falling.actor(pilot).health==1000&&falling.actor(pilot).player.position.y==700&&falling.vehicles[0].position.y==2000,"Ejected pilot or parked wreck lost independent gravity/position");
        for(int i=0;i<30;i++){falling.tick(world,{},{});resumed.tick(world,{},{});
            check(lp::campaignState(falling)==lp::campaignState(resumed),"Incapacitated pilot fall checkpoint diverged");}
        check(falling.actor(pilot).health==1000&&falling.actor(pilot).player.position.y==0&&falling.actor(pilot).player.grounded&&falling.actor(1-pilot).health==1000&&falling.phase==lp::CampaignPhase::Playing,"Living ejected pilot did not land normally");
        {lp::Campaign::ActorScope victim(falling,pilot),saved(resumed,pilot);falling.damagePlayer(5000);resumed.damagePlayer(5000);}
        lp::CampaignInput rescue;rescue.pressed=lp::Pickup;int partnerHeat=falling.actor(1-pilot).heat;
        falling.tick(world,pilot==1?rescue:lp::CampaignInput{},pilot==0?rescue:lp::CampaignInput{});resumed.tick(world,pilot==1?rescue:lp::CampaignInput{},pilot==0?rescue:lp::CampaignInput{});
        check(lp::campaignState(falling)==lp::campaignState(resumed),"Landed pilot revival diverged after checkpoint");
        check(falling.actor(pilot).health==1000&&falling.actor(pilot).heat==300000&&falling.actor(pilot).recoverTicks>0&&falling.actor(1-pilot).heat==partnerHeat-450,"Landed pilot could not be revived normally without extra penalty");++destroyedFalls;
    }
    std::cout<<destroyedFalls<<" host/guest living-pilot ejections retained gravity/checkpoints; later on-foot incapacitation and revival passed\n";
    std::cout<<fallCases<<" foot/suit gravity/display-rate/foot-offset/checkpoint cases plus guest prediction, ledge, no-floor and boundary regressions passed\n";
    std::cout<<"Vital Suit entry/exit, independent health/T-ENG/arms, original pace, source-rate recovery and entry notifications passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
