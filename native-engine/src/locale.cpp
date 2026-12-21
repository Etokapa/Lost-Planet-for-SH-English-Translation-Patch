#include "locale.hpp"
#include <cstdarg>
#include <cstdio>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
namespace lp {
namespace {
std::map<std::string,std::string> translations;
std::map<std::string,std::string> gameTranslations;
bool englishGameText=true;
std::string asciiEllipses(std::string value){
    for(std::string_view glyph:{"\xe2\x80\xa6","\xe2\x8b\xaf"})
        for(size_t at=0;(at=value.find(glyph,at))!=std::string::npos;at+=3)value.replace(at,glyph.size(),"...");
    return value;
}
std::string displayGameText(std::string value){return englishGameText?asciiEllipses(std::move(value)):std::move(value);}
std::string resourceKey(std::string key){bool nested=key.find("!/")!=std::string::npos;size_t at=0;while((at=key.find("!/",at))!=std::string::npos)key.replace(at,2,"/");return nested?key:"top/"+key;}
std::vector<std::string> formats(const std::string& text){
    std::vector<std::string> result;for(size_t i=0;i<text.size();i++)if(text[i]=='%'){
        if(i+1<text.size()&&text[i+1]=='%'){++i;continue;}
        size_t start=i++;while(i<text.size()&&std::string("-+ #0.123456789*").find(text[i])!=std::string::npos)++i;
        std::string type;while(i<text.size()&&std::string("hljztL").find(text[i])!=std::string::npos)type+=text[i++];
        if(i<text.size()&&text[i]=='n')throw std::runtime_error("Unsafe native UI format: "+text);
        if(i>=text.size()||std::string("diuoxXfFeEgGaAcsp").find(text[i])==std::string::npos){result.push_back("%");continue;}
        for(size_t at=start;at<i;at++)if(text[at]=='*')type+='*';type+=text[i];result.push_back(type);
    }return result;
}
std::string unquote(std::string value){
    auto begin=value.find('"'),end=value.find_last_of('"');if(begin==std::string::npos||end<=begin)throw std::runtime_error("Malformed native UI PO string");
    // JSON and gettext use the same escapes needed by native UI messages.
    auto quoted=value.substr(begin,end-begin+1);std::string escaped;constexpr char hex[]="0123456789abcdef";
    // Older catalogs contain literal phone MDT padding NULs. Accept those on
    // input without rewriting the user's catalog; JSON itself requires escapes.
    for(unsigned char c:quoted){if(c<32){escaped+="\\u00";escaped+=hex[c>>4];escaped+=hex[c&15];}else escaped+=static_cast<char>(c);}
    return Json::parse(escaped).get<std::string>();
}
}
void validateUiTranslation(const std::string& source,const std::string& translated){
    if(translated.size()>16384||translated.find('\0')!=std::string::npos)throw std::runtime_error("Invalid native UI translation length");
    if(formats(source)!=formats(translated))throw std::runtime_error("Native UI printf placeholders changed: "+source);
    auto marker=source.find("##");if(marker!=std::string::npos&&source.substr(marker)!=translated.substr(translated.find("##")==std::string::npos?translated.size():translated.find("##")))throw std::runtime_error("Native UI widget ID changed: "+source);
}
static Json readPo(const std::filesystem::path& path,bool nativeUi){
    std::ifstream file(path,std::ios::binary);if(!file)throw std::runtime_error("Cannot read native UI catalog: "+path.string());
    Json catalog=Json::object();std::string line,source,translated,context,field;bool fuzzy=false,have=false;int row=0;
    auto finish=[&]{if(have&&(!source.empty()||(!nativeUi&&!context.empty()))&&!fuzzy&&!translated.empty()){
        if(nativeUi&&context!="native-ui")throw std::runtime_error("Native UI PO entry needs msgctxt native-ui");
        if(!nativeUi){auto padding=translated.find('\0');if(padding!=std::string::npos)translated.erase(padding);}
        if(nativeUi)validateUiTranslation(source,translated);
        if(context.empty()||translated.size()>65536||translated.find('\0')!=std::string::npos)throw std::runtime_error("Invalid game text translation");
        auto key=nativeUi?source:context;if(!nativeUi&&key.starts_with("txt:/"))key.insert(4,"top");if(catalog.contains(key)&&catalog[key]!=translated)throw std::runtime_error("Duplicate conflicting catalog entry");catalog[key]=translated;
    }source.clear();translated.clear();context.clear();field.clear();fuzzy=have=false;};
    while(std::getline(file,line)){++row;if(row==1&&line.starts_with("\xef\xbb\xbf"))line.erase(0,3);if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.empty()){finish();continue;}if(line.starts_with("#, ")&&line.find("fuzzy")!=std::string::npos){fuzzy=true;continue;}if(line[0]=='#')continue;
        if(line.starts_with("msgctxt ")){if(have)finish();context=unquote(line);field="context";}
        else if(line.starts_with("msgid ")){if(have)finish();source=unquote(line);have=true;field="source";}
        else if(line.starts_with("msgstr ")){translated=unquote(line);field="translation";}
        else if(line.starts_with("\"")){auto part=unquote(line);if(field=="source")source+=part;else if(field=="translation")translated+=part;else if(field=="context")context+=part;else throw std::runtime_error("Orphan PO continuation");}
        else throw std::runtime_error("Unsupported native UI PO syntax at line "+std::to_string(row));
    }finish();return catalog;
}
Json readUiPo(const std::filesystem::path& path){return readPo(path,true);}
Json readGamePo(const std::filesystem::path& path){return readPo(path,false);}
void loadUiLocale(const std::filesystem::path& path){
    translations.clear();if(!std::filesystem::exists(path))return;auto document=readJson(path);
    if(document.at("schema")!=1||!document.at("messages").is_object())throw std::runtime_error("Invalid native UI locale bundle");
    const bool english=document.value("locale",std::string("en-US")).starts_with("en");
    for(auto it=document["messages"].begin();it!=document["messages"].end();++it){auto value=it.value().get<std::string>();validateUiTranslation(it.key(),value);translations.emplace(it.key(),english?asciiEllipses(std::move(value)):std::move(value));}
}
const char* tr(const char* source){auto found=translations.find(source);return found==translations.end()?source:found->second.c_str();}
std::string uiFormat(const char* source,...){
    const char* format=tr(source);va_list arguments,copy;va_start(arguments,source);va_copy(copy,arguments);
    int length=std::vsnprintf(nullptr,0,format,copy);va_end(copy);
    if(length<0||length>65536){va_end(arguments);throw std::runtime_error("Native formatted text exceeds its limit");}
    std::string result(static_cast<size_t>(length)+1,'\0');std::vsnprintf(result.data(),result.size(),format,arguments);va_end(arguments);result.resize(length);return result;
}
std::string uiLocaleText(){std::string result;for(const auto& [source,translated]:translations){(void)source;result+=translated;result+='\n';}return result;}
void loadGameLocale(const std::filesystem::path& path){
    gameTranslations.clear();englishGameText=true;if(!std::filesystem::exists(path))return;auto document=readJson(path);if(document.at("schema")!=1||!document.at("messages").is_object())throw std::runtime_error("Invalid native game text bundle");
    englishGameText=document.value("locale",std::string("en-US")).starts_with("en");
    for(auto it=document["messages"].begin();it!=document["messages"].end();++it){auto value=it.value().get<std::string>();if(value.size()>65536||value.find('\0')!=std::string::npos)throw std::runtime_error("Invalid native game text");auto key=it.key();if(key.starts_with("txt:/"))key.insert(4,"top");gameTranslations.insert_or_assign(key,displayGameText(std::move(value)));}
}
std::string gameLocaleText(){std::string result;for(const auto& [key,value]:gameTranslations){(void)key;result+=value;result+='\n';}return result;}
std::vector<std::string> gameTextRecords(const std::string& resource,const std::string& original){
    std::vector<std::string> records;std::istringstream stream(original);std::string line;size_t row=0;
    while(std::getline(stream,line)){++row;if(!line.empty()&&line.back()=='\r')line.pop_back();auto found=gameTranslations.find("txt:"+resourceKey(resource)+":line:"+std::to_string(row));records.push_back(found==gameTranslations.end()?displayGameText(std::move(line)):found->second);}return records;
}
std::string gameEventText(const std::string& resource,int number,size_t ordinal,const std::string& original){
    auto found=gameTranslations.find("mdt:"+resourceKey(resource)+":event:"+std::to_string(number)+":"+std::to_string(ordinal));return found==gameTranslations.end()?displayGameText(original):found->second;
}
std::string gameRcText(const std::string& resource,const std::string& kind,size_t ordinal,const std::string& original){
    auto found=gameTranslations.find("rc:"+resourceKey(resource)+":"+kind+":"+std::to_string(ordinal));return found==gameTranslations.end()?displayGameText(original):found->second;
}
}
