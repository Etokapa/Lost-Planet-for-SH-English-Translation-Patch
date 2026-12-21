#include "campaign.hpp"
#include "anchor_math.hpp"
#include "anchor_physics.hpp"
#include "state_codec.hpp"
#include <iostream>
#include <cmath>
#include <fstream>
#include <sstream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc==3&&std::string(argv[1])=="--player-pose"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original player pose trace");std::string line;int count=0;
        while(std::getline(file,line))if(line.starts_with("playerPose,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;float yaw,prior,pitch,outYaw,upperPitch,upperYaw;int moving,firing,back,ground,frame,action,poseFrame,direction;
            check(static_cast<bool>(row>>tag>>yaw>>prior>>moving>>firing>>back>>ground>>frame>>action>>poseFrame>>pitch>>outYaw>>upperPitch>>upperYaw>>direction),"Malformed original player pose row");
            auto actual=lp::sourcePlayerPose(12.75f,prior,0,0,25.75f,yaw,frame,moving,firing,back,ground);
            check(actual.action==action&&actual.frame==poseFrame&&actual.direction==direction&&actual.pitch==pitch&&actual.yaw==outYaw&&actual.upperPitch==upperPitch&&actual.upperYaw==upperYaw,"Original human relative pose differs");++count;
        }
        check(count==1296,"Incomplete original player pose matrix");std::cout<<count<<" original human directional/backward/airborne pose cases matched\n";
    }
    if(argc==3&&std::string(argv[1])=="--anchor-pose"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original anchor pose trace");std::string line;int count=0;
        while(std::getline(file,line))if(line.starts_with("anchorPose,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;float bodyPitch,bodyYaw,aimPitch,aimYaw,priorPitch,priorYaw,pitch,yaw,upperPitch,upperYaw;int frame,action,poseFrame,direction;
            check(static_cast<bool>(row>>tag>>bodyPitch>>bodyYaw>>aimPitch>>aimYaw>>priorPitch>>priorYaw>>frame>>action>>poseFrame>>pitch>>yaw>>upperPitch>>upperYaw>>direction),"Malformed original anchor pose row");
            lp::AnchorAimPose prior;prior.pitch=priorPitch;prior.yaw=priorYaw;auto actual=lp::sourceAnchorAimPose(prior,bodyPitch,bodyYaw,aimPitch,aimYaw);
            if(actual.action!=action||frame%12!=poseFrame||actual.direction!=direction||actual.pitch!=pitch||actual.yaw!=yaw||actual.upperPitch!=upperPitch||actual.upperYaw!=upperYaw)
                throw std::runtime_error("Original anchor pose differs at row "+std::to_string(count)+" native="+lp::Json({actual.action,actual.pitch,actual.yaw,actual.upperPitch,actual.upperYaw}).dump()+" source="+lp::Json({action,pitch,yaw,upperPitch,upperYaw}).dump());++count;
        }
        check(count==1296,"Incomplete original anchor pose matrix");std::cout<<count<<" original anchor directional/relative-angle/frame cases matched\n";
    }
    auto direction=lp::sourceAnchorDirection(-51.289093*3.141592653589793/180,-.8027344*3.141592653589793/180);
    auto step=lp::sourceAnchorMove(direction,400),back=lp::sourceAnchorMove(direction,-500);
    check(step.x==-312&&step.y==-6&&step.z==-250&&back.x==390&&back.y==7&&back.z==312,"Recorded integer anchor transform endpoints differ");
    lp::CollisionWorld world;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};floor.expanded=floor.vertices;floor.normal={0,1,0};floor.minimum={-10000,0,-10000};floor.maximum={10000,0,10000};world.layers[0].push_back(floor);
    lp::Mission mission;mission.life=1000;mission.heat=200;mission.yaw=180;
    if(argc==2){
        const std::filesystem::path root=argv[1];auto manifest=lp::readJson(root/"manifest.json");
        auto bytes=[&](const std::string& key){return lp::readBinary(root/lp::assetByKey(manifest.at("assets"),key).at("file").get<std::string>());};
        auto stage=lp::Mission::decode(bytes("mission.jar!/mis_3_4.mdt"));
        auto cave=lp::CollisionWorld::decode(bytes("stage.jar!/stage"+std::to_string(stage.map+1)+"Area1.elv"));
        lp::Vec3 inTunnel{-4888,21,-3931};auto roof=cave.raycast({inTunnel.x,inTunnel.y+160,inTunnel.z},{inTunnel.x,inTunnel.y+850,inTunnel.z},28);
        check(roof.has_value(),"Missing authored 3-4 tunnel ceiling fixture");
        auto stop=lp::sweepAnchorBody(cave,inTunnel,{inTunnel.x,inTunnel.y+690,inTunnel.z});
        check(stop&&stop->y+160<inTunnel.y+160+690**roof,"Mission 3-4 Anchor could cross the real tunnel roof");
        lp::Campaign jumper;jumper.reset(stage,cave);jumper.player.position=jumper.player.previous=inTunnel;
        jumper.anchorTicks=1;jumper.anchorPhase=lp::AnchorPhase::Jumping;jumper.anchorPhaseTicks=18;
        for(int i=0;i<15;++i){jumper.tick(cave,{});check(jumper.player.position.y+160<inTunnel.y+160+690**roof,"Anchor jump or its follow-through escaped the tunnel");}
        std::cout<<"Mission 3-4 authored tunnel roof stops Anchor ascent\n";
    }
    {
        auto cliff=world;
        lp::CollisionTriangle overhang;
        overhang.vertices={lp::Vec3{-100,100,-200},lp::Vec3{100,100,-200},lp::Vec3{0,500,-200}};
        overhang.minimum={-100,100,-200};overhang.maximum={100,500,-200};
        cliff.layers[2].push_back(overhang);
        lp::Campaign climber;climber.reset(mission,cliff);
        climber.player.position=climber.player.previous={};climber.anchorTarget={0,110,-250};
        climber.anchorPhase=lp::AnchorPhase::Pulling;climber.anchorTicks=1;climber.anchorConnected=true;
        for(int i=0;i<3;++i)climber.tick(cliff,{});
        check(climber.player.position.z>-200&&climber.anchorPhase==lp::AnchorPhase::Jumping,"Anchor dragged the player through a visible cliff overhang");
    }
    for(int mode=0;mode<3;mode++)for(int id=0;id<(mode?2:1);id++)for(bool blocked:{false,true}){
        auto source=mission;source.objects.push_back({6,blocked?1000:1,1,0,0,{}});source.objects.push_back({6,blocked?1:100,0,0,0,{}});
        lp::Campaign player;player.reset(source,world);if(mode==1)player.enableCoop(world);if(mode==2)player.enableDuel(world,{},0,90,false);
        player.actor(id).player.position=player.actor(id).player.previous={0,0,0};lp::Campaign copy;lp::decodeCampaignState(copy,lp::encodeCampaignState(player));
        lp::CampaignInput controls;controls.forward=1;player.tick(world,id==0?controls:lp::CampaignInput{},id==1?controls:lp::CampaignInput{});copy.tick(world,id==0?controls:lp::CampaignInput{},id==1?controls:lp::CampaignInput{});
        check(lp::campaignState(player)==lp::campaignState(copy),"Boundary warning/movement changed across checkpoint");
        check(player.actor(id).wallHit==blocked&&(blocked?player.actor(id).player.position.z==0:player.actor(id).player.position.z<0),"Player used an enabled/earlier boundary instead of the disabled final record");
    }
    for(int fps:{30,60,144,1000}){
        lp::Explorer player;player.reset(mission,world);player.position.y=player.previous.y=1000;player.grounded=false;lp::Clock clock;
        for(int frame=0;frame<fps*2;frame++)for(int ticks=clock.advance(1.0/fps);ticks>0;ticks--)player.tick(world,0,0,0);
        check(player.grounded&&player.position.y==0&&player.velocityY==0,"Gravity/landing varies by display rate");
        player.velocityY=1000;player.tick(world,0,0,0);double height=player.position.y;player.tick(world,0,0,0);
        check(player.position.y>height&&height>0,"Upward motion was snapped back to the floor");
    }
    lp::CollisionTriangle wall;wall.vertices={lp::Vec3{-2000,0,-800},lp::Vec3{2000,0,-800},lp::Vec3{0,3000,-800}};wall.expanded=wall.vertices;wall.normal={0,0,1};wall.minimum={-2000,0,-800};wall.maximum={2000,3000,-800};world.layers[2].push_back(wall);
    {
        lp::Campaign poses;poses.reset(mission,world);poses.enableCoop(world);
        poses.actor(0).cameraYawOffset=1.7;poses.actor(1).cameraYawOffset=-1.7;
        lp::CampaignInput look;look.held=lp::MoveCamera;poses.tick(world,look,look);
        for(int id=0;id<2;id++){lp::Campaign::ActorScope actor(poses,id);
            check(poses.playerPoseDirection==(id?1:-1)&&poses.playerAnimation(0).upper.action==(id?3:1),"Human directional pose did not use independent camera aim");
            check(std::abs(poses.playerUpperYawOffset()-(id?1:-1)*3.141592653589793/2)<1e-6,"Human upper object direction lost quarter turn");}
        lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(poses));
        poses.tick(world,{0,0,0,0,lp::Anchor},{0,0,0,0,lp::Anchor});restored.tick(world,{0,0,0,0,lp::Anchor},{0,0,0,0,lp::Anchor});
        check(lp::campaignState(poses)==lp::campaignState(restored),"Normal-to-anchor angle history changed across checkpoint");
        for(int id=0;id<2;id++)check(poses.actor(id).playerRelativeYaw==poses.actor(id).anchorAim.yaw,"Anchor lost normal relative angle history");
        poses.damagePlayer(50,-1,lp::Vec3{0,0,-100});
        check(poses.anchorTicks==0&&!poses.anchorConnected&&poses.anchorPhase==lp::AnchorPhase::Idle,"Damage left stale anchor state");
        lp::Campaign backward;backward.reset(mission,world);backward.tick(world,{-1});
        check(backward.movingBackwards&&backward.playerAnimation(.75).lower.frame<backward.playerAnimation(0).lower.frame,"Backward animation did not run in reverse");
        for(int i=0;i<12;i++)backward.tick(world,{-1});backward.tick(world,{});
        check(std::abs(backward.walkFrames-1./3)<1e-8,"Stopping did not restart the source pose clock");
        backward.tick(world,{});check(std::abs(backward.walkFrames-2./3)<1e-8,"Idle pose clock did not advance independently of mission time");
        backward.tick(world,{1});check(std::abs(backward.walkFrames-1./3)<1e-8,"Walking resumed a stale source pose clock");
    }
    lp::Campaign game;game.reset(mission,world);game.aimPitch=.2;game.tick(world,{0,0,0,0,lp::Anchor});
    check(!game.anchorConnected&&game.anchorPhase==lp::AnchorPhase::Windup,"Anchor skipped original 300-ms windup");
    check(game.playerAnimation(0).upper.action==37,"Anchor firing action is missing");
    for(int mode=0;mode<2;mode++){
        lp::Campaign poses;poses.reset(mission,world);if(mode)poses.enableCoop(world);
        for(int id=0;id<poses.actorCount();id++)poses.actor(id).cameraYawOffset=id?-1.7:1.7;
        poses.tick(world,{0,0,0,0,lp::Anchor},mode?lp::CampaignInput{0,0,0,0,lp::Anchor}:lp::CampaignInput{});
        for(int id=0;id<poses.actorCount();id++){
            lp::Campaign::ActorScope scope(poses,id);
            check(poses.anchorAim.action==(id?38:35),"Anchor directional selection lost independent actor aim");
            check(std::abs(poses.playerUpperYawOffset()-(id?1:-2)*3.141592653589793/2)<1e-6,"Anchor upper object lost original quarter turn");
            check(poses.playerAnimation(.75).upper.frame>poses.playerAnimation(0).upper.frame,"Anchor pose does not interpolate");
        }
        for(int tick=0;tick<12;tick++){
            lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(poses));
            poses.tick(world,{});restored.tick(world,{});check(lp::campaignState(poses)==lp::campaignState(restored),"Anchor directional pose changed across checkpoint");
        }
    }
    auto launch=game.anchorLaunch;auto launchYaw=game.anchorYaw,launchPitch=game.anchorPitch;
    for(int i=0;i<17;i++)game.tick(world,{});
    check(game.anchorPhase==lp::AnchorPhase::Pulling&&game.anchorConnected,"Anchor did not hook a visible wall after extension");
    for(int i=0;i<14;i++)game.tick(world,{});
    check(game.player.position.z<-400&&game.player.position.z>-800&&game.anchorPhase==lp::AnchorPhase::Jumping,"Anchor failed to pull without crossing the wall");
    check(game.anchorLaunch.x==launch.x&&game.anchorLaunch.y==launch.y&&game.anchorLaunch.z==launch.z&&game.anchorYaw==launchYaw&&game.anchorPitch==launchPitch,"Anchor cable launch pose moved during pull");
    for(int i=0;i<30;i++)game.tick(world,{});
    check(game.anchorTicks==0&&game.player.position.y>200,"Anchor jump impulse/recovery missing");
    game.reset(mission,world);game.player.grounded=false;game.tick(world,{0,0,0,0,lp::Anchor});check(!game.anchorTicks,"Anchor fired while airborne");
    game.reset(mission,world);game.aimPitch=-1;game.tick(world,{0,0,0,0,lp::Anchor});
    for(int i=0;i<40;i++){game.tick(world,{});if(i==10)check(game.anchorPhase==lp::AnchorPhase::Extending&&!game.anchorConnected&&game.anchorHead.y<0,"Ground contact incorrectly hooked or immediately retracted the source anchor");}
    check(!game.anchorTicks&&game.player.position.z==0,"Ground hooked as a wall");
    world.layers[2].clear();wall.vertices={lp::Vec3{-2000,0,-1500},lp::Vec3{2000,0,-1500},lp::Vec3{0,3000,-1500}};wall.expanded=wall.vertices;wall.minimum.z=wall.maximum.z=-1500;world.layers[2].push_back(wall);
    game.reset(mission,world);game.tick(world,{0,0,0,0,lp::Anchor});for(int i=0;i<40;i++)game.tick(world,{});
    check(!game.anchorTicks&&game.player.position.z==0,"Anchor exceeded original 1000-unit reach");
    world.layers[2].clear();game.reset(mission,world);game.tick(world,{0,0,0,0,lp::Anchor});
    for(int i=1;i<35;i++)game.tick(world,{});
    check(game.anchorTicks&&game.anchorPhase==lp::AnchorPhase::Recovering&&game.playerAnimation(0).upper.action==37,"Missed anchor released the original 1.2-second committed action early");
    check(game.playerAnimation(0).upper.frame>11,"Missed-anchor recovery animation wrapped to its first frame");
    game.tick(world,{});check(!game.anchorTicks,"Missed anchor did not finish at twelve source updates");
    for(int fps:{30,60,144,1000}){
        game.reset(mission,world);lp::Clock clock;int updates=0;
        for(int frame=0;frame<fps*2;frame++)for(int ticks=clock.advance(1./fps);ticks>0;--ticks){
            game.tick(world,updates++==0?lp::CampaignInput{0,0,0,0,lp::Anchor}:lp::CampaignInput{});
            if(updates==35)check(game.anchorTicks>0,"Presentation rate shortened missed-shot commitment");
            if(updates==36)check(!game.anchorTicks,"Presentation rate changed missed-shot recovery endpoint");}
        check(updates==60&&!game.anchorTicks,"Anchor timing discarded fixed simulation updates");
    }
    if(argc==3&&std::string(argv[1])=="--recorded"){
        std::ifstream trace(argv[2]);std::string line;std::vector<lp::Json> frames;while(std::getline(trace,line))frames.push_back(lp::Json::parse(line));
        check(frames.size()==90,"Incomplete original anchor recording");size_t input=frames.size(),flight=frames.size();
        for(size_t i=0;i<frames.size();i++){if(frames[i].at("input")=="phone-anchor")input=i;if(flight==frames.size()&&frames[i].at("anchorEnabled").get<bool>())flight=i;}
        check(input<frames.size()&&flight<frames.size(),"Original recording has no active anchor");
        check(!frames[flight].at("anchorHooked").get<bool>(),"Unobstructed flight comparison cannot accept a hooked recording");
        const auto& body=frames[input].at("position");const auto& angles=frames[flight].at("anchorAngles");
        lp::Mission source=mission;source.spawn={body[0],body[1],-body[2].get<double>()};lp::CollisionWorld empty;
        auto referenceFloor=floor;for(auto& vertex:referenceFloor.vertices)vertex.y=source.spawn.y;
        referenceFloor.minimum.y=referenceFloor.maximum.y=source.spawn.y;empty.layers[0].push_back(referenceFloor);
        lp::Campaign recorded;recorded.reset(source,empty);recorded.player.yaw=frames[input]["angles"][1].get<double>()*3.141592653589793/180;
        // Compare flight using the actually recorded launch orientation. Aim
        // selection/camera lag are deliberately not claimed by this fixture.
        recorded.cameraYawOffset=(angles[1].get<double>()*3.141592653589793/180-recorded.player.yaw)/std::pow(.55,lp::tickSeconds*10);
        recorded.aimPitch=-angles[0].get<double>()*3.141592653589793/180;
        lp::Campaign resumed;int compared=0;
        for(int tick=1;tick<=36;tick++){
            recorded.tick(empty,tick==1?lp::CampaignInput{0,0,0,0,lp::Anchor}:lp::CampaignInput{});if(tick==10)lp::decodeCampaignState(resumed,lp::encodeCampaignState(recorded));
            else if(tick>10){resumed.tick(empty,{});check(lp::campaignState(recorded)==lp::campaignState(resumed),"Partial anchor source step diverged after checkpoint restore");}
            if(tick%3==0&&tick>=12&&tick<=27){const auto& expected=frames[input+tick/3].at("anchorPosition");auto actual=recorded.anchorHead;
                if(std::abs(actual.x-expected[0].get<double>())>.001||std::abs(actual.y-expected[1].get<double>())>.001||std::abs(actual.z+expected[2].get<double>())>.001)
                    throw std::runtime_error("Native flight differs from original anchor head at tick "+std::to_string(tick));++compared;}
            if(tick==35)check(recorded.anchorTicks>0,"Recorded missed-shot commitment ended early");
        }
        check(compared==6&&!recorded.anchorTicks,"Original anchor endpoint/action comparison incomplete");
        std::cout<<"Six actual original-game extension/retraction/disable poses and 1.2-second recovery matched; partial-step checkpoint continuation exact\n";
    }
    if(argc==4&&std::string(argv[1])=="--recorded-hook"){
        std::ifstream file(argv[2]);std::vector<lp::Json> frames;std::string line;while(std::getline(file,line))frames.push_back(lp::Json::parse(line));
        size_t first=0;for(;first<frames.size();first++)if(frames[first]["anchorEnabled"].get<bool>())break;
        check(first>0&&first+12<frames.size(),"Incomplete original hooked-anchor recording");
        std::filesystem::path assets=argv[3];auto manifest=lp::readJson(assets/"manifest.json");
        auto field=lp::CollisionWorld::decode(lp::readBinary(assets/lp::assetByKey(manifest["assets"],"stage.jar!/stage1Area1.elv")["file"].get<std::string>()));
        lp::Mission source;source.life=1000;source.heat=500;const auto& pose=frames[first];auto body=pose["position"];
        // Component comparison is seeded from the recorded launch pose, not
        // represented as an unassisted complete native gameplay route.
        source.spawn={body[0],body[1],-body[2].get<double>()};source.yaw=180;lp::Campaign native,continued;native.reset(source,field);
        native.player.position=native.player.previous=source.spawn;native.player.grounded=true;
        native.player.yaw=pose["angles"][1].get<double>()*3.141592653589793/180;native.aimPitch=-pose["anchorAngles"][0].get<double>()*3.141592653589793/180;
        for(int tick=1;tick<=48;tick++){
            native.tick(field,tick==1?lp::CampaignInput{0,0,0,0,lp::Anchor}:lp::CampaignInput{});
            if(tick==16)lp::decodeCampaignState(continued,lp::encodeCampaignState(native));
            else if(tick>16){continued.tick(field,{});check(lp::campaignState(native)==lp::campaignState(continued),"Partial pull step changed after restoring checkpoint");}
            if(tick>=12&&tick%3==0){const auto& frame=frames[first+tick/3-4];auto expected=frame["position"];auto actual=native.player.position;
                if(std::max({std::abs(actual.x-expected[0].get<double>()),std::abs(actual.y-expected[1].get<double>()),std::abs(actual.z+expected[2].get<double>())})>.02)
                    throw std::runtime_error("Hook body differs at native tick "+std::to_string(tick)+": "+lp::Json({actual.x,actual.y,actual.z}).dump()+" vs "+expected.dump());
                check(native.player.grounded==frame["grounded"].get<bool>(),"Recorded hook/recovery grounded flag differs");
                check(native.player.velocityY/10==frame.at("playerUpper").get<int>(),"Recorded hook/recovery vertical velocity differs");
                if(tick<=15){auto head=frame["anchorPosition"];if(std::max({std::abs(native.anchorHead.x-head[0].get<double>()),std::abs(native.anchorHead.y-head[1].get<double>()),std::abs(native.anchorHead.z+head[2].get<double>())})>.02)
                    throw std::runtime_error("Hook head differs at tick "+std::to_string(tick));}
            }
        }
        check(!native.anchorTicks&&native.player.position.y>1400,"Recorded recovery action did not finish its jump");
        std::cout<<"13 original hook/pull/recovery body poses, grounded/vertical-velocity states, two head poses and exact partial-step checkpoint matched (0.02 units); recorded launch pose only\n";
    }
    std::cout<<"Ten single-player/co-op/Versus boundary warning/checkpoint cases; display-independent gravity, landing, upward motion and anchor attachment/pull passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
