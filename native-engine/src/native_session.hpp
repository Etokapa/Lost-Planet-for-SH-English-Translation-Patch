#pragma once
#include "native_protocol.hpp"
#include <deque>
namespace lp {
enum class SessionPhase {Offline,WaitingPeer,Lobby,Loading,Playing,Disconnected};
struct SessionStart {std::uint64_t serial{};int mission{};bool friendlyFire{};};
enum class SelectorPage {Areas,Missions,Briefing};
struct SessionSelector {
    int chapter{},stage{};SelectorPage page{};
    std::array<int,6> ranks{}; // -1: locked, 0: available without a rank
    bool operator==(const SessionSelector&)const=default;
};
struct SessionSnapshot {std::uint64_t serial{},sequence{},acknowledged{};Json state;double received{};};
// Main-thread state machine. Socket I/O is deliberately separate: the same
// protocol can be exercised under deterministic latency without a GPU/process.
class NativeSession {
    NativeHello local_;
    SessionPhase phase_{SessionPhase::Offline};
    bool peer_{};std::string error_,peerId_,recoveryPeer_;
    std::uint64_t serial_{},inputSent_{},inputReceived_{},inputConsumed_{},snapshotSent_{},snapshotReceived_{},checkpointSent_{},pingSent_{};
    int mission_{};bool friendlyFire_{};
    double lastPeer_{},lastPing_{},lastInput_{},rtt_{-1},loadingSince_{};
    std::map<std::uint64_t,double> pings_;
    std::deque<RemoteInput> inputs_;
    RemoteInput held_;
    std::optional<SessionStart> start_;
    std::optional<SessionSelector> selector_;
    std::optional<SessionSnapshot> snapshot_;
    CheckpointAssembler checkpoints_;
    std::vector<NativeMessage> outgoing_;
    std::vector<SoundCue> cues_;std::uint64_t eventsSent_{},eventsReceived_{};
    void send(MessageType type,Json body);
    void snapshot(const Json& body,double now);
    void fail(const std::string& message);
public:
    void begin(const NativeHello& local,double now);
    // Explicit recovery retains identity/mission only. Transport and sequence
    // queues are fresh; the host republishes its paused authoritative world.
    void reconnect(double now);
    bool recoverable()const{return phase_==SessionPhase::Disconnected&&!peerId_.empty()&&serial_!=0;}
    void close(const std::string& reason="Disconnected");
    void receive(const NativeMessage& message,double now);
    void update(double now);
    void startMission(int mission,bool friendlyFire,double now);
    void publishSelector(const SessionSelector& selector);
    const std::optional<SessionSelector>& selector()const{return selector_;}
    std::optional<SessionStart> takeStart();
    void loaded(std::uint64_t serial,double now);
    std::uint64_t submitInput(const CampaignInput& input,bool typeB);
    RemoteInput consumeInput(double now);
    void publish(const Campaign& game,std::span<const SoundCue> cues={});
    std::vector<SoundCue> takeCues();
    std::optional<SessionSnapshot> takeSnapshot();
    std::vector<NativeMessage> drain();
    SessionPhase phase()const{return phase_;}
    bool host()const{return local_.role==1;}
    bool connected()const{return peer_&&phase_!=SessionPhase::Disconnected;}
    bool active()const{return phase_!=SessionPhase::Offline&&phase_!=SessionPhase::Disconnected;}
    bool offline()const{return phase_==SessionPhase::Offline;}
    bool ownsWorld()const{return offline()||(phase_==SessionPhase::Playing&&host());}
    bool canControlResults()const{return offline()||phase_==SessionPhase::Playing;}
    bool canStartMission()const{return offline()||(host()&&(phase_==SessionPhase::Lobby||phase_==SessionPhase::Playing));}
    // Explicitly leaving is different from transport failure/recovery. Callers
    // notify/close the transport and release the retained world before reuse.
    void abandon(){*this=NativeSession{};}
    std::uint64_t serial()const{return serial_;}
    int mission()const{return mission_;}
    double pingMilliseconds()const{return rtt_;}
    const std::string& error()const{return error_;}
};
}
