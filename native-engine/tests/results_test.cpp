#include "campaign.hpp"
#include "campaign_data.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc==4&&std::string(argv[1])=="--score-cases"){
        std::filesystem::path assets=argv[2];auto manifest=lp::readJson(assets/"manifest.json");std::ofstream cases(argv[3]);
        if(!cases)throw std::runtime_error("Cannot create score comparison cases");
        cases<<"mission,boundary1,boundary2,boundary3,reserved,factor1,factor2,factor3,reserved2,reserved3,reserved4,ticks,points,damage,score,rank,completed\n";
        size_t count=0;
        for(int ordinal=1;ordinal<=36;ordinal++){
            auto id=lp::missionId(ordinal);auto key="mission.jar!/mis_"+std::to_string(id.chapter)+"_"+std::to_string(id.stage)+".mdt";
            lp::Campaign game;game.mission=lp::Mission::decode(lp::readBinary(assets/lp::assetByKey(manifest["assets"],key)["file"].get<std::string>()));
            for(int ticks:{0,1,2,3,29,30,31,299,300,1800,36000})for(int points:{0,1,5,20,99,100,101,499,2000,100000000})for(int damage:{0,1,49,99,100,101,999,1000000}){
                game.ticks=ticks;game.score=points;game.damageTaken=damage;auto result=lp::missionResult(game);
                cases<<id.key();for(auto value:game.mission.scoring)cases<<','<<value;
                cases<<','<<ticks<<','<<points<<','<<damage<<','<<result.score<<','<<result.rank<<",1\n";++count;
            }
        }
        std::cout<<count<<" native score/rank cases from all 36 authored mission tables\n";return 0;
    }
    for(int ordinal=1;ordinal<=36;ordinal++){
        auto id=lp::missionId(ordinal);auto next=lp::advanceMission(id);
        check(lp::missionOrdinal(next.selection)==(ordinal==36?1:ordinal+1),"Mission advance skipped or selected the Versus arena");
        check(next.destination==(ordinal==36?2:id.stage==lp::chapterMissionCounts[id.chapter-1]?1:0),"Wrong debrief destination");
        check(lp::missionOrdinal(lp::resultMenuSelection(id,false))==ordinal,"Failed mission lost retry selection");
        check(lp::missionOrdinal(lp::resultMenuSelection(id,true))==(ordinal==36?1:ordinal+1),"Result confirmation did not advance the briefing selection");
        check(lp::resultMenuDestination(id,true)==next.destination&&lp::resultMenuDestination(id,false)==0,"Result confirmation lost original destination/failure retry");
    }
    if(argc>1){std::ifstream file(argv[1]);std::string line;int compared=0;
        while(std::getline(file,line)){if(line.rfind("missionAdvance,",0)!=0)continue;std::istringstream row(line);std::vector<std::string> cells;std::string cell;
            while(std::getline(row,cell,','))cells.push_back(cell);if(cells.size()!=6||cells[1]=="chapter")continue;
            auto next=lp::advanceMission({std::stoi(cells[1])+1,std::stoi(cells[2])+1});
            check(next.destination==std::stoi(cells[3])&&next.selection.chapter==std::stoi(cells[4])+1&&next.selection.stage==std::stoi(cells[5])+1,"Debrief advance differs from original JAR");++compared;
        }check(compared==36,"Missing original mission advance samples");std::cout<<"All 36 original mission advances matched\n";
    }
    lp::Campaign game;game.mission.scoring={90,70,50,0,100,20,10,0,0,0};
    for(int score=0;score<=100;score++){game.ticks=(100-score)*30;auto result=lp::missionResult(game);
        check(result.score==score,"Time score mismatch");check(result.rank==(score>90?4:score>70?3:score>50?2:1),"Strict rank boundary mismatch");}
    game.ticks=300;game.score=50;game.damageTaken=200;auto result=lp::missionResult(game);
    check(result.timePoints==90&&result.killPoints==10&&result.damagePenalty==20&&result.score==80,"Score factors mismatch");
    game.score=10000;check(lp::missionResult(game).score==100,"Score cap missing");
    game.score=0;game.damageTaken=10000;check(lp::missionResult(game).score==0,"Negative score not clamped");
    check(lp::enemyPoints(11)==30&&lp::enemyPoints(20)==125&&lp::enemyPoints(31)==100,"Enemy points mismatch");
    lp::Mission mission;mission.life=1000;mission.heat=100;mission.enemies.resize(1);mission.enemies[0].type=11;mission.enemies[0].life=2000;mission.enemies[0].enabled=1;
    lp::CollisionWorld world;game.reset(mission,world);game.damageEnemy(0,200);game.damageEnemy(0,200);
    check(game.enemies[0].action==210,"Mantis damage stagger missing");game.tick(world,{});check(game.enemies[0].animation(1).first==8,"Mantis source callback did not submit stagger pose");
    game.damageEnemy(0,2000);check(game.heatDrops.size()==8&&game.score==30,"Mantis death rewards mismatch");
    mission.enemies[0].type=20;game.reset(mission,world);game.damageEnemy(0,200);
    check(game.enemies[0].queenStaggered&&(game.enemies[0].action==608||game.enemies[0].action==609),"Queen initial stagger missing");
    game.damageEnemy(0,800);check(game.enemies[0].action==614,"Queen down phase missing");
    game.tick(world,{});check(game.enemies[0].animation(1).first==14,"Queen down animation missing");
    for(int tick=1;tick<135;tick++)game.tick(world,{});check(game.enemies[0].animation(1).first==5,"Queen wake-up missing");
    game.damageEnemy(0,1000);check(game.heatDrops.empty()&&game.score==125,"Queen rewards mismatch");
    auto path=std::filesystem::absolute("test-data/results-save.json");
    lp::writeJson(path,{{"schemaVersion",1},{"preservedField",123},{"missions",{{"1-1",{{"bestScore",95},{"bestRank",4},{"completions",2}}}}}});
    game.missionCompleted=true;game.missionKey="1-1";game.mission.scoring={90,70,50,0,10,0,0,0,0,0};game.seconds=10;game.ticks=300;
    lp::saveCampaignResult(path,game);auto save=lp::readJson(path);
    check(save.at("preservedField")==123&&save["missions"]["1-1"]["completions"]==3,"Save rewrite lost unrelated data");
    check(save["missions"]["1-1"]["bestScore"]==95&&save["missions"]["1-1"]["bestRank"]==4,"Worse results replaced best score/rank");
    check(save["missions"]["1-2"]["unlocked"]==true&&save["missions"]["1-1"]["lastResult"]["score"]==0,"Result/unlock persistence mismatch");
    game.missionCompleted=false;game.phase=lp::CampaignPhase::Failed;game.score=100000;lp::saveCampaignResult(path,game);
    check(lp::readJson(path)==save,"Failure changed best results, completions or progression");
    std::cout<<"Result boundaries, score factors, enemy rewards and boss reactions passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
