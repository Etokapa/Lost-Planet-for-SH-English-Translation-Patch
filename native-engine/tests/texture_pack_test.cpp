#include "texture_pack.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void bytes(const std::filesystem::path& file,const std::vector<unsigned char>& data){std::filesystem::create_directories(file.parent_path());std::ofstream stream(file,std::ios::binary);stream.write(reinterpret_cast<const char*>(data.data()),data.size());}
void bmp(const std::filesystem::path& file,int width,int height,unsigned char red){
    int stride=(width*3+3)&~3;std::vector<unsigned char> data(54+stride*height);
    auto le=[&](size_t at,int value){for(int i=0;i<4;i++)data[at+i]=static_cast<unsigned char>(value>>(i*8));};
    data[0]='B';data[1]='M';le(2,static_cast<int>(data.size()));le(10,54);le(14,40);le(18,width);le(22,height);data[26]=1;data[28]=24;
    for(int y=0;y<height;y++)for(int x=0;x<width;x++){auto at=54+y*stride+x*3;data[at]=30;data[at+1]=20;data[at+2]=red;}bytes(file,data);
}
int main(int argc,char** argv){try{
    (void)argc;auto root=std::filesystem::absolute(argv[0]).parent_path()/"test-data/texture-packs";
    bytes(root/"assets/base.rgba",{255,0,255,0,10,20,30,255});
    lp::Json entry={{"key","stage.jar!/snow.bmp"},{"file","base.rgba"},{"width",2},{"height",1},{"logicalWidth",2},{"logicalHeight",1},{"originalSha256","abc"}};
    auto textures=lp::Json::array({entry});
    bmp(root/"packs/a/hd.bmp",4,2,100);bmp(root/"packs/b/hd.bmp",8,4,200);
    lp::writeJson(root/"packs/a/manifest.json",{{"id","HD"},{"name","HD textures"},{"replacements",lp::Json::array({{{"target","stage.jar!/snow.gif"},{"source","hd.bmp"},{"originalSha256","abc"}}})}});
    lp::writeJson(root/"packs/b/manifest.json",{{"id","HD2"},{"replacements",lp::Json::array({{{"target","stage.jar!/snow.bmp"},{"source","hd.bmp"}}})}});
    bytes(root/"packs/c/bad.png",{1,2,3});
    lp::writeJson(root/"packs/c/manifest.json",{{"id","bad"},{"replacements",lp::Json::array({{{"target","stage.jar!/snow.bmp"},{"source","bad.png"}}})}});
    {std::ofstream stream(root/"packs/c/manifest.json");stream<<"{ // hand-edited manifest\n\"id\":\"bad\",\"replacements\":[{\"target\":\"stage.jar!/snow.bmp\",\"source\":\"bad.png\",},],}";}
    std::ostringstream log;lp::TexturePacks packs;packs.discover({root/"packs"},log);check(packs.available().size()==3,"Valid/lenient pack manifests not discovered");
    packs.select({"HD"},textures);auto image=packs.image(root/"assets",entry,4096);
    check(image.width==4&&image.height==2&&image.pixels[0]==100&&image.pixels[3]==0&&image.pixels[7]==0&&image.pixels[11]==255,"HD dimensions, color or proportional transparency mismatch");
    packs.select({"HD","HD2","bad"},textures);image=packs.image(root/"assets",entry,4096);
    check(image.width==8&&image.pixels[0]==200,"Pack ordering or corrupt fallback failed");
    image=packs.image(root/"assets",entry,4);check(image.width==4&&image.pixels[0]==100,"Oversized replacement did not fall through");
    packs.select({"missing","bad"},textures);image=packs.image(root/"assets",entry,4096);check(image.width==2&&image.pixels[0]==255,"Original fallback failed");
    auto altered=entry;altered["originalSha256"]="wrong";packs.select({"HD"},textures);check(packs.image(root/"assets",altered,4096).width==2,"Original hash check ignored");
    lp::writeJson(root/"packs/c/manifest.json",{{"id","bad"},{"replacements",lp::Json::array({{{"target","stage.jar!/snow.bmp"},{"source","../a/hd.bmp"}}})}});
    packs.discover({root/"packs"},log);packs.select({"bad"},textures);check(packs.image(root/"assets",entry,4096).width==2,"Pack traversal escaped its directory");
    auto original=lp::readTextureImage(root/"assets",entry,4096);lp::TextureImage alpha{1,1,{1,2,3,128}};lp::transferTransparency(original,alpha);check(alpha.pixels[3]==128,"Replacement-owned alpha overwritten");
    bool rejected=false;try{lp::decodeTextureImage(root/"packs/a/hd.bmp",0);}catch(const std::exception&){rejected=true;}check(rejected,"Invalid dimensions accepted");
    std::cout<<"HD image decode, logical dimensions, alpha transfer, order, validation, hashes and safe fallback passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
