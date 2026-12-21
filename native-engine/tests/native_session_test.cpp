#include "native_session.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void deliver(lp::NativeSession& from,lp::NativeSession& to,double now){for(const auto& message:from.drain())to.receive(message,now);}
int main(){try{
    lp::NativeHello identity;identity.engine=std::string(64,'a');identity.assets=std::string(64,'b');identity.mode="coop";identity.role=1;identity.playerId="PLAYER123456";
    auto other=identity;other.role=2;other.playerId="PLAYER234567";
    lp::NativeSession host,guest;host.begin(identity,0);guest.begin(other,0);deliver(host,guest,0);deliver(guest,host,0);
    check(host.phase()==lp::SessionPhase::Lobby&&guest.connected(),"Compatible peers did not enter lobby");
    check(!host.offline()&&!host.ownsWorld()&&!guest.ownsWorld()&&host.canStartMission()&&!guest.canStartMission()&&!host.canControlResults(),"Lobby obtained live-world/result authority");
    host.startMission(1,false,1);auto hostStart=host.takeStart();deliver(host,guest,1);auto guestStart=guest.takeStart();
    check(hostStart&&guestStart&&guestStart->serial==hostStart->serial&&guestStart->mission==1&&!guestStart->friendlyFire,"Mission start changed in transit");
    host.loaded(hostStart->serial,1);check(host.phase()==lp::SessionPhase::Loading,"Host ran before guest loaded");guest.loaded(guestStart->serial,1);deliver(guest,host,1);
    check(host.phase()==lp::SessionPhase::Playing,"Ready handshake failed");
    check(host.ownsWorld()&&!guest.ownsWorld()&&host.canControlResults()&&guest.canControlResults()&&host.canStartMission()&&!guest.canStartMission(),"Live host/guest control policy differs");
    guest.submitInput({1,0,0,lp::Attack,lp::Pickup},true);guest.submitInput({0,1,0,0,lp::Pickup},true);deliver(guest,host,1.1);
    auto first=host.consumeInput(1.1),second=host.consumeInput(1.13),held=host.consumeInput(1.16);
    check(first.sequence==1&&second.sequence==2&&first.input.pressed==lp::Pickup&&second.input.pressed==lp::Pickup&&!held.input.pressed,"Rapid presses were lost/repeated");
    check(second.typeB&&second.input.right==1,"Axes/control scheme changed");check(!host.consumeInput(1.5).input.right,"Stale held input was retained");
    lp::Campaign campaign;campaign.enableCoop(lp::CollisionWorld{});campaign.missionKey="1-1";host.publish(campaign);deliver(host,guest,1.5);auto snapshot=guest.takeSnapshot();
    check(snapshot&&snapshot->acknowledged==2&&snapshot->state.at("actors").size()==2,"Authoritative world/ack lost");
    std::vector<lp::SoundCue> cues{{lp::Cue::Shot,0,1},{lp::Cue::Damage,0,0},{lp::Cue::SourceEffect,21,-1}};host.publish(campaign,cues);auto eventFrames=host.drain();
    for(const auto& message:eventFrames)guest.receive(message,1.6);auto receivedCues=guest.takeCues();
    check(receivedCues.size()==3&&receivedCues[0].actor==1&&receivedCues[1].kind==lp::Cue::Damage&&receivedCues[2].kind==lp::Cue::SourceEffect&&receivedCues[2].weapon==21,"Authoritative actor-owned/original-bank sound events changed");
    for(const auto& message:eventFrames)guest.receive(message,1.7);check(guest.takeCues().empty(),"Repeated event replayed audio/vibration");
    auto invalidAudio=guest;invalidAudio.receive({lp::MessageType::Event,lp::Json::array({1,2,lp::Json::array({lp::Json::array({static_cast<int>(lp::Cue::SourceEffect),25,-1})})})},1.8);
    check(invalidAudio.phase()==lp::SessionPhase::Disconnected,"Out-of-bank original sound event was accepted");
    host.update(2);deliver(host,guest,2.05);deliver(guest,host,2.1);check(host.pingMilliseconds()>99&&host.pingMilliseconds()<101,"Ping is not actual peer round trip");
    // A disconnected match keeps only the original partner binding and epoch.
    // The caller retains the authoritative world; no damage/downed state resets.
    auto recoveringHost=host,recoveringGuest=guest;recoveringHost.close();recoveringGuest.close();
    check(recoveringHost.recoverable()&&recoveringGuest.recoverable(),"Active match cannot be recovered");
    for(auto* stopped:{&recoveringHost,&recoveringGuest}){
        check(!stopped->offline()&&!stopped->ownsWorld()&&!stopped->canControlResults()&&!stopped->canStartMission(),"Disconnected peer obtained offline authority");
        for(auto phase:{lp::CampaignPhase::Playing,lp::CampaignPhase::Dialogue,lp::CampaignPhase::Success,lp::CampaignPhase::Failed,lp::CampaignPhase::Menu}){
            auto frozen=campaign;frozen.phase=phase;auto before=lp::campaignState(frozen);
            for(int tick=0;tick<60;tick++){
                if(stopped->ownsWorld())frozen.tick(lp::CollisionWorld{},{1,1,1,lp::Attack,lp::Pickup|lp::Confirm});
                if(stopped->canControlResults())frozen.acknowledge();
            }
            check(lp::campaignState(frozen)==before,"Disconnected simulation/result requests mutated retained state");
        }
        auto abandoned=*stopped;abandoned.abandon();check(abandoned.offline()&&abandoned.ownsWorld()&&abandoned.canStartMission()&&abandoned.canControlResults()&&!abandoned.recoverable(),"Explicit leave did not reset protocol to offline");
    }
    recoveringHost.reconnect(2.2);recoveringGuest.reconnect(2.2);
    check(!recoveringHost.offline()&&!recoveringHost.ownsWorld()&&!recoveringHost.canStartMission()&&!recoveringHost.canControlResults(),"Reconnect handshake admitted local gameplay/restart");
    auto wrongPartner=recoveringHost;auto stranger=other;stranger.playerId="STRANGER1234";
    wrongPartner.receive({lp::MessageType::Hello,lp::encodeHello(stranger)},2.3);
    check(!wrongPartner.active()&&wrongPartner.recoverable(),"Wrong partner stole retained match or destroyed recovery binding");
    deliver(recoveringHost,recoveringGuest,2.3);deliver(recoveringGuest,recoveringHost,2.3);
    recoveringHost.startMission(1,false,2.4);auto recoveryStart=recoveringHost.takeStart();deliver(recoveringHost,recoveringGuest,2.4);auto guestRecovery=recoveringGuest.takeStart();
    check(recoveryStart&&guestRecovery&&guestRecovery->serial==2,"Recovery did not advance mission epoch");
    recoveringHost.loaded(2,2.4);recoveringGuest.loaded(2,2.4);deliver(recoveringGuest,recoveringHost,2.4);
    recoveringHost.receive({lp::MessageType::Input,lp::Json::array({1,lp::encodeInput(100,{},false)})},2.5);
    check(!recoveringHost.consumeInput(2.5).sequence,"Old queued input entered recovered match");
    lp::CollisionWorld recoveryWorld;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};
    floor.minimum={-10000,0,-10000};floor.maximum={10000,0,10000};recoveryWorld.layers[0].push_back(floor);
    lp::Mission recoveryMission;recoveryMission.life=1000;recoveryMission.heat=500;recoveryMission.weapons={lp::MissionWeapon{0,600},lp::MissionWeapon{-1}};
    campaign.reset(recoveryMission,recoveryWorld);campaign.enableCoop(recoveryWorld);
    campaign.actor(1).player.position=campaign.actor(1).player.previous=campaign.player.position;
    campaign.actor(1).health=0;campaign.actor(1).heat=37;
    auto retained=lp::campaignState(campaign);recoveringHost.publish(campaign);deliver(recoveringHost,recoveringGuest,2.6);
    auto recovered=recoveringGuest.takeSnapshot();check(recovered&&recovered->state==retained&&recovered->acknowledged==0,"Recovery reset downed player/resources or input acknowledgement");
    lp::Campaign replica;lp::restoreCampaignState(replica,recovered->state);
    for(int tick=0;tick<120;tick++){
        auto invalidDownedInput=lp::CampaignInput{1,1,1,lp::Attack,lp::Pickup};
        campaign.tick(recoveryWorld,{},invalidDownedInput);replica.tick(recoveryWorld,{},invalidDownedInput);
    }
    check(campaign.actor(1).health==0&&campaign.actor(1).heat==37&&campaign.actor(1).shots==0&&lp::campaignState(campaign)==lp::campaignState(replica),"Recovered downed player moved, attacked, self-revived or diverged");
    campaign.tick(recoveryWorld,{0,0,0,0,lp::Pickup},{});replica.tick(recoveryWorld,{0,0,0,0,lp::Pickup},{});
    check(campaign.actor(1).health==1000&&campaign.actor(1).heat==300000&&campaign.actor(1).recoverTicks>0&&lp::campaignState(campaign)==lp::campaignState(replica),"Recovered downed partner could not be revived normally");
    recoveringGuest.submitInput({0,0,0,0,lp::Pickup},false);deliver(recoveringGuest,recoveringHost,2.7);
    check(recoveringHost.consumeInput(2.7).sequence==1,"Recovery did not restart fresh input sequence");
    host.startMission(2,true,3);deliver(host,guest,3);auto next=guest.takeStart();check(next&&next->serial==2&&next->friendlyFire,"Rematch did not advance mission serial");
    guest.loaded(next->serial,3);deliver(guest,host,3);host.receive({lp::MessageType::Input,lp::Json::array({1,lp::encodeInput(999,{},false)})},3.1);
    check(!host.consumeInput(3.1).sequence,"Stale previous mission input affected rematch");
    host.receive({lp::MessageType::Snapshot,lp::Json::array()},3.2);check(host.phase()==lp::SessionPhase::Disconnected,"Guest authority was accepted");
    lp::NativeSession timeout;timeout.begin(identity,0);timeout.receive({lp::MessageType::Hello,lp::encodeHello(other)},0);timeout.update(16);check(timeout.phase()==lp::SessionPhase::Disconnected,"Peer never timed out");
    lp::NativeSession mismatch;mismatch.begin(identity,0);other.assets[0]='f';mismatch.receive({lp::MessageType::Hello,lp::encodeHello(other)},0);check(!mismatch.active(),"Asset mismatch was admitted");
    std::cout<<"Native session handshake/start/ready, rapid input, snapshots/acks, RTT, retained-world recovery/downed revival, rematch, authority and timeout passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
