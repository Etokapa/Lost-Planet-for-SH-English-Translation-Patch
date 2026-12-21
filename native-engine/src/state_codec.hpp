#pragma once
#include "campaign.hpp"
#include <span>
namespace lp {
// Network/checkpoint schema, independent of phone frames and save scratchpads.
inline constexpr std::uint32_t nativeStateVersion=86;
Json campaignState(const Campaign& game);
void restoreCampaignState(Campaign& game,const Json& state);
std::vector<unsigned char> encodeCampaignState(const Campaign& game);
void decodeCampaignState(Campaign& game,std::span<const unsigned char> payload);
Json decodeBoundedCbor(std::span<const unsigned char> payload);
std::string gameplayFingerprint(const std::filesystem::path& root,const Json& manifest);
std::string sha256(std::span<const unsigned char> bytes);
}
