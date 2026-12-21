#include "campaign.hpp"
#include "state_codec.hpp"
#include <fstream>
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void close(lp::Vec3 a,lp::Vec3 b,double tolerance,const char* message){
    if(std::max({std::abs(a.x-b.x),std::abs(a.y-b.y),std::abs(a.z-b.z)})>tolerance)
        throw std::runtime_error(std::string(message)+": "+lp::Json({a.x,a.y,a.z}).dump()+" != "+lp::Json({b.x,b.y,b.z}).dump());
}
lp::CollisionTriangle triangle(std::array<lp::Vec3,3> vertices,lp::Vec3 normal){
    lp::CollisionTriangle result;result.vertices=result.expanded=vertices;result.normal=normal;result.minimum=result.maximum=vertices[0];
    for(auto p:vertices){result.minimum={std::min(p.x,result.minimum.x),std::min(p.y,result.minimum.y),std::min(p.z,result.minimum.z)};
        result.maximum={std::max(p.x,result.maximum.x),std::max(p.y,result.maximum.y),std::max(p.z,result.maximum.z)};}return result;
}
int main(int argc,char** argv){try{
    constexpr double pi=3.141592653589793;lp::CollisionWorld empty;
    // Source action markers, including interruption on either side of release.
    // Synthetic flat terrain isolates the action/resource boundary from flight.
    {lp::CollisionWorld floor;floor.layers[0].push_back(triangle({lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}},{0,1,0}));
        for(int mode=0;mode<3;mode++)for(int interrupt:{0,1,11,12,13,14,15,16,20,35,38}){
            bool cpu=mode==2;int owner=mode?1:0,release=cpu?16:13,duration=lp::grenadeActionTicks(cpu);
            lp::Mission source;source.life=1000;source.heat=1000;source.grenades=2;source.yaw=180;
            source.weapons[0].type=source.weapons[1].type=-1;lp::Campaign game;game.reset(source,floor);
            if(mode)game.enableCoop(floor);
            if(cpu){game.enableDuel(floor,{800,0,0},0,90,true);game.ticks=299;
                game.duel.cpu.action=1004;game.duel.cpu.remaining=36;game.duel.cpu.grenadeDelay=100;}
            auto tick=[&](int index){lp::CampaignInput first,second;if(index==1)(owner?second:first).pressed=lp::Grenade;
                game.tick(floor,first,second);game.cues.clear();};
            auto start=game.actor(owner).player.position;
            lp::Campaign resumed;bool restored=false,emitted=false;
            for(int index=1;index<=duration+3;index++){
                if(index==interrupt){lp::Campaign::ActorScope victim(game,owner);game.damagePlayer(1);}
                tick(index);
                if(index==2){lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));restored=true;}
                else if(restored){if(index==interrupt){lp::Campaign::ActorScope victim(resumed,owner);resumed.damagePlayer(1);}
                    lp::CampaignInput first,second;resumed.tick(floor,first,second);resumed.cues.clear();
                    check(lp::campaignState(game)==lp::campaignState(resumed),"Grenade action checkpoint changed pending ammo/release");}
                bool cancelled=!cpu&&interrupt>0&&interrupt<=release;
                int spent=!cancelled&&index>=release?1:0;
                check(game.actor(owner).grenades==2-spent,"Grenade ammo commit differs from source release/cancellation boundary");
                if(index<release||cancelled)check(game.shotSequence==0,"Interrupted or premature grenade projectile was emitted");
                if(index==release&&!cancelled){check(game.shotSequence==1&&!game.projectiles.empty(),"Source grenade release marker missed");
                    close(game.projectiles[0].previous,lp::grenadeHandPosition(game.actor(owner).player.position,game.actor(owner).player.yaw,cpu),1e-8,"CPU/player hand offset differs at release");emitted=true;}
                if(cpu&&!cancelled&&index<=duration)close(game.actor(owner).player.position,start,1e-8,"CPU moved during its stationary throw action");
                if(!interrupt&&index==duration)check(game.actor(owner).grenadeTicks==0,"Original grenade action duration differs");
            }
            check(emitted==(cpu||interrupt==0||interrupt>release),"Grenade interruption produced wrong emission count");
            if(cpu)check(game.actor(owner).health==1000,"Attempted hit damaged original immune Training CPU");
        }
        close(lp::grenadeHandPosition({},0,true),{20,200,0},0,"CPU hand includes player's forward offset");
        close(lp::grenadeHandPosition({},pi/2,true),{0,200,20},0,"CPU hand rotation/handedness differs");
        std::cout<<"22 player/guest interruption and 11 immune CPU grenade timelines, release/ammo markers and checkpoint continuations passed\n";
    }
    if(argc==3&&std::string(argv[1])=="--probe"){
        std::filesystem::path assets=argv[2];auto manifest=lp::readJson(assets/"manifest.json");
        auto world=lp::CollisionWorld::decode(lp::readBinary(assets/lp::assetByKey(manifest["assets"],"stage.jar!/stage1Area1.elv")["file"].get<std::string>()));
        int found=0;for(int radius=0;radius<=1200;radius+=300)for(int dx=-radius;dx<=radius;dx+=300)for(int dz=-radius;dz<=radius;dz+=300){
            if(std::max(std::abs(dx),std::abs(dz))!=radius)continue;lp::Vec3 body{1191.+dx,572,-4976.+dz};auto height=world.ground(body,1300);if(!height)continue;body.y=*height;
            for(int yaw=-180;yaw<180;yaw+=10){lp::GrenadeFlight state;state.yaw=yaw;auto point=lp::grenadeHandPosition(body,yaw*pi/180);
                for(int tick=0;tick<48&&!state.grounded;tick++){point=lp::advanceGrenade(state,point,world,1).position;
                    if(state.yaw!=yaw){std::cout<<"body "<<body.x<<' '<<body.y<<' '<<-body.z<<" yaw "<<yaw<<" -> "<<state.yaw<<" tick "<<tick<<'\n';if(++found==16)return 0;break;}}
            }
        }check(found>0,"No wall candidate found; this is not reference acceptance");return 0;
    }
    auto hand=lp::grenadeHandPosition({1208,566,-5455},-87*pi/180);close(hand,{1179,766,-5477},0,"Original grenade hand transform changed");
    check(lp::grenadeLaunchYaw(-87.9*pi/180)==-87,"Launch yaw no longer uses Java integer truncation");
    lp::GrenadeFlight flight;flight.yaw=-87;auto position=hand;int blasts=0;
    for(int tick=0;tick<63;tick++){auto step=lp::advanceGrenade(flight,position,empty,1);position=step.position;
        if(step.detonate){++blasts;check(tick==48,"Grenade fuse changed from sixteen source updates");}
        check(step.expired==(tick==62),"Grenade lifetime lost its original explosion frames");
        if(tick==2)close(position,{954,866,-5489},.00001,"First recorded air endpoint changed");
        if(tick==5)close(position,{729,916,-5501},.00001,"Second recorded air endpoint changed");
        if(tick==8)close(position,{504,916,-5513},.00001,"Third recorded air endpoint changed");
    }check(blasts==1,"Grenade detonated repeatedly");
    lp::CollisionWorld ground;ground.layers[0].push_back(triangle({lp::Vec3{-2000,0,-2000},lp::Vec3{2000,0,-2000},lp::Vec3{0,0,1000}},{0,1,0}));
    for(int fps:{30,60,144,1000}){lp::GrenadeFlight state;auto p=lp::Vec3{0,200,0};lp::Clock clock;int updates=0;
        for(int frame=0;frame<fps*2;frame++)for(int n=clock.advance(1./fps);n>0;n--){auto next=lp::advanceGrenade(state,p,ground,1);p=next.position;++updates;}
        check(updates==60&&state.grounded,"Presentation FPS affected grenade landing");close(p,{0,0,-1575},.001,"Ground collision or rising-flight gating changed");}
    lp::CollisionWorld upper=empty;upper.layers[1]=ground.layers[0];flight={};position={0,200,0};
    for(int tick=0;tick<30;tick++)position=lp::advanceGrenade(flight,position,upper,1).position;
    check(!flight.grounded&&position.y<0,"Grenade incorrectly collided with the source upper-ground collection");
    lp::CollisionWorld wall;wall.layers[2].push_back(triangle({lp::Vec3{-1000,-1000,-100},lp::Vec3{1000,-1000,-100},lp::Vec3{0,2000,-100}},{0,0,1}));
    flight={};position={0,200,0};for(int tick=0;tick<3;tick++)position=lp::advanceGrenade(flight,position,wall,1).position;
    check(flight.yaw!=0&&flight.speed==225&&position.z> -100,"Visible wall failed to redirect the source grenade without artificial restitution");
    wall.layers[3]=wall.layers[2];wall.layers[2].clear();flight={};position={0,200,0};
    for(int tick=0;tick<3;tick++)position=lp::advanceGrenade(flight,position,wall,1).position;
    close(position,{0,300,-225},.001,"Invisible body barrier blocked a grenade");
    // Full Campaign serialization, including an unfinished 100-ms flight step.
    lp::Mission mission;mission.life=1000;mission.heat=500;mission.weapons[0].type=mission.weapons[1].type=-1;
    lp::Campaign game,resumed;game.reset(mission,ground);game.projectiles.push_back({{0,200,0},{0,200,0},{},2.1,2300,1,true,4});
    game.tick(ground,{});lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));
    for(int tick=1;tick<65;tick++){game.tick(ground,{});resumed.tick(ground,{});check(lp::campaignState(game)==lp::campaignState(resumed),"Grenade checkpoint diverged mid source step");}
    auto malformed=lp::campaignState(resumed);game.reset(mission,ground);game.projectiles.push_back({{0,200,0},{0,200,0},{},2.1,2300,1,true,4});
    malformed=lp::campaignState(game);malformed["projectiles"][0]["flight"]["ticks"]=63;
    bool rejected=false;try{lp::restoreCampaignState(resumed,malformed);}catch(...){rejected=true;}check(rejected,"Invalid expired grenade snapshot accepted");
    if(argc==4&&std::string(argv[1])=="--recorded"){
        std::ifstream trace(argv[2]);std::vector<lp::Json> frames;std::string line;while(std::getline(trace,line))frames.push_back(lp::Json::parse(line));
        size_t first=0;for(;first<frames.size();first++)if(frames[first]["grenades"][0]["enabled"].get<bool>())break;
        check(first>0&&first+20<frames.size(),"Incomplete original grenade recording");const auto& source=frames[first];
        auto body=source["position"];position=lp::grenadeHandPosition({body[0],body[1],-body[2].get<double>()},source["angles"][1].get<double>()*pi/180);
        flight={};flight.yaw=lp::grenadeLaunchYaw(source["aimAngles"][1].get<double>()*pi/180);
        std::filesystem::path assets=argv[3];auto manifest=lp::readJson(assets/"manifest.json");
        auto world=lp::CollisionWorld::decode(lp::readBinary(assets/lp::assetByKey(manifest["assets"],"stage.jar!/stage1Area1.elv")["file"].get<std::string>()));
        for(int frame=0;frame<21;frame++){
            lp::GrenadeAdvance next;for(int sub=0;sub<3;sub++){next=lp::advanceGrenade(flight,position,world,1);position=next.position;}
            const auto& expected=frames[first+frame]["grenades"][0];auto point=expected["position"];
            close(position,{point[0],point[1],-point[2].get<double>()},.015,"Native grenade differs from original endpoint");
            check(flight.upper==expected["upLevel"]&&flight.speed==expected["speed"]&&flight.yaw==expected["yaw"]&&flight.grounded==expected["grounded"],"Original grenade state differs");
            check(expected["bomb"].get<bool>()==(frame>=16),"Original explosion frame differs");
            check(expected["enabled"].get<bool>()==(frame<20),"Original grenade disable frame differs");
        }
        std::cout<<"21 recorded original air/ground/fuse/disable poses matched (0.015-unit collision tolerance); recorded launch orientation only, not full gameplay parity\n";
    }
    if(argc==4&&std::string(argv[1])=="--route"){
        std::filesystem::path assets=argv[2],output=argv[3];auto manifest=lp::readJson(assets/"manifest.json");
        auto source=lp::Mission::decode(lp::readBinary(assets/lp::assetByKey(manifest["assets"],"mission.jar!/mis_1_1.mdt")["file"].get<std::string>()));
        auto world=lp::CollisionWorld::decode(lp::readBinary(assets/lp::assetByKey(manifest["assets"],"stage.jar!/stage1Area1.elv")["file"].get<std::string>()));
        lp::Campaign route;route.reset(source,world);check(route.grenades==0,"Authored route no longer starts without grenades");
        bool requested=false,activated=false,detonated=false;lp::Json controls=lp::Json::array();
        for(int step=0;step<1200;step++){
            lp::CampaignInput input;
            if(route.phase==lp::CampaignPhase::Dialogue){if(step%10==0)input.pressed=lp::Confirm;}
            else if(route.phase==lp::CampaignPhase::Playing){
                if(!requested&&route.grenades>0&&!route.pickupTicks){input.pressed=lp::Grenade;requested=true;}
                else if(!requested&&!route.pickupTicks){
                    const lp::GroundPickup* closest=nullptr;double best=1e30;
                    for(const auto& item:route.pickups)if(item.enabled&&item.definition.type==4){auto p=item.definition.position;
                        double range=std::hypot(p.x-route.player.position.x,p.z-route.player.position.z);if(range<best){best=range;closest=&item;}}
                    check(closest!=nullptr,"No authored grenade pickup remains");auto target=closest->definition.position;
                    if(best<250&&std::abs(target.y-route.player.position.y)<250)input.pressed=lp::Pickup;
                    else{double error=std::remainder(std::atan2(target.x-route.player.position.x,-(target.z-route.player.position.z))-route.player.yaw,2*pi);
                        input.turn=std::clamp(-error/(1.8*lp::tickSeconds),-1.,1.);if(std::abs(error)<.2)input.forward=1;}
                }
            }
            controls.push_back({input.forward,input.right,input.turn,input.held,input.pressed,input.pitch});route.tick(world,input);
            for(const auto& projectile:route.projectiles)if(projectile.grenade){activated=true;detonated|=projectile.flight.ticks>48;}
            route.cues.clear();if(activated&&detonated&&route.projectiles.empty()&&!route.grenadeTicks)break;
        }
        check(requested&&activated&&detonated&&route.shotSequence==1&&route.grenades>0,"Normal grenade pickup/throw route did not finish");
        lp::Campaign replay;replay.reset(source,world);lp::Json checkpoint;
        auto tick=[&](lp::Campaign& target,const lp::Json& row){target.tick(world,{row[0],row[1],row[2],row[3],row[4],row[5]});target.cues.clear();};
        for(size_t index=0;index<controls.size();index++){if(index==controls.size()/2)checkpoint=lp::campaignState(replay);tick(replay,controls[index]);}
        auto expected=lp::campaignState(route);check(lp::campaignState(replay)==expected,"Normal grenade controls did not replay exactly");
        lp::Campaign restored;lp::restoreCampaignState(restored,checkpoint);for(size_t index=controls.size()/2;index<controls.size();index++)tick(restored,controls[index]);
        check(lp::campaignState(restored)==expected,"Normal grenade route checkpoint diverged");
        lp::writeJson(output/"inputs.json",controls);lp::writeJson(output/"final-state.json",expected);
        lp::writeJson(output/"report.json",{{"passed",true},{"ticks",route.ticks},{"health",route.health},{"remainingGrenades",route.grenades},{"recordedInputReplay",true},{"checkpointReplayMatches",true},
            {"inputSha256",lp::sha256(lp::Json::to_cbor(controls))},{"finalStateSha256",lp::sha256(lp::Json::to_cbor(expected))},{"forcedStateEdits",false},{"gameplaySha256",lp::gameplayFingerprint(assets,manifest)},
            {"originalGameComparison",false},{"internetTest",false},{"nativeStateVersion",lp::nativeStateVersion}});
        std::cout<<"Normal Mission 1 pickup/throw/detonation route and exact recorded-input/checkpoint replays passed: "<<route.ticks<<" ticks\n";
    }
    std::cout<<"Source grenade motion, wall/body layers, lifetime, FPS and partial-step checkpoint tests passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
