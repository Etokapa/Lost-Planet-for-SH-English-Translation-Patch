#pragma once
#include "core.hpp"
namespace lp {
// Native-owned UI only; recovered TXT/MDT/RC/class catalog keys stay unchanged.
Json readUiPo(const std::filesystem::path& path);
Json readGamePo(const std::filesystem::path& path);
void validateUiTranslation(const std::string& source,const std::string& translated);
void loadUiLocale(const std::filesystem::path& path);
const char* tr(const char* source);
std::string uiFormat(const char* source,...);
std::string uiLocaleText();
void loadGameLocale(const std::filesystem::path& path);
std::string gameLocaleText();
std::vector<std::string> gameTextRecords(const std::string& resource,const std::string& original);
std::string gameEventText(const std::string& resource,int number,size_t ordinal,const std::string& original);
std::string gameRcText(const std::string& resource,const std::string& kind,size_t ordinal,const std::string& original);
}
