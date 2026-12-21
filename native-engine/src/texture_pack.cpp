#include "texture_pack.hpp"
#include "mission.hpp"
#include <algorithm>
#include <cctype>
#define NOMINMAX
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
namespace lp {
namespace {
void checked(HRESULT result,const char* message){if(FAILED(result))throw std::runtime_error(message);}
void validate(int width,int height,int limit){if(width<=0||height<=0||width>limit||height>limit||static_cast<std::uint64_t>(width)*height>67108864)throw std::runtime_error("Invalid/oversized texture dimensions");}
std::string lower(std::string text){for(char& c:text)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return text;}
std::string stem(std::string text){auto dot=text.find_last_of('.');if(dot!=std::string::npos)text.resize(dot);return lower(text);}
std::filesystem::path safeSource(const std::filesystem::path& directory,const std::string& source){
    std::filesystem::path relative(std::u8string(source.begin(),source.end()));if(relative.empty()||relative.is_absolute()||relative.has_root_name())throw std::runtime_error("Texture source must be relative");
    auto root=std::filesystem::weakly_canonical(directory),file=std::filesystem::weakly_canonical(directory/relative);
    auto inside=file.lexically_relative(root);if(inside.empty()||inside.is_absolute())throw std::runtime_error("Texture source escapes pack");
    for(const auto& part:inside)if(part=="..")throw std::runtime_error("Texture source escapes pack");
    if(!std::filesystem::is_regular_file(file)||std::filesystem::file_size(file)>268435456)throw std::runtime_error("Missing/oversized texture source");return file;
}
Json manifest(const std::filesystem::path& path){
    if(std::filesystem::file_size(path)>1048576)throw std::runtime_error("Texture manifest too large");
    auto bytes=readBinary(path);if(bytes.size()>1048576)throw std::runtime_error("Texture manifest too large");
    std::string text(bytes.begin(),bytes.end());
    // Match the existing editor workflow: comments and trailing commas allowed.
    bool quoted=false,escaped=false,lineComment=false,blockComment=false;
    for(size_t i=0;i<text.size();i++){char c=text[i];
        if(lineComment){if(c=='\n')lineComment=false;else text[i]=' ';continue;}
        if(blockComment){if(c=='*'&&i+1<text.size()&&text[i+1]=='/'){text[i]=' ';text[i+1]=' ';++i;blockComment=false;}else if(c!='\n')text[i]=' ';continue;}
        if(quoted){if(escaped)escaped=false;else if(c=='\\')escaped=true;else if(c=='"')quoted=false;continue;}
        if(c=='"'){quoted=true;continue;}
        if(c=='/'&&i+1<text.size()&&(text[i+1]=='/'||text[i+1]=='*')){lineComment=text[i+1]=='/';blockComment=!lineComment;text[i]=' ';text[i+1]=' ';++i;}
    }
    quoted=escaped=false;
    for(size_t i=0;i<text.size();i++){char c=text[i];if(quoted){if(escaped)escaped=false;else if(c=='\\')escaped=true;else if(c=='"')quoted=false;continue;}if(c=='"'){quoted=true;continue;}
        if(c==','){size_t next=i+1;while(next<text.size()&&std::isspace(static_cast<unsigned char>(text[next])))++next;if(next<text.size()&&(text[next]==']'||text[next]=='}'))text[i]=' ';}}
    return Json::parse(text);
}
}
TextureImage decodeTextureImage(const std::filesystem::path& file,int limit){
    auto extension=lower(file.extension().string());
    if(extension!=".png"&&extension!=".bmp"&&extension!=".gif"&&extension!=".jpg"&&extension!=".jpeg"&&extension!=".tif"&&extension!=".tiff")throw std::runtime_error("Unsupported texture format");
    HRESULT initialized=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    struct Apartment {HRESULT result;~Apartment(){if(SUCCEEDED(result))CoUninitialize();}} apartment{initialized};
    if(FAILED(initialized)&&initialized!=RPC_E_CHANGED_MODE)checked(initialized,"Image decoder initialization failed");
    ComPtr<IWICImagingFactory> factory;checked(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(factory.GetAddressOf())),"Image factory unavailable");
    ComPtr<IWICBitmapDecoder> decoder;checked(factory->CreateDecoderFromFilename(file.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder),"Corrupt/unsupported image");
    ComPtr<IWICBitmapFrameDecode> frame;checked(decoder->GetFrame(0,&frame),"Missing image frame");
    UINT width,height;checked(frame->GetSize(&width,&height),"Missing image dimensions");
    if(width>INT_MAX||height>INT_MAX)throw std::runtime_error("Oversized image");validate(static_cast<int>(width),static_cast<int>(height),limit);
    ComPtr<IWICFormatConverter> converter;checked(factory->CreateFormatConverter(&converter),"Image converter unavailable");
    checked(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom),"Image RGBA conversion failed");
    TextureImage image{static_cast<int>(width),static_cast<int>(height)};image.pixels.resize(static_cast<size_t>(width)*height*4);
    checked(converter->CopyPixels(nullptr,width*4,static_cast<UINT>(image.pixels.size()),image.pixels.data()),"Image pixels invalid");return image;
}
TextureImage readTextureImage(const std::filesystem::path& root,const Json& entry,int limit){
    TextureImage image{entry.at("width"),entry.at("height")};validate(image.width,image.height,limit);auto path=root/entry.at("file").get<std::string>();
    if(std::filesystem::file_size(path)!=static_cast<size_t>(image.width)*image.height*4)throw std::runtime_error("Invalid RGBA asset size");image.pixels=readBinary(path);
    if(image.pixels.size()!=static_cast<size_t>(image.width)*image.height*4)throw std::runtime_error("Invalid RGBA asset size");return image;
}
void transferTransparency(const TextureImage& original,TextureImage& replacement){
    // A replacement carrying its own alpha is authoritative, as in the Java build.
    for(size_t i=3;i<replacement.pixels.size();i+=4)if(replacement.pixels[i]!=255)return;
    for(int y=0;y<replacement.height;y++)for(int x=0;x<replacement.width;x++){
        int ox=static_cast<int>(static_cast<long long>(x)*original.width/replacement.width),oy=static_cast<int>(static_cast<long long>(y)*original.height/replacement.height);
        if(original.pixels[(static_cast<size_t>(oy)*original.width+ox)*4+3]==0)replacement.pixels[(static_cast<size_t>(y)*replacement.width+x)*4+3]=0;
    }
}
void TexturePacks::discover(const std::vector<std::filesystem::path>& roots,std::ostream& log){
    packs_.clear();overrides_.clear();log_=&log;
    for(const auto& root:roots){if(!std::filesystem::is_directory(root))continue;std::vector<std::filesystem::path> directories;
        for(const auto& file:std::filesystem::directory_iterator(root))if(file.is_directory())directories.push_back(file.path());std::sort(directories.begin(),directories.end());
        for(const auto& directory:directories){auto path=directory/"manifest.json";if(!std::filesystem::is_regular_file(path))continue;
            try{auto source=manifest(path);auto id=source.at("id").get<std::string>();
                if(id.empty()||id.size()>64||!std::all_of(id.begin(),id.end(),[](unsigned char c){return std::isalnum(c)||c=='-'||c=='_';}))throw std::runtime_error("Invalid pack ID");
                auto replacements=source.value("replacements",Json::array());if(!replacements.is_array()||replacements.size()>4096)throw std::runtime_error("Invalid replacement table");
                auto previous=std::find_if(packs_.begin(),packs_.end(),[&](const TexturePack& p){return p.id==id;});if(previous!=packs_.end())packs_.erase(previous);
                packs_.push_back({id,source.value("name",id),directory,replacements});
            }catch(const std::exception& error){log<<"Texture pack rejected: "<<directory.filename().string()<<": "<<error.what()<<'\n';}}
    }
}
void TexturePacks::select(const std::vector<std::string>& enabled,const Json& textures){
    overrides_.clear();for(const auto& id:enabled){auto pack=std::find_if(packs_.begin(),packs_.end(),[&](const TexturePack& p){return p.id==id;});
        if(pack==packs_.end()){if(log_)*log_<<"Texture pack missing: "<<id<<'\n';continue;}
        for(const auto& entry:pack->replacements)try{auto target=lower(entry.at("target").get<std::string>());std::string resolved;int matches=0;
            for(const auto& texture:textures){auto key=lower(texture.at("key").get<std::string>());if(key==target){resolved=key;matches=1;break;}}
            if(!matches)for(const auto& texture:textures){auto key=lower(texture.at("key").get<std::string>());if(stem(key)==stem(target)){resolved=key;++matches;}}
            if(matches!=1){if(log_)*log_<<"Missing/ambiguous texture target: "<<target<<'\n';continue;}
            overrides_[resolved].push_back({pack->directory,entry});}catch(const std::exception&){if(log_)*log_<<"Invalid replacement record in pack "<<id<<'\n';}}
}
TextureImage TexturePacks::image(const std::filesystem::path& root,const Json& entry,int limit)const{
    auto original=readTextureImage(root,entry,limit);auto key=lower(entry.at("key").get<std::string>());auto found=overrides_.find(key);
    if(found==overrides_.end())return original;
    // Later enabled packs win. Invalid entries fall through to earlier packs,
    // then to the original, without modifying dimensions used by mesh UVs.
    for(auto it=found->second.rbegin();it!=found->second.rend();++it)try{
        auto expected=lower(it->second.value("originalSha256",std::string{}));if(!expected.empty()&&expected!=lower(entry.value("originalSha256",std::string{})))throw std::runtime_error("Original hash mismatch");
        auto file=safeSource(it->first,it->second.at("source"));auto replacement=decodeTextureImage(file,limit);transferTransparency(original,replacement);
        if(log_)*log_<<"Texture replacement: "<<key<<" logical="<<entry.at("logicalWidth")<<'x'<<entry.at("logicalHeight")<<" storage="<<replacement.width<<'x'<<replacement.height<<'\n';return replacement;
    }catch(const std::exception& error){if(log_)*log_<<"Texture replacement skipped: "<<key<<": "<<error.what()<<'\n';}
    return original;
}
}
