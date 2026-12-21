#include "prediction.hpp"
#include <algorithm>
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
struct Transit{double at;bool toHost;lp::NativeMessage message;};
int main(){try{
    lp::Mission mission;mission.life=1000;mission.heat=500;mission.yaw=180;mission.weapons={lp::MissionWeapon{0,600},lp::MissionWeapon{-1}};
    lp::MissionEnemy enemy;enemy.type=10;enemy.life=500;enemy.enabled=1;enemy.position={0,0,-700};mission.enemies.push_back(enemy);
    mission.events.push_back({0,2,{1,0,0,0,0,0},0,{}});mission.triggers.push_back({0,0,4,{5,0,0,0,0,0},1});
    lp::CollisionWorld world;
    for(int layer:{2,3,4}){
        lp::CollisionWorld geometry;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};
        floor.minimum={-10000,0,-10000};floor.maximum={10000,0,10000};geometry.layers[0].push_back(floor);
        lp::CollisionTriangle wall;wall.vertices={lp::Vec3{-1000,-100,-400},lp::Vec3{1000,-100,-400},lp::Vec3{0,1000,-400}};
        wall.minimum={-1000,-100,-400};wall.maximum={1000,1000,-400};geometry.layers[layer].push_back(wall);
        auto walkMission=mission;walkMission.enemies.clear();walkMission.events.clear();walkMission.triggers.clear();
        lp::Campaign authority,replica;authority.reset(walkMission,geometry);authority.enableCoop(geometry);
        authority.player.position=authority.player.previous={2000,0,0};authority.actor(1).player.position=authority.actor(1).player.previous={};
        lp::restoreCampaignState(replica,lp::campaignState(authority));
        for(int tick=0;tick<30;tick++){
            lp::CampaignInput input{1,0,0};authority.tick(geometry,{},input);replica.predictMovement(geometry,input,1);
            auto a=authority.actor(1).player.position,b=replica.actor(1).player.position;
            check(std::abs(a.x-b.x)+std::abs(a.y-b.y)+std::abs(a.z-b.z)<1e-9,"Guest prediction and host disagree on authored body collision layers");
        }
        double z=authority.actor(1).player.position.z;
        check(layer==2?z<-700:z>-370,"Predicted guest crossed a body barrier or was blocked by visible-only geometry");
    }
    int movementChecks=0;
    for(int id=0;id<2;id++)for(bool exploration:{false,true})for(int layout=0;layout<6;layout++){
        lp::CollisionWorld floor;lp::CollisionTriangle face;face.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};
        face.expanded=face.vertices;face.minimum={-10000,0,-10000};face.maximum={10000,0,10000};face.normal={0,4096,0};floor.layers[0].push_back(face);
        auto route=mission;route.enemies.clear();route.events.clear();route.triggers.clear();
        if(layout){route.objects.push_back({6,layout==1?2:300,1,0,0,{}});
            route.objects.push_back({6,layout==1?300:layout==2?2:layout==3?0:layout==4?-1:20,0,0,0,{}});}
        lp::Campaign authority,replica;authority.reset(route,floor);authority.enableCoop(floor);authority.exploration=exploration;
        authority.actor(id).player.position=authority.actor(id).player.previous={};authority.actor(id).aimPitch=.99;
        authority.actor(1-id).player.position=authority.actor(1-id).player.previous={2000,0,2000};
        lp::restoreCampaignState(replica,lp::campaignState(authority));
        for(int tick=0;tick<90;tick++){
            lp::CampaignInput input;
            if(tick<12){input.held=lp::MoveCamera;input.forward=-1;input.right=.3;input.pitch=1;}
            else if(tick<30)input.forward=1;
            else if(tick<42)input.forward=-1;
            else if(tick<51)input.right=.7;
            else if(tick<60){input.held=lp::MoveCamera|lp::AimDown;input.forward=.2;input.right=-.5;input.pitch=.3;}
            else if(tick>=72){input.forward=.8;input.right=.2;input.turn=.1;}
            if(tick==23||tick==67)input.pressed|=lp::ChangeMode;
            if(tick==64)input.pressed|=lp::QuickTurn;
            authority.tick(floor,id?lp::CampaignInput{}:input,id?input:lp::CampaignInput{});replica.predictMovement(floor,input,id);
            const auto& a=authority.actor(id);const auto& b=replica.actor(id);
            auto equal=[](double x,double y){return std::abs(x-y)<1e-9;};auto vector=[&](lp::Vec3 x,lp::Vec3 y){return equal(x.x,y.x)&&equal(x.y,y.y)&&equal(x.z,y.z);};
            if(!vector(a.player.position,b.player.position)||!vector(a.player.attempted,b.player.attempted)||!vector(a.player.previous,b.player.previous)||
                !equal(a.player.yaw,b.player.yaw)||!equal(a.player.previousYaw,b.player.previousYaw)||!equal(a.player.velocityY,b.player.velocityY)||a.player.grounded!=b.player.grounded||
                !equal(a.aimPitch,b.aimPitch)||!equal(a.previousAimPitch,b.previousAimPitch)||!equal(a.cameraYawOffset,b.cameraYawOffset)||!equal(a.previousCameraYawOffset,b.previousCameraYawOffset)||
                a.manualAim!=b.manualAim||a.firstPerson!=b.firstPerson||a.walking!=b.walking||a.movingBackwards!=b.movingBackwards||!equal(a.walkFrames,b.walkFrames)||(!exploration&&a.wallHit!=b.wallHit))
                throw std::runtime_error("Predicted movement/view/pose-clock mismatch: actor="+std::to_string(id)+" exploration="+std::to_string(exploration)+" boundary="+std::to_string(layout)+" tick="+std::to_string(tick));
            check(replica.ticks==0&&replica.actor(id).rounds==600&&replica.projectiles.empty(),"Movement prediction advanced authoritative time/combat");++movementChecks;
        }
    }
    check(movementChecks==2160,"Incomplete host/predicted movement coverage");
    std::cout<<movementChecks<<" host/predicted movement, boundary, camera, backwards and idle/walk-clock updates matched for both actors\n";
    for(int latency:{50,100,200}){
        lp::NativeHello identity;identity.engine=std::string(64,'a');identity.assets=std::string(64,'b');identity.mode="coop";identity.role=1;identity.playerId="PLAYER123456";
        auto other=identity;other.role=2;other.playerId="PLAYER234567";
        lp::NativeSession host,guest;host.begin(identity,0);guest.begin(other,0);
        for(const auto& message:host.drain())guest.receive(message,0);for(const auto& message:guest.drain())host.receive(message,0);
        host.startMission(1,false,0);host.takeStart();for(const auto& message:host.drain())guest.receive(message,0);auto start=guest.takeStart();guest.loaded(start->serial,0);
        for(const auto& message:guest.drain())host.receive(message,0);host.loaded(start->serial,0);
        lp::Campaign authority,replica;authority.reset(mission,world);authority.enableCoop(world);authority.player.position=authority.player.previous={-2000,0,0};
        authority.actor(1).player.position=authority.actor(1).player.previous={0,0,0};lp::restoreCampaignState(replica,lp::campaignState(authority));
        lp::GuestPrediction prediction;std::deque<Transit> fromHost,fromGuest;int sent=0;
        auto enqueue=[&](lp::NativeSession& session,std::deque<Transit>& queue,bool toHost,double now){for(auto& message:session.drain()){
            double jitter=((++sent%5)-2)*.003;double at=now+latency/2000.+jitter;if(!queue.empty())at=std::max(at,queue.back().at);
            queue.push_back({at,toHost,std::move(message)});}};
        for(int frame=0;frame<600;frame++){
            double now=frame/60.;
            for(auto* queue:{&fromHost,&fromGuest})while(!queue->empty()&&queue->front().at<=now){auto message=std::move(queue->front());queue->pop_front();(message.toHost?host:guest).receive(message.message,now);}
            if(auto snapshot=guest.takeSnapshot())prediction.reconcile(replica,world,*snapshot);
            if(frame%2==0){lp::CampaignInput input{0,0,0,lp::Attack};auto sequence=guest.submitInput(input,false);prediction.advance(replica,world,sequence,input,false);
                auto remote=host.consumeInput(now);authority.tick(world,{},remote.input);host.publish(authority);}
            host.update(now);guest.update(now);enqueue(host,fromHost,false,now);enqueue(guest,fromGuest,true,now);
            check(host.active()&&guest.active(),"Latency/jitter disconnected a healthy session");
        }
        check(authority.missionCompleted&&replica.missionCompleted&&authority.kills==1&&replica.kills==1&&authority.shots==0&&authority.actor(1).shots>=6,"Delayed guest-only attacks failed authoritative kill/objective");
        check(host.pingMilliseconds()>latency-30&&host.pingMilliseconds()<latency+80,"Latency test did not measure peer RTT");
        check(prediction.pending()<20,"Prediction backlog grew without acknowledgement");
        std::cout<<latency<<" ms RTT + jitter: guest kill/objective, snapshot authority and input reconciliation passed\n";
    }
    lp::Campaign game;game.reset(mission,world);game.enableCoop(world);int rounds=game.actor(1).rounds,health=game.enemies[0].health;
    game.predictMovement(world,{1,0,0,lp::Attack,lp::Grenade},1);
    check(game.actor(1).rounds==rounds&&game.enemies[0].health==health&&game.projectiles.empty()&&game.ticks==0,"Guest prediction mutated authoritative combat/time");
    game.reset(mission,world);game.enableCoop(world);game.actor(1).magazine=1;double yaw=game.actor(1).player.yaw;
    game.predictMovement(world,{0,0,0,0,lp::Reload|lp::QuickTurn},1);
    check(game.actor(1).player.yaw==yaw,"Guest predicted a quick turn rejected by authoritative reload priority");
    game.actor(1).magazine=0;game.health=0;game.actor(1).player.position=game.player.position;yaw=game.actor(1).player.yaw;
    game.predictMovement(world,{0,0,0,0,lp::Pickup|lp::QuickTurn},1);
    check(game.actor(1).player.yaw==yaw&&game.health==0,"Guest predicted a rejected turn or authoritatively revived its partner");
    game.reset(mission,world);game.enableCoop(world);yaw=game.actor(1).player.yaw;game.predictMovement(world,{0,0,0,0,lp::QuickTurn},1);
    check(game.actor(1).player.previousYaw==yaw&&std::abs(game.actor(1).player.yaw-yaw+48*3.141592653589793/180)<1e-8,"Guest quick turn lost its previous pose or skipped easing");
    std::cout<<"Movement-only prediction cannot spend ammunition, apply damage, spawn projectiles or advance the world\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
