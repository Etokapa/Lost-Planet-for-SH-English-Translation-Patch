#pragma once
#include "state_codec.hpp"
#include <optional>
namespace lp {
inline constexpr std::uint32_t nativeProtocolVersion=1;
inline constexpr size_t maxNativeFrame=1024*1024,maxNativeCheckpoint=16*1024*1024;
// A maximum checkpoint also needs space for its bounded chunk envelopes.
inline constexpr size_t maxNativeQueuedBytes=maxNativeCheckpoint+64*1024;
enum class MessageType:unsigned char {Input=2,Snapshot=3,Event=4,Checkpoint=5,Ping=7,Pong=8,Disconnect=9,Start=10,Ready=11,Selector=12,Hello=64};
struct NativeMessage {MessageType type;Json body;double received{};size_t wireBytes{};};
std::vector<unsigned char> encodeMessage(const NativeMessage& message);
class NativeFramer {
    std::vector<unsigned char> buffer_;double started_{};
public:
    std::vector<NativeMessage> feed(std::span<const unsigned char> bytes,double now);
    void checkTimeout(double now)const;
};
struct NativeHello {std::uint32_t version{nativeProtocolVersion};std::string engine,assets,mode,playerId;int role{};};
Json encodeHello(const NativeHello& hello);
NativeHello decodeHello(const Json& body);
void compatibleHello(const NativeHello& local,const NativeHello& peer);
Json encodeInput(std::uint64_t sequence,const CampaignInput& input,bool typeB);
struct RemoteInput {std::uint64_t sequence{};CampaignInput input;bool typeB{};};
RemoteInput decodeInput(const Json& body);
std::vector<NativeMessage> checkpointMessages(std::uint64_t id,std::span<const unsigned char> bytes);
class CheckpointAssembler {
    std::uint64_t id_{},completed_{};size_t total_{};std::string hash_;double started_{};std::vector<unsigned char> buffer_;
public:
    std::optional<std::vector<unsigned char>> append(const Json& body,double now);
    void checkTimeout(double now)const;
};
}
