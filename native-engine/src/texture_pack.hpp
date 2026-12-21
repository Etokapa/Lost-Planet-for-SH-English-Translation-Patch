#pragma once
#include "core.hpp"
#include <ostream>
namespace lp {
struct TextureImage {int width{},height{};std::vector<unsigned char> pixels;};
struct TexturePack {std::string id,name;std::filesystem::path directory;Json replacements;};
TextureImage decodeTextureImage(const std::filesystem::path& file,int limit);
TextureImage readTextureImage(const std::filesystem::path& root,const Json& entry,int limit);
void transferTransparency(const TextureImage& original,TextureImage& replacement);
class TexturePacks {
    std::vector<TexturePack> packs_;
    std::map<std::string,std::vector<std::pair<std::filesystem::path,Json>>> overrides_;
    std::ostream* log_{};
public:
    void discover(const std::vector<std::filesystem::path>& roots,std::ostream& log);
    void select(const std::vector<std::string>& enabled,const Json& textures);
    const std::vector<TexturePack>& available()const{return packs_;}
    TextureImage image(const std::filesystem::path& root,const Json& entry,int limit)const;
};
}
