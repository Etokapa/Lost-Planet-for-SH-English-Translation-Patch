#include "records.hpp"
#include "history_navigation.hpp"
#include <fstream>
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc>=3&&std::string(argv[1])=="--read-history"){
        auto document=lp::loadMatchHistory(argv[2]);check(document.at("records").size()==1,"Expected one actual launcher match result");
        const auto& row=document.at("records")[0];auto mode=row.at("mode").get<std::string>();
        check((mode=="coop"||mode=="versus")&&row.at("players").size()==2,"Actual launcher history has invalid mode/players");
        if(argc>=4)check(row.at("engine")==argv[3],"Actual launcher history engine differs from tested application");
        check(!lp::historyDetails(row).empty(),"Actual launcher result cannot produce native history details");
        std::cout<<"Actual "<<mode<<" result accepted by native history loader/details\n";return 0;
    }
    (void)argc;auto root=std::filesystem::absolute(argv[0]).parent_path()/"test-data/records";
    auto checkpoint=root/("coop-state-"+std::to_string(lp::nativeStateVersion)+".cbor"),history=root/"history.json";std::string engine(64,'a'),assets(64,'b');
    lp::Mission mission;mission.life=1000;mission.heat=500;mission.weapons={lp::MissionWeapon{0,600},lp::MissionWeapon{-1}};lp::CollisionWorld world;
    lp::Campaign game;game.reset(mission,world);game.enableCoop(world);game.actor(1).health=0;game.actor(1).rounds=77;game.actor(1).grenades=9;
    lp::saveNativeCheckpoint(checkpoint,game,1,engine,assets);auto saved=lp::loadNativeCheckpoint(checkpoint,engine,assets);lp::Campaign resumed;lp::restoreCampaignState(resumed,saved.state);
    check(saved.mission==1&&resumed.actor(1).health==0&&resumed.actor(1).rounds==77&&resumed.actor(1).grenades==9,"Checkpoint resurrected or shared the guest's state");
    for(int i=0;i<20;i++)resumed.tick(world,{},{});check(resumed.actor(1).health==0,"Downed player respawned after restoring checkpoint");
    bool rejected=false;try{lp::loadNativeCheckpoint(checkpoint,std::string(64,'c'),assets);}catch(const std::exception&){rejected=true;}check(rejected,"Mismatched build checkpoint was accepted");
    lp::writeJson(history,{{"schema",1},{"records",lp::Json::array()}});game.missionCompleted=true;game.phase=lp::CampaignPhase::Success;
    lp::recordMatch(history,game,1,"test-session-1",engine,assets,100);lp::recordMatch(history,game,1,"test-session-1",engine,assets,100);
    auto records=lp::loadMatchHistory(history);check(records["records"].size()==1&&records["records"][0]["outcome"]=="complete"&&records["records"][0]["players"][1]["health"]==0,"Co-op history lost outcome/downed state or duplicated results");
    game.duel.enabled=true;game.duel.winner=0;game.duel.points={120,80};lp::recordMatch(history,game,1,"test-session-2",engine,assets,50);
    records=lp::loadMatchHistory(history);check(records["records"][0]["mode"]=="versus"&&records["records"][0]["outcome"]=="loss"&&records["records"][1]["mode"]=="coop","Mode history/results mixed");
    auto row=records["records"][0];records["records"]=lp::Json::array();for(int i=0;i<500;i++){auto item=row;item["event"]="existing-"+std::to_string(i);records["records"].push_back(item);}lp::writeJson(history,records);
    lp::recordMatch(history,game,0,"test-session-3",engine,assets,50);records=lp::loadMatchHistory(history);check(records["records"].size()==500&&records["records"][0]["event"]=="test-session-3","History retention is not bounded/newest first");
    {auto before=records.dump();lp::HistoryNavigation nav;
        check(nav.filtered(records["records"]).size()==500,"History UI lost retained records");nav.pageDelta=1;nav.input(0,records["records"],11,1);check(nav.selection==11,"History page navigation failed");
        nav.input(lp::Confirm,records["records"],11,1);check(nav.details,"History details did not open");nav.input(2,records["records"],11,3);check(nav.detailPage==1,"History detail paging failed");
        check(nav.input(lp::Back,records["records"],11,3)&&!nav.details&&nav.selection==11,"Back lost list position");
        check(!nav.input(lp::Back,records["records"],11,3),"History Back did not close list");
        nav.setMode(1);check(nav.filtered(records["records"]).empty(),"Co-op filter showed Versus");nav.setMode(2);check(nav.filtered(records["records"]).size()==500,"Versus filter lost results");
        nav.query="VERSUS,-loss";check(nav.filtered(records["records"]).size()==1,"History case-insensitive include/exclude search failed");
        nav.query="missing";nav.changedQuery();nav.input(lp::Confirm,records["records"],4,1);check(!nav.details&&nav.selection==0,"Empty history accepted invalid selection");
        nav.query.clear();nav.editing=true;nav.append("\xe9\x9b\xaa");nav.append("test");for(int i=0;i<4;i++)nav.erase();check(nav.query=="\xe9\x9b\xaa","UTF-8 search damaged a codepoint");nav.erase();check(nav.query.empty(),"UTF-8 backspace failed");
        nav.append(std::string(127,'x'));nav.append("\xe9\x9b\xaa");check(nav.query.size()==127,"Search byte limit split a codepoint");nav.input(lp::Back,records["records"],4,1);check(!nav.editing,"Search cancel closed history");
        auto detail=lp::historyDetails(records["records"][0]);check(detail.find("Player 1")!=std::string::npos&&detail.find("Player 2")!=std::string::npos&&detail.find(engine)!=std::string::npos,"Friendly history omitted players/build metadata");
        auto sparse=lp::Json{{"mode","coop"},{"mission","1-1"},{"outcome","complete"}};check(lp::historyDetails(sparse).find("Not recorded")!=std::string::npos,"Old sparse history could not render");
        check(records.dump()==before,"History UI modified loaded records");}
    lp::writeJson(history,{{"schema",999},{"records",lp::Json::array()}});rejected=false;try{lp::recordMatch(history,game,0,"test-session-4",engine,assets,50);}catch(const std::exception&){rejected=true;}
    check(rejected&&lp::readJson(history)["schema"]==999,"Future history was overwritten");
    std::cout<<"Atomic checkpoints, idempotent/bounded history, native filter/search/UTF-8/navigation/details and future-schema preservation passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
