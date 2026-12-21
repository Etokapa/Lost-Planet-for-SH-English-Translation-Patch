#include "locale.hpp"
#include <fstream>
#include <iostream>
#include <regex>
#include <set>
int main(int argc,char** argv){try{
    if(argc!=4)throw std::runtime_error("compile_ui <native-engine root> <locale> <output assets>");
    std::filesystem::path engine=argv[1],output=argv[3];std::string locale=argv[2];std::set<std::string> messages;
    std::regex pattern(R"PO(lp::(?:tr|uiFormat)\(\s*("(?:\\.|[^"\\])*")\s*[,\)])PO");
    for(const auto& entry:std::filesystem::directory_iterator(engine/"src"))if(entry.path().extension()==".cpp"||entry.path().extension()==".hpp"){
        std::ifstream file(entry.path());std::string contents((std::istreambuf_iterator<char>(file)),{});
        for(std::sregex_iterator it(contents.begin(),contents.end(),pattern),end;it!=end;++it)messages.insert(lp::Json::parse((*it)[1].str()).get<std::string>());
    }
    auto catalog=engine/"locales"/(locale+".po");auto translated=lp::readUiPo(catalog);lp::Json active=lp::Json::object();
    for(auto it=translated.begin();it!=translated.end();++it)if(messages.contains(it.key()))active[it.key()]=it.value();
    lp::writeJson(output/"native-ui.json",{{"schema",1},{"locale",locale},{"messages",active}});
    auto gameCatalog=engine.parent_path()/"Localization"/(locale+".po");
    auto gameMessages=std::filesystem::is_regular_file(gameCatalog)?lp::readGamePo(gameCatalog):lp::Json::object();
    auto nativeOnly=engine/"locales"/("game-"+locale+".po");
    if(std::filesystem::is_regular_file(nativeOnly)){auto overrides=lp::readGamePo(nativeOnly);for(auto it=overrides.begin();it!=overrides.end();++it)gameMessages[it.key()]=it.value();}
    lp::writeJson(output/"native-game-translations.json",{{"schema",1},{"locale",locale},{"messages",gameMessages}});
    std::filesystem::create_directories(engine/"build");std::ofstream pot(engine/"build/native-ui.pot");
    pot<<"msgid \"\"\nmsgstr \"\"\n\"Content-Type: text/plain; charset=UTF-8\\n\"\n\n";
    for(const auto& source:messages)pot<<"msgctxt \"native-ui\"\nmsgid "<<lp::Json(source).dump(-1,' ',false)<<"\nmsgstr \"\"\n\n";
    std::cout<<messages.size()<<" native UI messages; "<<active.size()<<" translated; catalog "<<catalog<<'\n';return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
