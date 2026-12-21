#include "input_tape.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){try{
    auto row=lp::Json::array({1.,-.5,0.,lp::Attack,lp::Pickup,.25});
    auto tape=lp::parseInputTape(lp::Json::array({row}));
    check(tape.size()==1&&tape[0].forward==1&&tape[0].held==lp::Attack&&tape[0].pressed==lp::Pickup,"Input tape changed controls");
    auto reject=[](const lp::Json& rows){try{lp::parseInputTape(rows);}catch(...){return;}throw std::runtime_error("Malformed input tape accepted");};
    reject(lp::Json::object());reject(lp::Json::array());reject(lp::Json::array({lp::Json::array({0,0})}));
    for(auto bad: {lp::Json(-1),lp::Json(1),lp::Json(1u<<19),lp::Json(1.5),lp::Json("attack")}){
        auto invalid=row;invalid[3]=bad;reject(lp::Json::array({invalid}));}
    for(auto bad:{lp::Json(1.01),lp::Json(-1.01),lp::Json(nullptr),lp::Json("0")}){auto invalid=row;invalid[0]=bad;reject(lp::Json::array({invalid}));}
    lp::Campaign game;lp::CollisionWorld world;lp::Mission mission;game.reset(mission,world);auto state=lp::campaignState(game),changed=state;
    changed["mission"]["music"]=100;check(lp::comparableReplayState(changed)==lp::comparableReplayState(state),"Presentation music not normalized");
    changed["actors"][0]["health"]=1;check(lp::comparableReplayState(changed)!=lp::comparableReplayState(state),"Replay comparison hid gameplay changes");
    std::cout<<"Input tape validation and strict gameplay-state comparison passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
