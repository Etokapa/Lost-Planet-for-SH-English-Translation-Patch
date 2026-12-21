#include "native_session.hpp"
#include "prediction.hpp"
#include "campaign_data.hpp"
#include <iostream>
void check(bool value,const std::string& message){if(!value)throw std::runtime_error(message);}
lp::CampaignInput input(const lp::Json& row){check(row.is_array()&&row.size()==6,"Invalid dual-input tape");return {row[0],row[1],row[2],row[3],row[4],row[5]};}
int main(int argc,char** argv){try{
    if(argc!=4)throw std::runtime_error("Usage: campaign_sync_tests <assets> <complete-coop-routes> <output>");
    std::filesystem::path assets=argv[1],routes=argv[2],output=argv[3];auto manifest=lp::readJson(assets/"manifest.json");
    auto application=std::filesystem::absolute(argv[0]).parent_path()/"lost-planet-windows.exe";
    auto engine=lp::sha256(lp::readBinary(application)),fingerprint=lp::gameplayFingerprint(assets,manifest);lp::Json reports=lp::Json::array();
    for(int ordinal=1;ordinal<=36;ordinal++){
        auto id=lp::missionId(ordinal);auto key=id.key();auto tape=lp::readJson(routes/(key+"-inputs.json")),expected=lp::readJson(routes/(key+"-result.json"));
        check(expected.at("completed").get<bool>()&&expected.at("coop").get<bool>()&&!expected.at("forcedStateEdits").get<bool>()&&!expected.at("assisted").get<bool>(),"Synchronization requires a complete unassisted co-op route: "+key);
        check(expected.at("gameplaySha256")==fingerprint&&expected.at("nativeStateVersion")==lp::nativeStateVersion&&expected.at("inputSha256")==lp::sha256(lp::Json::to_cbor(tape)),"Co-op tape identity mismatch: "+key);
        auto mission=lp::Mission::decode(lp::readBinary(assets/lp::assetByKey(manifest["assets"],"mission.jar!/mis_"+std::to_string(id.chapter)+"_"+std::to_string(id.stage)+".mdt")["file"].get<std::string>()));
        auto world=lp::CollisionWorld::decode(lp::readBinary(assets/lp::assetByKey(manifest["assets"],"stage.jar!/stage"+std::to_string(mission.map+1)+"Area1.elv")["file"].get<std::string>()));
        lp::Campaign authoritative,replica;authoritative.reset(mission,world);authoritative.initializeMissionEntities(world);authoritative.initializeMissionVehicle();authoritative.missionKey=key;authoritative.enableCoop(world);
        for(int type:{10,11,20})if(std::any_of(authoritative.enemies.begin(),authoritative.enemies.end(),[&](const auto& enemy){return enemy.definition.type==type;}))authoritative.hitTracks.load(assets,manifest,type);
        replica.hitTracks=authoritative.hitTracks;
        lp::NativeHello identity;identity.engine=engine;identity.assets=fingerprint;identity.mode="coop";identity.role=1;identity.playerId="HOST12345678";
        auto other=identity;other.role=2;other.playerId="GUEST1234567";
        lp::NativeSession host,guest;lp::NativeFramer toHost,toGuest;lp::GuestPrediction prediction;size_t messages=0,maximumFrame=0;double now=0;
        auto deliver=[&](lp::NativeSession& source,lp::NativeSession& target,lp::NativeFramer& framer){
            for(const auto& message:source.drain()){auto bytes=lp::encodeMessage(message);maximumFrame=std::max(maximumFrame,bytes.size());++messages;
                // Exercise real bounded binary framing, not direct Json delivery.
                for(size_t offset=0;offset<bytes.size();){size_t count=std::min<size_t>(65521,bytes.size()-offset);
                    for(const auto& decoded:framer.feed(std::span<const unsigned char>(bytes).subspan(offset,count),now))target.receive(decoded,now);offset+=count;}
            }
            check(host.active()&&guest.active(),key+" native session failed: "+host.error()+" "+guest.error());
        };
        host.begin(identity,now);guest.begin(other,now);deliver(host,guest,toGuest);deliver(guest,host,toHost);
        host.startMission(ordinal,false,now);host.takeStart();deliver(host,guest,toGuest);auto start=guest.takeStart();check(start.has_value(),"Missing native mission start");
        host.loaded(start->serial,now);guest.loaded(start->serial,now);deliver(guest,host,toHost);host.publish(authoritative);deliver(host,guest,toGuest);
        auto initial=guest.takeSnapshot();check(initial.has_value(),"Missing initial native snapshot");prediction.reconcile(replica,world,*initial);
        for(size_t tick=0;tick<tape.size();tick++){
            now=(tick+1)*lp::tickSeconds;auto local=input(tape[tick][0]),remote=input(tape[tick][1]);
            auto sequence=guest.submitInput(remote,false);prediction.advance(replica,world,sequence,remote,false);deliver(guest,host,toHost);
            auto consumed=host.consumeInput(now);check(consumed.sequence==sequence,"Guest input sequence lost: "+key);
            authoritative.tick(world,local,consumed.input);host.publish(authoritative,authoritative.cues);authoritative.cues.clear();deliver(host,guest,toGuest);guest.takeCues();
            auto snapshot=guest.takeSnapshot();check(snapshot.has_value(),"Missing 30-Hz authoritative world snapshot: "+key);prediction.reconcile(replica,world,*snapshot);
            check(prediction.pending()==0&&lp::campaignState(replica)==lp::campaignState(authoritative),"Native framed snapshot/prediction diverged: "+key+" tick "+std::to_string(tick));
            host.update(now);guest.update(now);deliver(host,guest,toGuest);deliver(guest,host,toHost);deliver(host,guest,toGuest);
        }
        check(authoritative.missionCompleted&&lp::campaignState(authoritative)==expected.at("world"),"Host simulation differs from its accepted co-op input tape: "+key);
        auto sequence=guest.submitInput({0,0,0,0,lp::Confirm},false);deliver(guest,host,toHost);auto confirmation=host.consumeInput(now);
        check(confirmation.sequence==sequence,"Guest result acknowledgement was lost");authoritative.tick(world,{},confirmation.input);host.publish(authoritative);deliver(host,guest,toGuest);
        auto final=guest.takeSnapshot();check(final.has_value(),"Guest result continuation snapshot missing");prediction.reconcile(replica,world,*final);
        check(replica.phase==lp::CampaignPhase::Menu&&lp::campaignState(replica)==lp::campaignState(authoritative),"Native guest result acknowledgement softlocked: "+key);
        reports.push_back({{"mission",key},{"ticks",tape.size()},{"complete",true},{"fullStateEveryTick",true},{"guestResultContinued",true},{"framedMessages",messages},{"maximumFrameBytes",maximumFrame}});
        std::cout<<key<<" co-op framed input, 30-Hz full-world snapshots, prediction and guest result continuation passed ("<<tape.size()<<" inputs)"<<std::endl;
    }
    lp::writeJson(output/"verification.json",{{"executableSha256",engine},{"assetManifestSha256",lp::sha256(lp::readBinary(assets/"manifest.json"))},{"gameplaySha256",fingerprint},
        {"completedRoutes",36},{"totalRoutes",36},{"reports",reports},{"forcedStateEdits",false},{"binaryFramingTest",true},{"actualSockets",false},{"internetTest",false}});
    return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
