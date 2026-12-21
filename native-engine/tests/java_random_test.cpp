#include "java_random.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc>1){std::ifstream file(argv[1]);check(file.good(),"Missing original random trace");std::string line;int count=0;
        std::uint64_t state{};while(std::getline(file,line))if(line.starts_with("randomInt,")&&line.size()>10&&line[10]!='s'){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;std::int64_t seed;int bound,index,expected;
            check(static_cast<bool>(row>>tag>>seed>>bound>>index>>expected),"Malformed original RNG row");
            if(index==0)state=lp::javaRandomSeed(static_cast<std::uint64_t>(seed));
            check(lp::javaNextInt(state,bound)==expected,"Random stream differs from original GRandom/Java");++count;
        }check(count==4900,"Incomplete original random trace");std::cout<<count<<" original random draws matched\n";
    }
    auto state=lp::javaRandomSeed(0);check(lp::javaNextInt(state,100)==60&&lp::javaNextInt(state,100)==48,"Java seed-zero stream changed");
    constexpr auto forced=((0x7fffffffULL<<17)-0xb)*0xdfe05bcb1365ULL&lp::javaRandomMask;
    state=forced;auto value=lp::javaNextInt(state,100);
    check(value>=0&&value<100&&state!=(0x7fffffffULL<<17),"Rejected tail was accepted or did not advance RNG");
    for(int bound:{0,-1}){bool rejected=false;try{lp::javaNextInt(state,bound);}catch(const std::invalid_argument&){rejected=true;}check(rejected,"Non-positive random bound accepted");}
    std::cout<<"Java RNG seeding, power/non-power bounds, signed-wrap rejection and invalid arguments passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
