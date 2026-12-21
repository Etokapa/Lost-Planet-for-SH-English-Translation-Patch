#include "locale.hpp"
#include "campaign_text.hpp"
#include <fstream>
#include <iostream>
int main(int argc,char** argv){try{
    (void)argc;auto root=std::filesystem::absolute(argv[0]).parent_path()/"test-data/locale";std::filesystem::create_directories(root);
    {std::ofstream file(root/"test.po");file<<"msgid \"\"\nmsgstr \"\"\n\"Content-Type: text/plain; charset=UTF-8\\n\"\n\nmsgctxt \"native-ui\"\nmsgid \"Host\"\nmsgstr \"Serveur\"\n\nmsgctxt \"native-ui\"\nmsgid \"Points: %d\"\nmsgstr \"Score: \"\n\"%d\"\n\n#, fuzzy\nmsgctxt \"native-ui\"\nmsgid \"Exit\"\nmsgstr \"Fuzzy\"\n";}
    auto entries=lp::readUiPo(root/"test.po");if(entries.size()!=2||entries["Points: %d"]!="Score: %d")throw std::runtime_error("Multiline/fuzzy native catalog parsing failed");
    lp::writeJson(root/"ui.json",{{"schema",1},{"messages",entries}});lp::loadUiLocale(root/"ui.json");
    if(std::string(lp::tr("Host"))!="Serveur"||std::string(lp::tr("Exit"))!="Exit")throw std::runtime_error("Native translation/fallback failed");
    if(lp::uiFormat("Points: %d",42)!="Score: 42")throw std::runtime_error("Translated HUD format did not preserve its value");
    for(const auto& pair:std::vector<std::pair<std::string,std::string>>{{"%d","%s"},{"%.*f","%f"},{"Name##id","Nom##other"},{"safe","%n"}}){bool rejected=false;try{lp::validateUiTranslation(pair.first,pair.second);}catch(...){rejected=true;}if(!rejected)throw std::runtime_error("Unsafe UI translation accepted");}
    lp::validateUiTranslation("%.0f ms","%.1f ms");lp::loadUiLocale(root/"missing.json");if(std::string(lp::tr("Host"))!="Host")throw std::runtime_error("Missing locale did not restore English");
    lp::validateUiTranslation("Strength (%)","Force (%)");
    auto unicode=lp::Json::parse("\"\\u65e5\\u672c\\u8a9e \\ud83d\\ude80\"").get<std::string>();
    {std::ofstream file(root/"game.po",std::ios::binary);file<<"msgctxt \"mdt:mission.jar/mis_1_1.mdt:event:42:0\"\nmsgid \"Original event\"\nmsgstr "<<lp::Json(unicode).dump()<<"\n\nmsgctxt \"txt:lp_mission.jar/lp_mission_1.txt:line:2\"\nmsgid \"B\"\nmsgstr "<<lp::Json(unicode+"\nsecond visual line").dump()<<"\n\nmsgctxt \"txt:lp_mission.jar/lp_mission_1.txt:line:1\"\nmsgid \"Original source\"\nmsgstr \"\"\n";}
    {std::ofstream file(root/"game.po",std::ios::app);file<<"\nmsgctxt \"txt:top/lp_area.txt:line:1\"\nmsgid \"\"\nmsgstr \"Added English line\"\n";}
    auto game=lp::readGamePo(root/"game.po");game["rc:RC_FILES.jar/m1.rc:LTEXT:0"]=unicode;
    lp::writeJson(root/"game.json",{{"schema",1},{"messages",game}});lp::loadGameLocale(root/"game.json");
    if(lp::gameRcText("RC_FILES.jar!/m1.rc","LTEXT",0,"old")!=unicode||lp::gameRcText("RC_FILES.jar!/m1.rc","LTEXT",1,"fallback")!="fallback")throw std::runtime_error("Native RC localization changed its original catalog context");
    auto records=lp::gameTextRecords("lp_mission.jar!/lp_mission_1.txt","A\r\nB\r\nC");
    if(lp::gameTextRecords("lp_area.txt","Legacy row").front()!="Added English line")throw std::runtime_error("Top-level added translation row was lost");
    if(records.size()!=3||records[0]!="A"||records[1]!=unicode+"\nsecond visual line"||records[2]!="C")throw std::runtime_error("UTF-8 native TXT overrides changed logical row count or reverted edited baseline");
    if(lp::gameEventText("mission.jar!/mis_1_1.mdt",42,0,"old")!=unicode||lp::gameEventText("mission.jar!/mis_1_1.mdt",42,1,"fallback")!="fallback"||lp::gameLocaleText().find(unicode)==std::string::npos)throw std::runtime_error("Native MDT event number/ordinal/glyph override failed");
    lp::loadGameLocale(root/"missing.json");
    const std::string horizontal="\xe2\x80\xa6",midline="\xe2\x8b\xaf";
    game["rc:RC_FILES.jar/m1.rc:LTEXT:0"]="Here"+midline+"?";
    game.erase("txt:top/lp_area.txt:line:1");
    lp::writeJson(root/"game.json",{{"schema",1},{"locale","en-US"},{"messages",game}});lp::loadGameLocale(root/"game.json");
    if(lp::gameRcText("RC_FILES.jar!/m1.rc","LTEXT",0,"old")!="Here...?"||lp::gameEventText("mission.jar!/mis_1_1.mdt",42,1,horizontal)!="..."||
        lp::gameTextRecords("lp_area.txt",horizontal+midline).front()!="......")throw std::runtime_error("English ellipses were not normalized across TXT, MDT and RC");
    lp::Json areas={{"lp_area.txt","A1\nA2\nA3\nA4\n \nB1\nB2\nB3\nB4\nB5\n\nC1\nC2\nC3\nC4\nC5\n\nD1\nD2\nD3\nD4\nD5\n"}};
    if(lp::areaDescription(areas,3)!="C1\nC2\nC3\nC4\nC5"||lp::areaDescription(areas,4)!="D1\nD2\nD3\nD4\nD5")throw std::runtime_error("Empty separator shifted the area description blocks");
    {std::ofstream file(root/"padded.po",std::ios::binary);file<<"msgctxt \"mdt:mission.jar/mis_1_1.mdt:event:1:0\"\nmsgid \"source\"\nmsgstr \"Padded";file.put('\0');file.put('\0');file<<"\"\n";}
    auto padded=lp::readGamePo(root/"padded.po");if(padded["mdt:mission.jar/mis_1_1.mdt:event:1:0"]!="Padded")throw std::runtime_error("Legacy raw-NUL MDT catalog padding was not isolated from native display text");
    std::cout<<"Native UTF-8 PO continuation/fuzzy/fallback and printf/widget-ID validation passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
