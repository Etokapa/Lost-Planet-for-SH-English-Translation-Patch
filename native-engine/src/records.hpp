#pragma once
#include "state_codec.hpp"
namespace lp {
inline std::filesystem::path nativeCheckpointPath(const std::filesystem::path& profile){return profile/"checkpoints"/("coop-state-"+std::to_string(nativeStateVersion)+".cbor");}
struct NativeCheckpoint {int mission{};Json state;};
void saveNativeCheckpoint(const std::filesystem::path& path,const Campaign& game,int mission,const std::string& engine,const std::string& assets);
NativeCheckpoint loadNativeCheckpoint(const std::filesystem::path& path,const std::string& engine,const std::string& assets);
Json loadMatchHistory(const std::filesystem::path& path);
void recordMatch(const std::filesystem::path& path,const Campaign& game,int localActor,const std::string& eventId,const std::string& engine,const std::string& assets,double peerRtt,bool splitScreen=false);
}
