#include "campaign.hpp"
#include "mantis_ai.hpp"
#include "mantis_reference_test.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc>1){std::ifstream file(argv[1]);check(file.good(),"Missing original mantis trace");std::string line;int count=0,actions=0,turns=0;
        while(std::getline(file,line)){if(lp::test::compareMantisTurn(line,turns))continue;if(lp::test::compareMantisAction(line,actions))continue;if(line.starts_with("mantisDecision,")&&line.size()>15&&line[15]>='0'&&line[15]<='9'){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int x,z,choice,expected;
            check(static_cast<bool>(row>>tag>>x>>z>>choice>>expected),"Malformed original mantis row");
            check(lp::mantisDecision(static_cast<int>(std::hypot(x,z)),choice)==expected,"Mantis decision differs from original JAR");++count;
        }}check((count==900&&actions==0&&turns==0)||(count==0&&actions==744&&turns==63),"Incomplete original mantis trace");std::cout<<count<<" original mantis decisions, "<<actions<<" action and "<<turns<<" turning samples matched\n";
    }
    check(lp::mantisDecision(800,99)==212&&lp::mantisDecision(801,0)==204,"Mantis distance boundary changed");
    lp::CollisionWorld world;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-20000,0,-20000},lp::Vec3{20000,0,-20000},lp::Vec3{0,0,20000}};
    floor.minimum={-20000,0,-20000};floor.maximum={20000,0,20000};floor.expanded=floor.vertices;floor.normal={0,4096,0};world.layers[0].push_back(floor);
    lp::Mission mission;mission.life=10000;mission.heat=1000;mission.spawn={0,0,-4000};mission.weapons[0].type=mission.weapons[1].type=-1;
    lp::MissionEnemy enemy;enemy.type=11;enemy.life=10000;enemy.enabled=1;enemy.yaw=180;mission.enemies={enemy};
    for(int fps:{30,60,144,1000}){lp::Campaign game;game.reset(mission,world);game.enemies[0].action=204;lp::Clock clock;
        for(int frame=0;frame<fps;frame++)for(int count=clock.advance(1./fps);count>0;count--){game.tick(world,{});check(game.enemies[0].action==204,"Distant dash ended before twelve source frames");}
        check(std::abs(game.enemies[0].position.z+800)<1e-6,"Dash speed depends on display rate");
        for(int tick=0;tick<6;tick++)game.tick(world,{});
        check(game.enemies[0].mantis.motion.ending,"Dash did not release at twelve source frames");
        game.reset(mission,world);game.enemies[0].action=204;game.player.position={0,0,-700};
        for(int tick=0;tick<17;tick++){game.tick(world,{});check(game.enemies[0].action==204,"Near target interrupted dash before source frame five");}
        game.tick(world,{});check(game.enemies[0].mantis.motion.ending,"Near dash did not release at source frame five");
        game.reset(mission,world);game.player.position={0,0,-800.9};game.tick(world,{});
        check(game.enemies[0].action>=205,"Mantis lost original integer distance truncation");
        game.reset(mission,world);game.enemies[0].action=211;
        for(int tick=0;tick<95;tick++)game.tick(world,{});
        check(game.enemies[0].action==211,"Back attack ended before 32 source frames");
        game.tick(world,{});check(game.enemies[0].mantis.motion.ending,"Back attack did not finish after 32 source frames");
        game.tick(world,{});check(game.enemies[0].action==204,"Finished back attack did not choose its next source action");
    }
    std::cout<<"Mantis decisions, dash commitment, attack duration and presentation-rate independence passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
