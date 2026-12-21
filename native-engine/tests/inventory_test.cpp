#include "campaign.hpp"
#include <iostream>
#include <cmath>
#include <fstream>
#include <sstream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    lp::Mission mission;mission.life=1000;mission.heat=200;mission.weapons[0]={0,80,{}};mission.weapons[1].type=-1;
    lp::CollisionWorld world;lp::Campaign game;
    {
        game.reset(mission,world);game.pickups={{{4,1,{}},true}};
        lp::CampaignInput moving;moving.forward=1;moving.right=1;moving.turn=1;moving.pressed=lp::Pickup|lp::QuickTurn;
        game.tick(world,moving);check(game.pickupTicks==15&&game.player.position.z==0&&game.player.position.x==0&&!game.walking,"Pickup did not stop movement on its first tick");
        moving.pressed=0;
        for(int i=0;i<15;i++){game.tick(world,moving);check(game.player.position.z==0&&game.player.position.x==0&&!game.walking,"Pickup walked during the kneel");}
        game.tick(world,moving);check(game.walking&&std::hypot(game.player.position.z,game.player.position.x)>1,"Movement did not return after pickup");
    }
    for(int type=0;type<5;type++){
        game.reset(mission,world);game.pickups={{{type,10,{}},true}};
        check(game.pickupOrSwap(),"Supported pickup was rejected");
        auto pickup=game.playerAnimation(0);check(pickup.lower.action==44&&pickup.upper.action==44,"Ground pickup lost its full-body crouch");
        if(type==4)check(game.grenades==10&&!game.pickups[0].enabled,"Grenade pickup failed");
        else if(type==0)check(game.rounds==90&&game.magazine==20,"Same-type ammo did not merge/refill");
        else{check(game.weaponType==type&&game.inventory[0].type==0&&!game.pickups[0].enabled,"New weapon did not fill/select second slot");
            game.pickups.clear();check(game.pickupOrSwap()&&game.weaponType==type&&game.pendingSwap==0,"Swap changed the weapon before its source event");
            auto swap=game.playerAnimation(0);check(swap.upper.action==23&&swap.lower.action!=44,"Holstered swap used the ground-pickup pose");
            for(int tick=0;tick<5;tick++){game.tick(world,{});check(game.weaponType==type,"Swap committed before 200 ms");}
            game.tick(world,{});check(game.weaponType==0&&game.rounds==80&&game.pendingSwap==-1&&game.pickupTicks==9,"Swap event lost weapon/ammunition or the remaining action lock");}
    }
    game.reset(mission,world);game.pickups={{{1,5,{}},true}};game.pickupOrSwap();
    game.pickups={{{3,0,{}},true}};game.pickupOrSwap();
    check(game.weaponType==3&&game.pickups[0].enabled&&game.pickups[0].definition.type==1&&game.pickups[0].definition.rounds==5,"Full-slot replacement destroyed old weapon");
    game.reset(mission,world);game.pickups={{{1,5,{400,0,0}},true}};
    check(!game.pickupOrSwap()&&game.pickups[0].enabled,"Out-of-range pickup was consumed");
    game.pickups={{{1,5,{350,350,350}},true}};
    check(game.pickupOrSwap()&&game.weaponType==1,"Original inclusive pickup box was replaced by a circle");
    for(int type=0;type<4;type++)for(int fps:{30,60,144,1000}){
        auto source=mission;source.weapons[0]={type,20,{}};game.reset(source,world);lp::Clock clock;
        for(int frame=0;frame<fps;frame++)for(int ticks=clock.advance(1.0/fps);ticks>0;ticks--)game.tick(world,{0,0,0,lp::Attack});
        if(type==2){check(game.shots==0&&game.chargeTicks==30,"Energy charge fired before release");game.tick(world,{});check(game.shots==1&&game.lastShotWeapon==2,"Energy release failed");}
        else check(game.shots==(type==0?5:2),"Weapon cadence/reload changed with presentation rate");
        if(type>=2)check(game.heat<200000-4500,"T-ENG weapon did not consume energy");
    }
    for(int type=0;type<5;type++){auto sprite=lp::weaponPickupSprite(type);check(sprite.u+sprite.width<=256&&sprite.v+sprite.height<=256,"Weapon pickup atlas bounds invalid");}
    for(int fps:{30,60,144,1000}){auto charge=mission;charge.weapons[0].type=2;game.reset(charge,world);lp::Clock clock;int normal=0,level=0;
        for(int frame=0;frame<fps*11;frame++)for(int n=clock.advance(1./fps);n>0;n--){game.tick(world,{0,0,0,lp::Attack});
            for(auto cue:game.cues)if(cue.kind==lp::Cue::SourceEffect){check(cue.actor==0,"Charge sound lost actor ownership");if(cue.weapon==24){++level;check(game.ticks==45,"Energy charge milestone was not at source frame 15");}else if(cue.weapon==20)++normal;}
            game.cues.clear();}
        check(game.chargeTicks==300&&normal==105&&level==1,"Charge audio cadence changed with display FPS or stopped at full charge");}
    if(argc>1){std::ifstream trace(argv[1]);check(trace.good(),"Missing original inventory trace");std::string line;int compared=0,poses=0,groundStates=0,grenadeStates=0;
        while(std::getline(trace,line)){
            if(line.starts_with("grenade,")){std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int ammo,incoming,frame,rounds,enabled,state,action,pose;
                check(static_cast<bool>(row>>tag>>ammo>>incoming>>frame>>rounds>>enabled>>state>>action>>pose),"Malformed grenade pickup sample");
                if(frame==0){auto source=mission;source.grenades=ammo;game.reset(source,world);game.pickups={{{4,incoming,{}},true}};check(game.pickupOrSwap(),"Grenade pickup rejected at capacity");}
                else for(int i=0;i<3;i++)game.tick(world,{});
                check(game.grenades==rounds&&game.pickups[0].enabled==(enabled!=0)&&game.pickupState==28&&(game.pickupTicks>0)==(state==28),"Grenade pickup differs from original");
                if(frame<5){auto sample=game.playerAnimation(0).upper;check(sample.action==action&&sample.frame==pose,"Grenade pickup pose differs from original");}
                ++grenadeStates;continue;}
            if(line.starts_with("swapPose,")){std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int frame,action,pose;
                check(static_cast<bool>(row>>tag>>frame>>action>>pose),"Malformed swap pose sample");auto sample=game.playerAnimation(0).upper;
                check(sample.action==action&&sample.frame==pose,"Carried swap pose differs from original");++poses;continue;}
            if(line.starts_with("ground,")){std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int original,slot,type,ammo,incoming,frame,selected,state;
                check(static_cast<bool>(row>>tag>>original>>slot>>type>>ammo>>incoming>>frame>>selected>>state),"Malformed ground sample");
                if(frame==0){auto source=mission;source.weapons[slot]={type,ammo,{}};source.weapons[slot^1]={original==22?-1:type^1,10,{}};
                    game.reset(source,world);game.equip(slot);game.magazine=std::min(1,ammo);game.inventory[slot^1].magazine=0;
                    game.pickups={{{original==21?2:original==23?type:type^1,original==21?1000:incoming,{}},true}};check(game.pickupOrSwap(),"Ground fixture could not pick up weapon");}
                else for(int i=0;i<3;i++)game.tick(world,{});
                check(game.activeSlot==selected&&game.pickupState==original&&(game.pickupTicks>0)==(state!=0),"Ground pickup selected slot/state differs from original");
                for(int i=0;i<2;i++){int enabled,weapon,rounds,magazine;check(static_cast<bool>(row>>enabled>>weapon>>rounds>>magazine),"Malformed original inventory slot");
                    auto actual=game.inventory[i];if(i==game.activeSlot)actual={game.weaponType,game.rounds,game.magazine};
                    check((actual.type>=0)==(enabled!=0),"Ground pickup lost spent/usable inventory slot");
                    if(enabled)check(actual.type==weapon&&actual.rounds==rounds&&actual.magazine==magazine,"Ground pickup ammunition/magazine differs from original");}
                int enabled,weapon,rounds,animation,pose;check(static_cast<bool>(row>>enabled>>weapon>>rounds>>animation>>pose),"Malformed original ground remainder");
                check(game.pickups[0].enabled==(enabled!=0),"Ground pickup discarded/duplicated remaining weapon");
                if(enabled)check(game.pickups[0].definition.type==weapon&&game.pickups[0].definition.rounds==rounds,"Dropped weapon contents differ from original");
                if(frame<5){auto sample=game.playerAnimation(0).upper;check(sample.action==animation&&sample.frame==pose,"Ground pickup pose differs from original");}
                ++groundStates;continue;}
            if(!line.starts_with("swap,"))continue;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int slot,type,ammo,frame,selected,enabled,state;
            check(static_cast<bool>(row>>tag>>slot>>type>>ammo>>frame>>selected>>enabled>>state),"Malformed original swap sample");
            if(frame==0){auto source=mission;source.weapons[slot]={type,ammo,{}};source.weapons[slot^1]={type==0?1:0,30,{}};game.reset(source,world);game.equip(slot);check(game.pickupOrSwap(),"Original swap fixture could not request its alternate weapon");}
            else for(int tick=0;tick<3;tick++)game.tick(world,{});
            if(game.activeSlot!=selected||(game.inventory[slot].type>=0)!=(enabled!=0)||(game.pickupTicks>0)!=(state==20)||game.pendingSwap!=(frame<2?(slot^1):-1))throw std::runtime_error("Original weapon swap differs: "+line);
            ++compared;
        }check(compared==96&&poses==80&&groundStates==576&&grenadeStates==36,"Incomplete original inventory trace");std::cout<<compared<<" swap states, "<<poses<<" swap poses, "<<groundStates<<" ground-pickup states and "<<grenadeStates<<" grenade-pickup states matched original routines\n";
    }
    std::cout<<"All weapon pickups, two slots, delayed swaps/drops, range, energy charge/costs and display-independent cadence passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
