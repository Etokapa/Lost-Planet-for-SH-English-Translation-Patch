#pragma once
#include "core.hpp"
namespace lp {
struct ProfileImport {bool configuration{},snapshot{},progress{};};
// The retained snapshot is the sole source for imported progression. Neither
// source files nor existing native data are ever replaced by an import.
ProfileImport importLegacyProfile(const std::filesystem::path& legacyRoot,const std::string& profile,const std::filesystem::path& destination);
void ensureProfileIdentity(Config& config,const std::filesystem::path& directory);
}
