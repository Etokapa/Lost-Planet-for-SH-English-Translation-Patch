#include "mission.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char**argv){try{
    check(lp::sourceTurnStep(0,180,false)==-144,"On-foot 180-degree tie direction changed");
    check(lp::sourceTurnStep(0,19,false)==19&&lp::sourceTurnStep(0,20,false)==16,"Strict 20-degree turn threshold changed");
    for(bool suit:{false,true})for(int fps:{30,60,144,1000}){
        lp::Explorer actor;lp::Clock clock;int updates=0;
        for(int frame=0;frame<fps;frame++)for(int ticks=clock.advance(1./fps);ticks>0;ticks--){actor.previousYaw=actor.yaw;actor.turn(0,updates==0,suit);++updates;
            if(updates==1)check(actor.yaw<0&&actor.yaw> -3.141592653589793/2,"Quick turn skipped actual intermediate simulation poses");
            if(updates==3)check(std::abs(actor.yaw+144*3.141592653589793/180)<1e-7,"First 100-ms turn endpoint differs");
            if(updates==6)check(std::abs(actor.yaw+(suit?172.8:172)*3.141592653589793/180)<1e-6,"Second 100-ms turn endpoint differs");}
        check(updates==30&&!actor.quickTurnState.active&&std::abs(actor.yaw+3.141592653589793)<1e-7,"Presentation rate changed quick-turn timing/end heading");
    }
    check(std::isfinite(lp::QuickTurnState::sourceYaw(1e300)),"Large finite snapshot heading overflowed turn conversion");
    if(argc>1&&std::string(argv[1])!="--recorded"){std::ifstream file(argv[1]);std::string line;float current=0;int count=0;
        while(std::getline(file,line)){if(line.rfind("playerTurn,",0)!=0)continue;std::istringstream row(line);std::vector<std::string> fields;std::string cell;
            while(std::getline(row,cell,','))fields.push_back(cell);if(fields.size()!=6||fields[1]=="vehicle")continue;
            if(fields[4]=="0")current=std::stof(fields[2]);
            current=lp::sourceTurnStep(current,std::stof(fields[3]),fields[1]=="1");
            check(current==std::stof(fields[5]),"Native turn arithmetic differs from the original JAR");++count;}
        check(count==630,"Missing original on-foot/suit turn samples");std::cout<<count<<" original player turn steps matched exactly\n";}
    if(argc==3&&std::string(argv[1])=="--recorded"){
        std::ifstream file(argv[2]);std::string line;std::vector<lp::Json> frames;while(std::getline(file,line))frames.push_back(lp::Json::parse(line));
        check(frames.size()==90,"Incomplete original playing-state recording");bool found=false;
        for(size_t i=0;i+3<frames.size();i++)if(frames[i].at("input")=="phone-quick-turn"){
            lp::Explorer actor;actor.yaw=frames[i]["angles"][1].get<double>()*3.141592653589793/180;
            for(int step=1;step<=3;step++){for(int tick=0;tick<3;tick++)actor.turn(0,step==1&&tick==0);
                double expected=frames[i+step]["angles"][1].get<double>(),actual=actor.yaw*180/3.141592653589793;
                if(std::abs(std::remainder(actual-expected,360.))>1e-4)throw std::runtime_error("Recorded in-game turn differs: native="+std::to_string(actual)+" original="+std::to_string(expected));}
            found=true;
        }
        check(found,"Recording has no original in-game quick turn");std::cout<<"Three actual original-game quick-turn poses matched at 30-Hz source boundaries\n";
    }
    std::cout<<"Recovered player turning, source endpoints and presentation-independent intermediate poses passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
