#include <ft2build.h>
#include FT_FREETYPE_H
#include "mission.hpp"
#include "locale.hpp"
#include <iostream>
#include <stdexcept>
#include <set>
int main(int argc,char** argv){FT_Library library{};FT_Face face{};try{
    if(argc<2||argc>3||FT_Init_FreeType(&library)||FT_New_Face(library,argv[1],0,&face))throw std::runtime_error("Bundled Japanese font could not be loaded");
    if(FT_Select_Charmap(face,FT_ENCODING_UNICODE)||FT_Set_Pixel_Sizes(face,0,17))throw std::runtime_error("Japanese font has no Unicode charmap");
    for(unsigned codepoint:{0x0041u,0x0061u,0x65e5u,0x672cu,0x8a9eu,0x4efbu,0x52d9u,0x5b8cu,0x4e86u,0x30edu,0x30b9u,0x30c8u,0x3042u,0x3002u}){
        auto glyph=FT_Get_Char_Index(face,codepoint);if(!glyph||FT_Load_Glyph(face,glyph,FT_LOAD_DEFAULT)||FT_Render_Glyph(face->glyph,FT_RENDER_MODE_NORMAL)||!face->glyph->bitmap.width)throw std::runtime_error("Missing/unrenderable Japanese/Latin glyph");}
    std::cout<<"Bundled "<<face->family_name<<": actual Japanese/Latin glyphs rasterized at UI size\n";
    if(argc==3){std::filesystem::path root=argv[2];lp::loadGameLocale(root/"native-game-translations.json");std::set<unsigned> characters;
        auto collect=[&](const std::string& text){unsigned code=0;int remaining=0;for(unsigned char byte:text){
            if(byte<128){if(byte>=32&&byte!=127)characters.insert(byte);remaining=0;}
            else if((byte&0xe0)==0xc0){code=byte&31;remaining=1;}else if((byte&0xf0)==0xe0){code=byte&15;remaining=2;}else if((byte&0xf8)==0xf0){code=byte&7;remaining=3;}
            else if(remaining&&(byte&0xc0)==0x80){code=(code<<6)|(byte&63);if(!--remaining&&code>=160&&code!=0xfeff)characters.insert(code);}}};
        auto texts=lp::readJson(root/"texts.json");for(auto it=texts.begin();it!=texts.end();++it)if(it.key().ends_with(".txt"))for(const auto& line:lp::gameTextRecords(it.key(),it.value().get<std::string>()))collect(line);
        auto manifest=lp::readJson(root/"manifest.json");for(const auto& asset:manifest["assets"]){auto key=asset["key"].get<std::string>();if(!key.ends_with(".mdt"))continue;auto mission=lp::Mission::decode(lp::readBinary(root/asset["file"].get<std::string>()));
            for(size_t i=0;i<mission.events.size();i++)collect(lp::gameEventText(key,mission.events[i].number,i,mission.events[i].text));}
        collect(lp::gameLocaleText());for(unsigned codepoint:characters)if(!FT_Get_Char_Index(face,codepoint)){std::cerr<<"Missing game glyph U+"<<std::hex<<codepoint<<std::dec<<'\n';throw std::runtime_error("Bundled font does not cover a used game character");}
        std::cout<<characters.size()<<" unique characters across native TXT/MDT translations have real font glyphs\n";}
    FT_Done_Face(face);FT_Done_FreeType(library);return 0;
}catch(const std::exception& error){if(face)FT_Done_Face(face);if(library)FT_Done_FreeType(library);std::cerr<<error.what()<<'\n';return 1;}}
