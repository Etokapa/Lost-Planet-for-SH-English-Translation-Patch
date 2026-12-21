#include "native_session.hpp"
#include "campaign_data.hpp"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>
namespace lp {
namespace {
std::uint64_t number(const Json& value){
    if(!value.is_number_unsigned()&&(!value.is_number_integer()||value.get<std::int64_t>()<0))throw std::runtime_error("Invalid session sequence");
    return value.get<std::uint64_t>();
}
void array(const Json& value,size_t size){if(!value.is_array()||value.size()!=size)throw std::runtime_error("Malformed session message");}
}
void NativeSession::send(MessageType type,Json body){
    if(outgoing_.size()>=256)throw std::runtime_error("Native session send queue exceeded");outgoing_.push_back({type,std::move(body)});
}
void NativeSession::fail(const std::string& message){phase_=SessionPhase::Disconnected;peer_=false;error_=message;inputs_.clear();held_={};snapshot_.reset();start_.reset();pings_.clear();outgoing_.clear();cues_.clear();checkpoints_=CheckpointAssembler{};}
void NativeSession::begin(const NativeHello& local,double now){
    *this=NativeSession{};local_=decodeHello(encodeHello(local));phase_=SessionPhase::WaitingPeer;lastPeer_=lastPing_=now;
    send(MessageType::Hello,encodeHello(local_));
}
void NativeSession::reconnect(double now){
    if(!recoverable())throw std::runtime_error("No retained match is available to reconnect");
    auto identity=local_;auto partner=peerId_;auto serial=serial_;auto mission=mission_;auto friendlyFire=friendlyFire_;
    begin(identity,now);peerId_=recoveryPeer_=std::move(partner);serial_=serial;mission_=mission;friendlyFire_=friendlyFire;
}
void NativeSession::close(const std::string& reason){bool notify=active();fail(reason);if(notify)send(MessageType::Disconnect,Json{{"reason","Peer left the session"}});}
void NativeSession::receive(const NativeMessage& message,double now){
    if(!active())return;
    try{
        if(message.type==MessageType::Hello){
            if(peer_)throw std::runtime_error("Repeated native handshake");auto remote=decodeHello(message.body);compatibleHello(local_,remote);
            if(remote.playerId==local_.playerId)throw std::runtime_error("Player profiles must have independent IDs");
            if(!recoveryPeer_.empty()&&remote.playerId!=recoveryPeer_)throw std::runtime_error("Reconnect requires the original partner profile");
            peerId_=remote.playerId;
            peer_=true;lastPeer_=now;phase_=SessionPhase::Lobby;return;
        }
        if(!peer_)throw std::runtime_error("Message before native handshake");
        lastPeer_=now;
        switch(message.type){
        case MessageType::Ping:{auto id=number(message.body);if(!id)throw std::runtime_error("Invalid ping");send(MessageType::Pong,id);break;}
        case MessageType::Pong:{auto id=number(message.body);auto found=pings_.find(id);if(found!=pings_.end()){
            auto measured=std::clamp((now-found->second)*1000.,0.,15000.);rtt_=rtt_<0?measured:rtt_*.8+measured*.2;pings_.erase(pings_.begin(),std::next(found));}break;}
        case MessageType::Disconnect:fail("The other player disconnected");break;
        case MessageType::Start:{
            if(host())throw std::runtime_error("Only host may start a mission");array(message.body,3);
            auto serial=number(message.body[0]);auto mission=number(message.body[1]);if(!serial||serial<=serial_||mission<1||mission>37||(local_.mode=="coop"&&mission==37)||(local_.mode=="versus"&&mission!=37)||!message.body[2].is_boolean())throw std::runtime_error("Invalid/stale mission start");
            serial_=serial;mission_=static_cast<int>(mission);friendlyFire_=message.body[2];phase_=SessionPhase::Loading;loadingSince_=now;
            inputSent_=inputReceived_=inputConsumed_=snapshotReceived_=eventsSent_=eventsReceived_=0;cues_.clear();inputs_.clear();held_={};snapshot_.reset();
            selector_.reset();start_=SessionStart{serial_,mission_,friendlyFire_};break;
        }
        case MessageType::Selector:{
            if(host()||local_.mode!="coop"||(phase_!=SessionPhase::Lobby&&phase_!=SessionPhase::Playing))
                throw std::runtime_error("Unexpected campaign selector update");
            array(message.body,4);
            const auto chapter=number(message.body[0]),stage=number(message.body[1]);
            const auto page=number(message.body[2]);
            if(chapter<1||chapter>chapterMissionCounts.size()||stage<1||stage>chapterMissionCounts[chapter-1]||page>static_cast<unsigned>(SelectorPage::Briefing))
                throw std::runtime_error("Invalid campaign selector location");
            SessionSelector selected{static_cast<int>(chapter),static_cast<int>(stage),static_cast<SelectorPage>(page)};
            array(message.body[3],selected.ranks.size());
            for(size_t i=0;i<selected.ranks.size();++i){
                const auto& rank=message.body[3][i];
                if(!rank.is_number_integer()||rank.get<double>()< -1||rank.get<double>()>4)
                    throw std::runtime_error("Invalid campaign selector rank");
                selected.ranks[i]=rank.get<int>();
            }
            selector_=selected;break;
        }
        case MessageType::Ready:
            if(!host()||phase_!=SessionPhase::Loading||number(message.body)!=serial_)throw std::runtime_error("Unexpected mission-ready acknowledgement");
            phase_=SessionPhase::Playing;break;
        case MessageType::Input:{
            if(!host())throw std::runtime_error("Host input message is not accepted by guest");array(message.body,2);
            auto serial=number(message.body[0]);if(serial<serial_)break;if(serial!=serial_||phase_!=SessionPhase::Playing)throw std::runtime_error("Input outside active mission");
            auto frame=decodeInput(message.body[1]);if(frame.sequence<=inputReceived_)break;
            if(frame.sequence!=inputReceived_+1||inputs_.size()>=240)throw std::runtime_error("Missing input sequence or guest input backlog");
            inputReceived_=frame.sequence;inputs_.push_back(frame);lastInput_=now;break;
        }
        case MessageType::Snapshot:
            if(host())throw std::runtime_error("Guest is not authoritative");snapshot(message.body,now);break;
        case MessageType::Event:{
            if(host())throw std::runtime_error("Guest is not authoritative for world events");array(message.body,3);auto serial=number(message.body[0]),sequence=number(message.body[1]);
            if(serial<serial_)break;if(serial!=serial_||phase_!=SessionPhase::Playing)throw std::runtime_error("Event outside active mission");
            if(sequence<=eventsReceived_)break;if(sequence!=eventsReceived_+1||!message.body[2].is_array()||message.body[2].size()>128||cues_.size()+message.body[2].size()>1024)throw std::runtime_error("Invalid world event sequence/limit");
            for(const auto& value:message.body[2]){array(value,3);auto kind=number(value[0]),weapon=number(value[1]);int actor=value[2].get<int>();
                if(kind>static_cast<unsigned>(Cue::SourceEffect)||weapon>(kind==static_cast<unsigned>(Cue::SourceEffect)?24u:4u)||actor< -1||actor>1)throw std::runtime_error("Invalid sound event");cues_.emplace_back(static_cast<Cue>(kind),static_cast<int>(weapon),actor);}
            eventsReceived_=sequence;break;
        }
        case MessageType::Checkpoint:
            if(host())throw std::runtime_error("Guest checkpoint is not authoritative");
            if(auto bytes=checkpoints_.append(message.body,now))snapshot(decodeBoundedCbor(*bytes),now);break;
        default:throw std::runtime_error("Unexpected native session message");
        }
    }catch(const std::exception& error){fail(error.what());}
}
void NativeSession::update(double now){
    if(!active())return;
    try{
        checkpoints_.checkTimeout(now);
        if(peer_&&now-lastPeer_>15){fail("Peer timed out; mission state has been retained");return;}
        if(phase_==SessionPhase::Loading&&now-loadingSince_>30){fail("Partner did not finish loading the mission");return;}
        // Keep the server socket alive even while the host waits for Player2.
        // The relay discards these pings until there is an actual peer.
        if(now-lastPing_>=1){lastPing_=now;if(pings_.size()>=16)pings_.erase(pings_.begin());pings_[++pingSent_]=now;send(MessageType::Ping,pingSent_);}
    }catch(const std::exception& error){fail(error.what());}
}
void NativeSession::startMission(int mission,bool friendlyFire,double now){
    if(!host()||!connected()||(phase_!=SessionPhase::Lobby&&phase_!=SessionPhase::Playing)||mission<1||mission>37||(local_.mode=="coop"&&mission==37)||(local_.mode=="versus"&&mission!=37))throw std::runtime_error("Cannot start native mission in this session state");
    ++serial_;mission_=mission;friendlyFire_=friendlyFire;inputSent_=inputReceived_=inputConsumed_=snapshotSent_=snapshotReceived_=eventsSent_=eventsReceived_=0;cues_.clear();
    inputs_.clear();held_={};snapshot_.reset();phase_=SessionPhase::Loading;loadingSince_=now;
    start_=SessionStart{serial_,mission_,friendlyFire_};
    send(MessageType::Start,Json::array({serial_,mission_,friendlyFire_}));
}
void NativeSession::publishSelector(const SessionSelector& selected){
    if(host()&&local_.mode=="coop"&&(phase_==SessionPhase::Lobby||phase_==SessionPhase::Playing))
        send(MessageType::Selector,Json::array({selected.chapter,selected.stage,static_cast<int>(selected.page),selected.ranks}));
}
std::optional<SessionStart> NativeSession::takeStart(){return std::exchange(start_,{});}
void NativeSession::loaded(std::uint64_t serial,double now){
    if((phase_!=SessionPhase::Loading&&!(host()&&phase_==SessionPhase::Playing))||serial!=serial_)throw std::runtime_error("Loaded mission does not match session");
    loadingSince_=now;if(!host()){send(MessageType::Ready,serial_);phase_=SessionPhase::Playing;}
}
std::uint64_t NativeSession::submitInput(const CampaignInput& input,bool typeB){
    if(host()||phase_!=SessionPhase::Playing)return 0;auto body=encodeInput(++inputSent_,input,typeB);(void)decodeInput(body);
    send(MessageType::Input,Json::array({serial_,std::move(body)}));
    return inputSent_;
}
RemoteInput NativeSession::consumeInput(double now){
    if(!host()||phase_!=SessionPhase::Playing)return {};
    if(!inputs_.empty()){held_=inputs_.front();inputs_.pop_front();inputConsumed_=held_.sequence;auto result=held_;held_.input.pressed=0;return result;}
    // Short presses execute exactly once. A stalled/disconnected controller must
    // not leave shooting/movement held indefinitely on the authoritative host.
    if(now-lastInput_>.25)held_.input={};return held_;
}
void NativeSession::publish(const Campaign& game,std::span<const SoundCue> cues){
    if(!host()||phase_!=SessionPhase::Playing)return;
    if(!game.coop||game.missionKey.empty())throw std::runtime_error("Native co-op snapshot requires shared two-player world");
    if(!cues.empty()){if(cues.size()>128)throw std::runtime_error("Too many world audio events in one tick");Json records=Json::array();for(const auto& cue:cues)records.push_back(Json::array({static_cast<int>(cue.kind),cue.weapon,cue.actor}));
        send(MessageType::Event,Json::array({serial_,++eventsSent_,std::move(records)}));}
    Json body=Json::array({serial_,++snapshotSent_,inputConsumed_,campaignState(game)});
    auto size=Json::to_cbor(body).size()+1;
    if(size<=maxNativeFrame)send(MessageType::Snapshot,std::move(body));
    else for(auto& message:checkpointMessages(++checkpointSent_,Json::to_cbor(body)))send(message.type,std::move(message.body));
}
void NativeSession::snapshot(const Json& body,double now){
    array(body,4);auto serial=number(body[0]),sequence=number(body[1]),ack=number(body[2]);
    if(serial<serial_)return;if(serial!=serial_||!sequence||ack>inputSent_||phase_!=SessionPhase::Playing)throw std::runtime_error("Invalid authoritative snapshot sequence");
    if(sequence<=snapshotReceived_)return;
    if(!body[3].is_object()||!body[3].value("coop",false))throw std::runtime_error("Expected shared co-op world snapshot");
    if(body[3].at("duel").value("enabled",false)!=(local_.mode=="versus"))throw std::runtime_error("Snapshot game rules do not match session mode");
    snapshotReceived_=sequence;snapshot_=SessionSnapshot{serial,sequence,ack,body[3],now};
}
std::optional<SessionSnapshot> NativeSession::takeSnapshot(){return std::exchange(snapshot_,{});}
std::vector<SoundCue> NativeSession::takeCues(){return std::exchange(cues_,{});}
std::vector<NativeMessage> NativeSession::drain(){return std::exchange(outgoing_,{});}
}
