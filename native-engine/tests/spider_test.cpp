#include "campaign.hpp"
#include "spider_reference_test.hpp"
#include "entity_startup_test.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc>1){std::ifstream file(argv[1]);check(file.good(),"Missing original spider trace");std::string line;int count=0;lp::test::SpiderReference reference;lp::test::EntityStartupReference startup;
        while(std::getline(file,line)){if(startup.compare(line)||reference.compare(line))continue;if(line.starts_with("spiderOrder,")&&line.size()>12&&line[12]>='0'&&line[12]<='9'){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int x,z,home,alert,frames,surface,expected,nextAlert,nextFrames;
            check(static_cast<bool>(row>>tag>>x>>z>>home>>alert>>frames>>surface>>expected>>nextAlert>>nextFrames),"Malformed original spider trace");
            auto actual=lp::spiderOrder(home<1000,x,alert!=0,frames,surface);
            check(actual.action==expected&&actual.alert==(nextAlert!=0)&&actual.frames==nextFrames,"Spider order differs from original JAR");++count;
        }}check((count==360&&reference.actions==0)||(count==0&&reference.actions==459&&reference.sequences==42&&reference.noops==2&&reference.generators==36&&reference.contacts==100&&reference.deaths==240&&reference.deathSequences==66&&reference.surfaceSamples==144&&reference.surfaceActions==8&&startup.cases==288&&startup.placements==72&&startup.players==72),"Incomplete original spider trace");
        if(startup.cases)std::cout<<startup.cases<<" original whole-loader enemy startups matched 576 native solo/co-op initializations/checkpoints\n";
        if(startup.placements)std::cout<<startup.placements<<" original pickup/suit/object placements matched 144 native solo/co-op initializations/checkpoints\n";
        if(startup.players)std::cout<<startup.players<<" original player spawn positions/facing matched; native co-op fall/checkpoint continuation passed\n";
        std::cout<<count<<" original spider orders, "<<reference.actions<<" actions, "<<reference.sequences<<" serial emergence samples, "<<reference.noops<<" no-op states, "<<reference.generators<<" generator slots, "<<reference.contacts<<" contact, "<<reference.deaths<<" death, "<<reference.deathSequences<<" serial death and "<<reference.surfaceSamples<<" ground surface cases matched\n";
    }
    lp::SpiderState state;
    for(int frame=0;frame<8;frame++){check(!lp::spiderWalkStep(state,false,3000,1000),"Strolling spider moved despite source zero stop decision");check(state.visual.motion.pose==0&&state.visual.motion.poseFrame==frame,"Spider pause animation did not use its persistent source counter");}
    check(!state.stopped&&state.walkCount==0,"Spider pause did not release after strict eight-call gate");
    lp::spiderWalkStep(state,false,3000,1000);check(state.stopped&&state.stopCount==1,"Stroll did not restart its source pause");
    for(int frame=0;frame<7;frame++)check(!lp::spiderWalkStep(state,true,400,1000),"Pursuit discarded an unfinished pause");
    check(lp::spiderWalkStep(state,true,400,1000)&&state.visual.motion.pose==1,"Pursuit did not resume after retained pause");
    auto order=lp::spiderOrder(false,2000,true,30);check(order.action==106&&!order.alert&&order.frames==0,"Spider hit alert lost original final decision/reset");
    lp::CollisionWorld world;lp::Mission mission;mission.life=10000;mission.heat=1000;mission.spawn={2000,0,0};mission.weapons[0].type=mission.weapons[1].type=-1;
    lp::MissionEnemy enemy;enemy.type=10;enemy.enabled=1;enemy.life=1000;enemy.range=1000;enemy.speed=20;mission.enemies={enemy};
    for(int fps:{30,60,144,1000}){lp::Campaign game;game.reset(mission,world);lp::Clock clock;auto rng=game.rng;
        for(int frame=0;frame<fps;frame++)for(int n=clock.advance(1./fps);n>0;n--)game.tick(world,{});
        check(game.enemies[0].position.x==0&&game.enemies[0].position.z==0&&game.rng==rng,"Stroll consumed movement RNG or wandered");
        game.player.position={400,0,0};auto start=game.enemies[0].position;
        for(int tick=0;tick<17;tick++)game.tick(world,{});
        check(game.enemies[0].position.x==start.x&&game.enemies[0].position.z==start.z,"Chase ignored the retained source pause");
        for(int tick=0;tick<10;tick++)game.tick(world,{});
        check(game.rng!=rng,"Chase did not resume movement RNG after its pause");
    }
    for(int phase=0;phase<3;phase++){
        lp::Campaign game;game.reset(mission,world);game.ticks=phase;
        game.enemies[0].spider.serialFrame=9;game.enemies[0].spider.visual.motion.substep=2;
        check(game.damageEnemy(0,10000),"Fatal spider hit rejected");game.cues.clear();
        int wait=(3-phase)%3;
        for(int step=0;step<wait;step++){game.tick(world,{});check(game.enemies[0].spider.serialFrame==0&&game.cues.empty(),"Spider death dispatched off source boundary");}
        game.tick(world,{});check(game.enemies[0].spider.serialFrame==1&&game.cues.size()==1&&game.cues[0].kind==lp::Cue::SpiderDeath,"Spider fatal hit retained stale live serial/substep or repeated sound");
        lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));
        for(int step=0;step<84;step++){game.tick(world,{});resumed.tick(world,{});check(lp::campaignState(game)==lp::campaignState(resumed),"Natural spider death checkpoint differs");}
        check(game.enemies[0].removed&&game.enemies[0].spider.serialFrame==29&&game.effects.emitted[static_cast<int>(lp::EffectKind::AkridSplash)]==1&&game.effects.emitted[static_cast<int>(lp::EffectKind::AkridDissolve)]==1,"Natural spider death did not remove/emit at source frame 28");
    }
    std::cout<<"Spider source pause retention, animation counters, death cadence and FPS-independent decisions passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
