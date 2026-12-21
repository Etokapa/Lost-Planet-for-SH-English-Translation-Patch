#include "arena.hpp"
#include "state_codec.hpp"
#include <algorithm>
#include <iostream>
#include <fstream>
#include <sstream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
lp::CollisionWorld flat(){lp::CollisionWorld world;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-100000,0,-100000},lp::Vec3{100000,0,-100000},lp::Vec3{0,0,100000}};floor.minimum={-100000,0,-100000};floor.maximum={100000,0,100000};world.layers[0].push_back(floor);return world;}
int main(int argc,char** argv){try{
    if(argc==3&&std::string(argv[1])=="--score-reference"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original score instruction trace");std::string line;int count=0,credits=0,proxies=0,raceFrames=0;bool audited=false,stageOrder=false;std::array<lp::Campaign,2> games;std::array<lp::Campaign,4> races;
        while(std::getline(file,line)){
            if(line.starts_with("\xEF\xBB\xBF"))line.erase(0,3);
            if(line.starts_with("scoreAudit,")){check(line=="scoreAudit,79,15,0","Original earned-score audit is incomplete");audited=true;continue;}
            if(line=="scoreStageOrder,1"){stageOrder=true;continue;}
            if(line.starts_with("comboRace,")){
                std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int seed,kills,damage,ending,frame,points,display,combo,frames,phase,bank,last;
                check(static_cast<bool>(row>>tag>>seed>>kills>>damage>>ending>>frame>>points>>display>>combo>>frames>>phase>>bank>>last),"Malformed original combo race trace");auto world=flat();
                for(int variant=0;variant<4;variant++){
                    auto& game=races[variant];int id=variant/2;bool reversed=variant%2;
                    if(frame==0){lp::Mission source;source.life=1000;source.heat=500;source.weapons[0].type=source.weapons[1].type=-1;game.reset(source,world);game.enableDuel(world,{10000,0,0},0,90,false);
                        for(int tick=0;tick<30;tick++)game.tick(world,{},{});game.duel.points[id]=game.duel.displayedPoints[id]=100;game.duel.combos[id]=seed;game.duel.comboFrames[id]=69;game.duel.comboBonuses[id]=seed>1?50+(seed-1)*10:0;
                        if(ending)game.duel.limitTicks=39;}
                    if(!ending||frame<=2){
                        auto hurt=[&](){if(frame==0&&damage){lp::Campaign::ActorScope victim(game,id);game.damagePlayer(damage);}};
                        if(reversed)hurt();int awards=frame==0?kills:frame==2||frame==3?1:0;
                        for(int kill=0;kill<awards;kill++){
                            lp::EnemyState guard;guard.definition.type=23;guard.definition.life=guard.health=1;guard.definition.enabled=1;guard.guardState=2;guard.action=1200;guard.position=guard.previous=guard.definition.position={20000,0,20000};game.enemies.push_back(guard);
                            {lp::Campaign::ActorScope shooter(game,id);check(game.damageEnemy(game.enemies.size()-1,1),"Supplied combo-race enemy kill did not enter production credit hook");}
                            game.enemies.back().definition.enabled=0;
                        }if(!reversed)hurt();
                    }
                    for(int sub=0;sub<3;sub++){lp::Campaign copy;lp::decodeCampaignState(copy,lp::encodeCampaignState(game));game.tick(world,{},{});copy.tick(world,{},{});check(lp::campaignState(game)==lp::campaignState(copy),"Pending combo interruption checkpoint changed score order");}
                    const auto& d=game.duel;
                    if(d.points[id]!=points||d.displayedPoints[id]!=display||d.combos[id]!=combo||d.comboFrames[id]!=frames||d.comboPhases[id]!=phase||d.comboBonuses[id]!=bank||d.lastComboBonuses[id]!=last||d.comboInterrupted[id])
                        throw std::runtime_error("Combo race differs seed "+std::to_string(seed)+" kills "+std::to_string(kills)+" damage "+std::to_string(damage)+" ending "+std::to_string(ending)+" frame "+std::to_string(frame)+" variant "+std::to_string(variant)+" native="+lp::Json({d.points[id],d.displayedPoints[id],d.combos[id],d.comboFrames[id],d.comboPhases[id],d.comboBonuses[id],d.lastComboBonuses[id]}).dump()+" source="+lp::Json({points,display,combo,frames,phase,bank,last}).dump());
                }++raceFrames;continue;
            }
            if(line.starts_with("enemyCredit,")){
                std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int army,shot,type,open,power,life,requested,points,combo,phase;
                check(static_cast<bool>(row>>tag>>army>>shot>>type>>open>>power>>life>>requested>>points>>combo>>phase),"Malformed original enemy credit row");
                if(type!=23){check((type==25||type==30)&&life==1&&requested==0&&points==0&&combo==0&&phase==0,"Original rival proxy invented an earned-score/death path");++proxies;continue;}
                auto world=flat();lp::Mission source;source.life=1000;source.heat=500;lp::MissionEnemy guard;guard.type=23;guard.life=500;guard.enabled=1;source.enemies.push_back(guard);
                lp::Campaign credit;credit.reset(source,world);credit.enableDuel(world,{10000,0,0},0,90,false);credit.enemies[0].health=1;credit.enemies[0].guardState=open?2:0;
                {lp::Campaign::ActorScope shooter(credit,shot-1);credit.damageEnemy(0,power);}
                check(credit.enemies[0].health==life&&credit.enemies[0].dead==(requested==1212)&&credit.duel.points[army-1]==points&&credit.duel.combos[army-1]==combo&&credit.duel.comboPhases[army-1]==phase,"Original guardian kill/army score attribution differs");
                auto before=lp::campaignState(credit);lp::Campaign copy;lp::decodeCampaignState(copy,lp::encodeCampaignState(credit));check(lp::campaignState(copy)==before,"Attributed enemy credit lost checkpoint state");++credits;continue;
            }
            if(!line.starts_with("duelScore,"))continue;
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int scenario,frame,kill,broken,penalty,points,display,combo,frames,phase,bank,last;
            check(static_cast<bool>(row>>tag>>scenario>>frame>>kill>>broken>>penalty>>points>>display>>combo>>frames>>phase>>bank>>last),"Malformed original score row");
            for(int id=0;id<2;id++){
                auto& game=games[id];auto world=flat();
                if(frame==0){lp::Mission source;source.life=1000;source.heat=500;source.weapons[0].type=source.weapons[1].type=-1;
                    game.reset(source,world);game.enableDuel(world,{3000,0,0},0,90,false);
                    game.duel.points[id]=scenario==4?500:scenario==5?175:0;game.duel.displayedPoints[id]=scenario==4?450:scenario==5?2000:0;}
                // Supplied hit events isolate the recovered score-state tail.
                // The ordinary guard kill below also checks the production award hook.
                if(kill){game.duel.points[id]+=10;++game.duel.combos[id];game.duel.comboPhases[id]=1;}
                if(broken){lp::Campaign::ActorScope scope(game,id);game.damagePlayer(1);}
                if(penalty)game.duel.displayedPoints[id]=std::max(0,game.duel.displayedPoints[id]-penalty);
                for(int tick=0;tick<3;tick++){lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));game.tick(world,{},{});resumed.tick(world,{},{});
                    check(lp::campaignState(game)==lp::campaignState(resumed),"Score/combo partial-step checkpoint diverged");}
                const auto& d=game.duel;
                if(d.points[id]!=points||d.displayedPoints[id]!=display||d.combos[id]!=combo||d.comboFrames[id]!=frames||d.comboPhases[id]!=phase||d.comboBonuses[id]!=bank||d.lastComboBonuses[id]!=last)
                    throw std::runtime_error("Original score differs: scenario "+std::to_string(scenario)+" frame "+std::to_string(frame)+" actor "+std::to_string(id));
            }++count;
        }
        check(count==576&&credits==24&&proxies==24&&audited&&stageOrder&&raceFrames==432,"Incomplete original score/audit/attribution/race trace");
        auto game=games[0];auto before=lp::campaignState(game);for(const char* field:{"displayedPoints","comboPhases","comboFrames","comboBonuses"}){
            auto bad=before;bad["duel"][field][0]=-1;bool rejected=false;try{lp::restoreCampaignState(game,bad);}catch(const std::exception&){rejected=true;}
            check(rejected&&lp::campaignState(game)==before,"Malformed score/phase mutated the snapshot");}
        lp::Json rateReference;
        for(int fps:{30,60,144,1000}){
            auto world=flat();lp::Mission source;source.life=1000;source.heat=500;source.weapons[0].type=source.weapons[1].type=-1;
            lp::Campaign timed;timed.reset(source,world);timed.enableDuel(world,{3000,0,0},0,90,false);lp::Clock clock;
            for(int frame=0;frame<fps*10;frame++)for(int updates=clock.advance(1./fps);updates>0;--updates){
                if(timed.ticks==0||timed.ticks==9){timed.duel.points[0]+=10;++timed.duel.combos[0];timed.duel.comboPhases[0]=1;}
                if(timed.ticks==21)timed.damagePlayer(1);timed.tick(world,{},{});
            }
            check(timed.ticks==300&&timed.duel.points[0]==80&&timed.duel.displayedPoints[0]==80,"Score clock changed pace or lost interrupted bonus");
            check(timed.duel.comboAwardTicks[0]==24&&timed.duel.comboAwardTicks[1]==-1,"Combo award time did not use the authoritative local score step");
            lp::Campaign replica;lp::decodeCampaignState(replica,lp::encodeCampaignState(timed));
            check(replica.duel.comboAwardTicks==timed.duel.comboAwardTicks,"Combo fade lost its scoring tick in a replicated state");
            auto future=lp::campaignState(timed);future["duel"]["comboAwardTicks"][0]=301;
            bool rejected=false;try{lp::restoreCampaignState(replica,future);}catch(const std::exception&){rejected=true;}
            check(rejected&&replica.duel.comboAwardTicks[0]==24,"Future bonus timestamp was accepted or mutated existing state");
            if(rateReference.is_null())rateReference=lp::campaignState(timed);else check(rateReference==lp::campaignState(timed),"Display cadence changed deterministic scoring");
        }
        auto final=games[0];final.duel.points={20,0};final.duel.combos={2,0};final.duel.comboBonuses={60,0};final.duel.comboPhases={0,0};final.duel.comboFrames={1,0};final.duel.limitTicks=final.ticks+1;
        final.tick(flat(),{},{});check(final.phase==lp::CampaignPhase::Success&&final.duel.points[0]==80,"Result failed to settle active combo");
        final.tick(flat(),{},{});check(final.duel.points[0]==80,"Result settled the same combo twice");
        for(int victim=0;victim<2;victim++)for(bool reversed:{false,true})for(int damage:{1,1000})for(bool ending:{false,true}){
            auto world=flat();lp::Mission source;source.life=1000;source.heat=500;source.weapons[0].type=source.weapons[1].type=-1;
            lp::MissionEnemy soldier;soldier.type=15;soldier.life=1;soldier.position={1000,-300,0};source.enemies.push_back(soldier);
            lp::Campaign duel;duel.reset(source,world);duel.enableDuel(world,{10000,0,0},0,90,false);for(int tick=0;tick<30;tick++)duel.tick(world,{},{});
            duel.enemies[0].definition.enabled=1;duel.actor(victim).player.position=duel.actor(victim).player.previous={0,0,0};duel.actor(victim^1).player.position=duel.actor(victim^1).player.previous={10000,0,0};
            duel.duel.points[victim]=duel.duel.displayedPoints[victim]=100;duel.duel.combos[victim]=2;duel.duel.comboFrames[victim]=1;duel.duel.comboBonuses[victim]=60;if(ending)duel.duel.limitTicks=33;
            lp::Projectile kill{{1000,100,-100},{1000,100,-100},{0,0,3000},1,1,1,false,3,0,victim,-1};
            lp::Projectile hurt{{0,150,-100},{0,150,-100},{0,0,3000},1,damage,2,false,3,0,victim^1,-1};
            duel.projectiles={reversed?hurt:kill,reversed?kill:hurt};
            for(int tick=0;tick<3;tick++){lp::Campaign copy;lp::decodeCampaignState(copy,lp::encodeCampaignState(duel));duel.tick(world,{},{});copy.tick(world,{},{});check(lp::campaignState(duel)==lp::campaignState(copy),"Coupled projectile score checkpoint lost pending interruption");}
            check(duel.kills==1&&duel.actor(victim).damageTaken==damage&&duel.duel.points[victim]==180&&duel.duel.points[victim^1]==0&&duel.duel.combos[victim]==0&&duel.duel.comboBonuses[victim]==0&&duel.duel.lastComboBonuses[victim]==60&&!duel.duel.comboInterrupted[victim],"Projectile-list/player-slot order changed interrupted combo or enemy base credit");
            check((duel.phase==lp::CampaignPhase::Success)==ending&&(!ending||duel.duel.winner==victim),"Last-frame coupled hit/kill produced the wrong result");
            for(int tick=0;tick<3;tick++)duel.tick(world,{},{});check(duel.duel.points[victim]==180&&duel.duel.lastComboBonuses[victim]==60,"Death start or frozen results repeated/cleared a settled combo");
        }
        {
            auto before=lp::campaignState(games[0]);for(int variant=0;variant<2;variant++){
                auto bad=before;bad["duel"]["comboInterrupted"][0]=true;bad["duel"]["comboPhases"][0]=variant?2:0;bad["duel"]["combos"][0]=variant?1:0;bool rejected=false;
                try{lp::restoreCampaignState(games[0],bad);}catch(const std::exception&){rejected=true;}check(rejected&&lp::campaignState(games[0])==before,"Inconsistent pending interruption mutated score state");
            }
        }
        for(int attacker=0;attacker<2;attacker++)for(bool enemyKill:{false,true})for(bool environmental:{false,true}){
            auto world=flat();lp::Mission source;source.life=1000;source.heat=500;source.weapons[0].type=source.weapons[1].type=-1;
            lp::MissionEnemy guard;guard.type=23;guard.enabled=1;guard.life=1;guard.position={20000,0,20000};source.enemies.push_back(guard);
            lp::Campaign duel;duel.reset(source,world);duel.enableDuel(world,{10000,0,0},0,90,false);int victim=1-attacker;
            duel.actor(attacker).player.position=duel.actor(attacker).player.previous={10000,0,0};duel.actor(victim).player.position=duel.actor(victim).player.previous={0,0,0};
            duel.duel.points[attacker]=250;duel.duel.points[victim]=125;
            if(enemyKill){lp::Campaign::ActorScope shooter(duel,attacker);check(duel.damageEnemy(0,1),"Genuine enemy control did not take damage");}
            int owner=environmental?-1:attacker;duel.projectiles.push_back({{0,150,-800},{0,150,-800},{0,0,4000},1,1000,1,false,3,0,owner,-1});
            for(int tick=0;tick<12&&duel.actor(victim).health>0;tick++){
                lp::Campaign copy;lp::decodeCampaignState(copy,lp::encodeCampaignState(duel));duel.tick(world,{},{});copy.tick(world,{},{});check(lp::campaignState(duel)==lp::campaignState(copy),"Player-death projectile checkpoint duplicated credit");}
            check(duel.actor(victim).health==0&&duel.actor(victim).lastAttacker==owner,"Owned/environmental projectile missed or lost damage attribution");duel.tick(world,{},{});
            check(duel.duel.deaths[victim]==1&&duel.duel.points[attacker]==250+(enemyKill?10:0)&&duel.duel.points[victim]==125&&duel.duel.combos[attacker]==(enemyKill?1:0),"Player death awarded invented points/combo or lost genuine enemy credit");
            for(int tick=0;tick<115;tick++)duel.tick(world,{},{});
            check(duel.duel.deaths[victim]==1&&duel.duel.points[attacker]==250+(enemyKill?10:0)&&duel.duel.respawnTicks[victim]==0,"Respawn repeated a death award or lost source score");
            duel.duel.limitTicks=duel.ticks+1;duel.tick(world,{},{});check(duel.duel.winner==attacker&&!duel.missionCompleted,"Player-death scoring changed result or campaign completion");
        }
        {
            auto world=flat();lp::Mission source;source.life=1000;source.heat=500;source.weapons[0].type=source.weapons[1].type=-1;lp::Campaign duel;duel.reset(source,world);duel.enableDuel(world,{1000,0,0},0,1,false);duel.duel.points={100,100};
            duel.projectiles.push_back({{1000,150,-100},{1000,150,-100},{0,0,3000},1,1000,1,false,3,0,0,-1});duel.projectiles.push_back({{0,150,-100},{0,150,-100},{0,0,3000},1,1000,2,false,3,0,1,-1});
            for(int tick=0;tick<30;tick++)duel.tick(world,{},{});
            check(duel.duel.deaths==std::array{1,1}&&duel.duel.points==std::array{100,100}&&duel.duel.combos==std::array{0,0}&&duel.phase==lp::CampaignPhase::Success&&duel.duel.winner==-1,"Mutual player death invented score/combo or lost timed draw");
            duel.tick(world,{0,0,0,0,lp::Confirm},{});check(duel.phase==lp::CampaignPhase::Menu,"Timed result while both players were dead softlocked");
        }
        std::cout<<count<<" original combo/display frames matched both actors / 3456 native updates; "<<raceFrames<<" original composed combo-race frames matched both actors and input orders / 5184 native updates/checkpoints; 16 coupled projectile cases, two atomic interruption checks, score audit, enemy/proxy credit, death/draw and single settlement passed\n";return 0;
    }
    if(argc==3&&std::string(argv[1])=="--respawn-reference"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original respawn trace");std::string line;int count=0;std::array<lp::Campaign,2> games;
        while(std::getline(file,line))if(line.starts_with("respawn,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;
            int mode,scenario,frame,state,stateFrame,life,heat,pose,poseFrame,rounds0,mag0,rounds1,mag1,grenades,slot,combo,bank,points,ignore;double x,y,z;
            check(static_cast<bool>(row>>tag>>mode>>scenario>>frame>>state>>stateFrame>>life>>heat>>x>>y>>z>>pose>>poseFrame>>rounds0>>mag0>>rounds1>>mag1>>grenades>>slot>>combo>>bank>>points>>ignore),"Malformed original respawn trace");
            auto world=flat();
            for(int id=0;id<2;id++){
                auto& game=games[id];
                if(frame==0){lp::Mission source;source.life=1000;source.heat=500;source.yaw=180;source.spawn={137,0,299};source.weapons[0]={0,600};source.weapons[1]={1,100};
                    game.reset(source,world);game.enableDuel(world,{10000,0,10000},0,90,false);
                    game.actor(id^1).player.position=game.actor(id^1).player.previous={10000,0,10000};auto& actor=game.actor(id);actor.player.position=actor.player.previous={137,0,299};actor.health=0;
                    actor.heat=std::array{123450,0,2000000}[scenario];actor.inventory={lp::WeaponSlot{0,std::array{73,0,600}[scenario],std::array{7,0,20}[scenario]},lp::WeaponSlot{1,11,1}};
                    actor.activeSlot=scenario%2;actor.weaponType=actor.inventory[actor.activeSlot].type;actor.rounds=actor.inventory[actor.activeSlot].rounds;actor.magazine=actor.inventory[actor.activeSlot].magazine;actor.grenades=scenario+1;
                    actor.controlTypeB=true;actor.firstPerson=true;actor.shots=17;actor.hits=9;actor.damageTaken=37;
                    game.duel.points[id]=730;game.duel.spawns[id]={0,0,-900};game.duel.yaws[id]=(180-scenario*90)*3.141592653589793/180;
                }
                for(int sub=0;sub<3;sub++){
                    if(sub==0&&frame==(scenario==2?25:55)){lp::Campaign::ActorScope actor(game,id);game.damagePlayer(1000);}
                    lp::Campaign copy;lp::decodeCampaignState(copy,lp::encodeCampaignState(game));game.tick(world,{},{});copy.tick(world,{},{});
                    check(lp::campaignState(game)==lp::campaignState(copy),"Death/stand/respawn substep checkpoint diverged");
                }
                lp::Campaign::ActorScope view(game,id);auto& actor=game.actor(id);int remaining=game.duel.respawnTicks[id],actualState=remaining==0?0:remaining>60?60:84;
                auto animation=game.playerAnimation(0).upper;
                if(actualState!=state||actor.health!=life||actor.heat!=heat||actor.player.position.x!=x||actor.player.position.y!=y||actor.player.position.z!=z||
                    actor.inventory[0].rounds!=rounds0||actor.inventory[0].magazine!=mag0||actor.inventory[1].rounds!=rounds1||actor.inventory[1].magazine!=mag1||actor.grenades!=grenades||actor.activeSlot!=slot||game.duel.points[id]!=points||
                    (remaining>=58)!=(ignore!=0)||((state==60||state==84)&&(animation.action!=pose||static_cast<int>(animation.frame)!=poseFrame)))
                    throw std::runtime_error("Respawn differs mode "+std::to_string(mode)+" scenario "+std::to_string(scenario)+" frame "+std::to_string(frame)+" actor "+std::to_string(id)+" native="+lp::Json({actualState,actor.health,actor.heat,remaining,animation.action,animation.frame,actor.player.position.x,actor.player.position.z}).dump()+" source="+lp::Json({state,life,heat,pose,poseFrame,x,z}).dump());
                check(actor.controlTypeB&&actor.firstPerson&&actor.shots==17&&actor.hits==9,"Respawn discarded control preferences or session statistics");
                if(state==0)check(std::abs(actor.player.yaw-game.duel.yaws[id])<1e-6&&game.duel.combos[id]==combo&&game.duel.comboBonuses[id]==bank,"Respawn failed to restore facing or clear combo state");
            }++count;
        }
        check(count==600,"Incomplete original respawn trace");
        for(int id=0;id<2;id++)for(bool lethal:{false,true}){
            auto world=flat();lp::Mission source;source.life=1000;source.heat=0;source.weapons[0]={0,73};source.weapons[1].type=-1;
            lp::Campaign game;game.reset(source,world);game.enableDuel(world,{10000,0,0},0,90,false);game.duel.spawns[id]={5000,0,0};
            auto& target=game.actor(id);target.player.position=target.player.previous={0,0,0};target.health=0;target.grenades=3;
            auto resources=lp::Json({target.rounds,target.magazine,target.grenades});
            lp::CampaignInput controls;controls.forward=1;controls.held=lp::Attack;controls.pressed=lp::Pickup|lp::Grenade|lp::Anchor|lp::Reload;
            for(int tick=0;tick<55;tick++)game.tick(world,id==0?controls:lp::CampaignInput{},id==1?controls:lp::CampaignInput{});
            check(game.actor(id).health==1000&&game.duel.respawnTicks[id]==60&&game.actor(id).player.position.x==0&&lp::Json({game.actor(id).rounds,game.actor(id).magazine,game.actor(id).grenades})==resources,"Respawn input consumed resources, moved the body or lost health restoration");
            {lp::Campaign::ActorScope victim(game,id);game.damagePlayer(1000);}
            check(game.actor(id).health==1000&&game.duel.respawnTicks[id]==60,"Death transition callback lost original damage protection");
            for(int tick=0;tick<3;tick++)game.tick(world,{},{});
            {lp::Campaign::ActorScope victim(game,id);game.damagePlayer(lethal?1000:1);}
            check(game.duel.respawnTicks[id]==0&&game.actor(id).health==(lethal?0:999),"Get-up hit was ignored or failed to interrupt respawn");
            for(int tick=0;tick<115;tick++)game.tick(world,{},{});
            check(game.duel.respawnTicks[id]==0&&game.duel.deaths[id]==(lethal?2:1)&&game.actor(id).player.position.x==(lethal?5000:0),"Interrupted get-up teleported a survivor or failed a fresh death cycle");
        }
        auto before=lp::campaignState(games[0]);for(int variant=0;variant<3;variant++){
            auto bad=before;bad["duel"]["respawnTicks"][0]=variant==0?115:variant==1?80:40;if(variant==2)bad["actors"][0]["health"]=0;bool rejected=false;
            try{lp::restoreCampaignState(games[0],bad);}catch(const std::exception&){rejected=true;}check(rejected&&lp::campaignState(games[0])==before,"Invalid respawn countdown/health phase mutated the world");
        }
        std::cout<<count<<" original death/stand/respawn frames matched both actors / 3600 native updates and checkpoints; resources, pose, facing, immunity, repeat death, four input/get-up interruption and three atomic rejection cases passed\n";return 0;
    }
    if(argc==3&&std::string(argv[1])=="--post-reference"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original human post trace");std::string line;int count=0;
        std::array<lp::Campaign,2> games,baselines,resumed;lp::Campaign raceGame,raceBaseline,pairGame,pairBaseline;int raceFrames=0,pairFrames=0;
        while(std::getline(file,line)){
            if(line.starts_with("postPair,")){
                std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int scenario,first,start,delay,frame,pose,rising,returning,ascending,army,captures,p0,p1,h0,h1;
                check(static_cast<bool>(row>>tag>>scenario>>first>>start>>delay>>frame>>pose>>rising>>returning>>ascending>>army>>captures>>p0>>p1>>h0>>h1),"Malformed shared-world human post trace");
                auto world=flat();
                if(frame==0){lp::Mission source;source.life=1000;source.heat=500;source.yaw=180;source.weapons[0].type=source.weapons[1].type=-1;source.objects.push_back({1,0,1,0,0,{0,0,-100}});
                    pairGame.reset(source,world);pairGame.enableDuel(world,{0,0,0},0,90,false);pairGame.posts[0].active=start==24;pairGame.posts[0].raiseTicks=start*3;pairBaseline=pairGame;}
                for(int sub=0;sub<3;sub++){
                    std::array<lp::CampaignInput,2> input;for(int id=0;id<2;id++)if(sub==0&&frame==(id==first?0:delay))input[id].pressed=lp::Attack;
                    lp::Campaign copy;lp::decodeCampaignState(copy,lp::encodeCampaignState(pairGame));pairGame.tick(world,input[0],input[1]);copy.tick(world,input[0],input[1]);pairBaseline.tick(world,{},{});
                    check(lp::campaignState(pairGame)==lp::campaignState(copy),"Shared-world human post checkpoint changed activation order or reward");
                }
                const auto& post=pairGame.posts[0];
                if(post.raiseTicks!=pose*3||post.rising!=(rising!=0)||post.returning!=(returning!=0)||post.returnAscending!=(ascending!=0)||post.owner!=(army?army-1:-1)||post.captures!=captures||pairGame.duel.points[0]!=p0||pairGame.duel.points[1]!=p1||pairGame.actor(0).heat-pairBaseline.actor(0).heat!=h0||pairGame.actor(1).heat-pairBaseline.actor(1).heat!=h1)
                    throw std::runtime_error("Shared-world human post differs scenario "+std::to_string(scenario)+" frame "+std::to_string(frame)+" native="+lp::Json({post.raiseTicks,post.rising,post.returning,post.returnAscending,post.owner,post.captures,pairGame.duel.points[0],pairGame.duel.points[1],pairGame.actor(0).heat-pairBaseline.actor(0).heat,pairGame.actor(1).heat-pairBaseline.actor(1).heat}).dump()+" source="+lp::Json({pose*3,rising,returning,ascending,army,captures,p0,p1,h0,h1}).dump());
                ++pairFrames;continue;
            }
            if(line.starts_with("postRace,")){
                std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int scenario,start,signal,frame,state,pose,rising,returning,ascending,army,captures,points,heat;
                check(static_cast<bool>(row>>tag>>scenario>>start>>signal>>frame>>state>>pose>>rising>>returning>>ascending>>army>>captures>>points>>heat),"Malformed coupled post race trace");
                auto world=flat();
                if(frame==0){lp::Mission source;source.life=1000;source.heat=500;source.yaw=180;source.weapons[0].type=source.weapons[1].type=-1;source.objects.push_back({1,0,1,0,0,{0,0,-100}});
                    raceGame.reset(source,world);raceGame.enableDuel(world,{3000,0,0},0,90,false);raceGame.posts[0].owner=start==24?1:-1;raceGame.posts[0].active=start==24;raceGame.posts[0].raiseTicks=start*3;raceBaseline=raceGame;}
                for(int sub=0;sub<3;sub++){
                    if(frame==signal&&sub==0){raceGame.duel.training=true;raceGame.captureCpuPost(0);raceGame.duel.training=false;}
                    lp::Campaign copy;lp::decodeCampaignState(copy,lp::encodeCampaignState(raceGame));lp::CampaignInput input;if(frame==0&&sub==0)input.pressed=lp::Attack;
                    raceGame.tick(world,input,{});copy.tick(world,input,{});raceBaseline.tick(world,{},{});check(lp::campaignState(raceGame)==lp::campaignState(copy),"Coupled post race checkpoint changed signal order or return phase");
                }
                const auto& post=raceGame.posts[0];int actual=raceGame.postAction<0?0:raceGame.postActionTicks>=34?82:raceGame.postActionReturn?83:80;
                if(actual!=state||post.raiseTicks!=pose*3||post.rising!=(rising!=0)||post.returning!=(returning!=0)||post.returnAscending!=(ascending!=0)||post.owner!=(army?army-1:-1)||post.captures!=captures||raceGame.duel.points[0]!=points||raceGame.heat-raceBaseline.heat!=heat||raceGame.actor(1).heat!=raceBaseline.actor(1).heat)
                    throw std::runtime_error("Coupled post race differs scenario "+std::to_string(scenario)+" frame "+std::to_string(frame)+" native="+lp::Json({actual,post.raiseTicks,post.rising,post.returning,post.returnAscending,post.owner,post.captures,raceGame.duel.points[0],raceGame.heat-raceBaseline.heat}).dump()+" source="+lp::Json({state,pose*3,rising,returning,ascending,army,captures,points,heat}).dump());
                ++raceFrames;continue;
            }
            if(!line.starts_with("duelPost,"))continue;
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int scenario,frame,state,pose,rising,returning,army,captures,points,heat;
            check(static_cast<bool>(row>>tag>>scenario>>frame>>state>>pose>>rising>>returning>>army>>captures>>points>>heat),"Malformed original human post row");
            for(int id=0;id<2;id++){
                auto& game=games[id];auto& baseline=baselines[id];auto& copy=resumed[id];auto world=flat();
                if(frame==0){lp::Mission source;source.life=1000;source.heat=500;source.yaw=180;source.weapons[0].type=source.weapons[1].type=-1;source.objects.push_back({1,0,1,0,0,{0,0,-100}});
                    game.reset(source,world);game.enableDuel(world,{3000,0,0},0,90,false);
                    if(id==1){game.player.position=game.player.previous={3000,0,0};game.actor(1).player.position=game.actor(1).player.previous={0,0,0};}
                    game.posts[0].owner=scenario?1-id:-1;game.posts[0].active=scenario!=0;game.posts[0].raiseTicks=scenario?72:0;game.posts[0].captures=scenario==2?3:0;
                    baseline=game;
                }
                for(int tick=0;tick<3;tick++){
                    lp::CampaignInput input;input.pressed=frame==0&&tick==0?lp::Attack:0;
                    lp::decodeCampaignState(copy,lp::encodeCampaignState(game));
                    auto p0=id==0?input:lp::CampaignInput{},p1=id==1?input:lp::CampaignInput{};
                    game.tick(world,p0,p1);copy.tick(world,p0,p1);baseline.tick(world,{},{});
                    check(lp::campaignState(game)==lp::campaignState(copy),"Human post partial-step checkpoint diverged");
                }
                const auto& post=game.posts[0];int actualState=game.actor(id).postAction<0?0:game.actor(id).postActionTicks>=34?82:scenario?83:80;
                int expectedOwner=army==0?-1:army==1?id:1-id;
                if(actualState!=state||post.raiseTicks!=pose*3||post.rising!=(rising!=0)||post.returning!=(returning!=0)||post.owner!=expectedOwner||post.captures!=captures||game.duel.points[id]!=points||game.actor(id).heat-baseline.actor(id).heat!=heat)
                    throw std::runtime_error("Human post differs: scenario "+std::to_string(scenario)+" frame "+std::to_string(frame)+" actor "+std::to_string(id));
            }++count;
        }check(count==195&&raceFrames==2400&&pairFrames==4200,"Incomplete original human post/race trace");
        for(int id=0;id<2;id++)for(int interrupt:{20,50}){
            auto world=flat();lp::Mission source;source.life=1000;source.heat=500;source.yaw=180;source.weapons[0].type=source.weapons[1].type=-1;source.objects.push_back({1,0,1,0,0,{0,0,-100}});
            lp::Campaign game;game.reset(source,world);game.enableDuel(world,{3000,0,0},0,90,false);
            if(id==1){game.player.position=game.player.previous={3000,0,0};game.actor(1).player.position=game.actor(1).player.previous={0,0,0};}
            game.posts[0].owner=1-id;game.posts[0].active=true;game.posts[0].raiseTicks=72;auto baseline=game;
            for(int tick=1;tick<=180;tick++){
                lp::CampaignInput input;input.pressed=tick==1?lp::Attack:0;
                game.tick(world,id==0?input:lp::CampaignInput{},id==1?input:lp::CampaignInput{});baseline.tick(world,{},{});
                if(tick==interrupt){lp::Campaign::ActorScope player(game,id);game.damagePlayer(100);lp::Campaign::ActorScope control(baseline,id);baseline.damagePlayer(100);}
                if(tick==35){auto before=lp::campaignState(game),bad=before;bad["posts"][0]["returnOwner"]=2;bool rejected=false;
                    try{lp::restoreCampaignState(game,bad);}catch(const std::exception&){rejected=true;}check(rejected&&lp::campaignState(game)==before,"Invalid return owner was accepted or mutated the world");}
                for(const auto& cue:game.cues)check(cue.kind!=lp::Cue::DataPost&&!(cue.kind==lp::Cue::SourceEffect&&cue.weapon==4),"Return branch invented the auto-rise completion sound");
                game.cues.clear();baseline.cues.clear();
            }
            check(game.duel.points[id]==0,"Interrupted stand awarded capture points");
            check(game.posts[0].captures==(interrupt==50?1:0)&&game.posts[0].owner==(interrupt==50?id:1-id),"Interruption cancelled a committed return or committed an early one");
            check(game.actor(id).heat-baseline.actor(id).heat==(interrupt==50?200000:0),"Interrupted return lost or duplicated its heat reward");
        }
        for(int start:{0,72})for(int id=0;id<2;id++)for(int interrupt:{20,50}){
            auto world=flat();lp::Mission source;source.life=1000;source.heat=500;source.yaw=180;source.weapons[0].type=source.weapons[1].type=-1;source.objects.push_back({1,0,1,0,0,{0,0,-100}});
            lp::Campaign game;game.reset(source,world);game.enableDuel(world,{0,0,0},0,90,false);game.posts[0].active=start==72;game.posts[0].raiseTicks=start;auto baseline=game;
            for(int tick=1;tick<=220;tick++){
                lp::CampaignInput input;if(tick==1)input.pressed=lp::Attack;game.tick(world,input,input);baseline.tick(world,{},{});
                if(tick==1)check(game.actor(0).postAction==0&&game.actor(1).postAction==0&&game.posts[0].activator==-1,"Versus kneel invented an exclusive reservation or early reward owner");
                if(tick==interrupt){lp::Campaign::ActorScope victim(game,id);game.damagePlayer(100);lp::Campaign::ActorScope control(baseline,id);baseline.damagePlayer(100);}
                lp::Campaign copy;lp::decodeCampaignState(copy,lp::encodeCampaignState(game));check(lp::campaignState(game)==lp::campaignState(copy),"Overlapping interrupted post lost checkpoint state");
            }
            int owner=interrupt==20?1-id:1;
            check(game.posts[0].captures==1&&game.posts[0].owner==owner&&game.posts[0].activator==-1,"Overlapping interruption lost a committed capture or stole its owner");
            for(int actor=0;actor<2;actor++){
                check(game.duel.points[actor]==(actor==id?0:250),"Interrupted overlapping stand awarded missing or duplicate points");
                check(game.actor(actor).heat-baseline.actor(actor).heat==(actor==owner?200000:0),"Overlapping interruption lost or duplicated capture heat");
            }
        }
        {
            auto world=flat();lp::Mission source;source.life=1000;source.heat=500;source.yaw=180;source.weapons[0].type=source.weapons[1].type=-1;source.objects.push_back({1,0,1,0,0,{0,0,-100}});
            lp::Campaign campaign;campaign.reset(source,world);campaign.enableCoop(world);campaign.actor(1).player.position=campaign.actor(1).player.previous={0,0,0};
            campaign.tick(world,{0,0,0,lp::Attack},{0,0,0,lp::Attack});
            check(campaign.actor(0).postAction==0&&campaign.actor(1).postAction==-1&&campaign.posts[0].activator==0,"Versus overlap change removed campaign's shared-post reservation");
        }
        {
            auto before=lp::campaignState(raceGame);
            for(int variant=0;variant<5;variant++){
                auto bad=before;
                if(variant==0)bad["duel"]["pendingCpuPost"]=1;
                if(variant==1)bad["duel"]["pendingCpuPost"]=-2;
                if(variant==2)bad["actors"][0]["postActionReturn"]=true;
                if(variant==3){bad["posts"][0]["returning"]=false;bad["posts"][0]["returnAscending"]=true;}
                if(variant==4){bad["posts"][0]["returning"]=true;bad["posts"][0]["active"]=false;bad["posts"][0]["returnAscending"]=true;bad["posts"][0]["returnOwner"]=1;bad["posts"][0]["returnStart"]=72;bad["posts"][0]["returnTicks"]=3;}
                bool rejected=false;try{lp::restoreCampaignState(raceGame,bad);}catch(const std::exception&){rejected=true;}
                check(rejected&&lp::campaignState(raceGame)==before,"Malformed queued post/activation/return phase mutated the world");
            }
        }
        std::cout<<count<<" original human post frames matched both actors / 1170 native updates; "<<raceFrames<<" coupled player/CPU frames matched / 7200 native updates; "<<pairFrames<<" shared-world human/human frames matched / 12600 native updates; checkpoints, four single/eight overlap interruptions, campaign reservation and five atomic rejection fixtures passed\n";return 0;
    }
    // Neutral guardian shots must hit either player, regardless of post color.
    for(int target=0;target<2;target++)for(int postOwner=0;postOwner<2;postOwner++){
        lp::CollisionWorld empty;lp::Mission source;source.life=1000;source.heat=500;source.weapons[0].type=source.weapons[1].type=-1;
        source.objects.push_back({1,0,1,0,0,{10000,0,10000}});lp::Campaign neutral;neutral.reset(source,empty);neutral.enableDuel(empty,{5000,0,0},0,90,false);neutral.posts[0].owner=postOwner;
        neutral.projectiles.push_back({{0,150,-800},{0,150,-800},{0,0,4000},2,300,1,false,3,0,-1,-1});
        for(int tick=0;tick<8;tick++){for(int id=0;id<2;id++){auto& actor=neutral.actor(id);actor.player.position=actor.player.previous=id==target?lp::Vec3{}:lp::Vec3{10000,0,10000};actor.gravityUpper=actor.vehicleVerticalTicks=0;}
            neutral.tick(empty,{},{});}
        check(neutral.actor(target).damageTaken==300&&neutral.actor(target^1).damageTaken==0,"Post owner became immune to a neutral guardian projectile");
    }
    auto world=flat();lp::Mission mission;mission.life=1000;mission.heat=500;mission.yaw=180;mission.weapons={lp::MissionWeapon{0,600},lp::MissionWeapon{-1}};
    mission.objects.push_back({1,0,1,0,0,{0,0,-100}});
    lp::MissionEnemy guard;guard.type=23;guard.life=500;guard.enabled=1;guard.number=0;guard.position={0,0,-200};mission.enemies.push_back(guard);
    lp::Campaign game;game.reset(mission,world);game.enableDuel(world,{3000,0,0},0,90,false);
    {
        auto drops=game;
        {lp::Campaign::ActorScope shooter(drops,1);check(drops.damageEnemy(0,1000),"Cyclops did not drop T-ENG after guest kill");}
        check(drops.heatDrops.size()==1&&drops.actor(1).heatDrops.empty(),"Duel enemy drop was duplicated");
        auto position=drops.heatDrops[0].position;position.y=0;drops.heatDrops[0].position=position;
        drops.player.position=drops.player.previous={3000,0,0};
        drops.actor(1).player.position=drops.actor(1).player.previous=position;
        drops.tick(world,{},{});
        const int collected=drops.actor(1).lastHeatPickupTick;
        check(drops.heatDrops[0].collected&&collected==drops.ticks&&drops.lastHeatPickupTick<0,"Guest couldn't collect the shared drop");
        drops.player.position=position;drops.tick(world,{},{});
        check(drops.lastHeatPickupTick<0&&drops.actor(1).lastHeatPickupTick==collected,"Collected duel T-ENG was awarded twice");
    }
    check(game.nearbyPost()<0,"Live guard did not protect its post");check(game.enemies[0].guardState==2,"Cyclops did not retain original initially vulnerable state");
    game.enemies[0].guardState=0;check(!game.damageEnemy(0,1000),"Closed guard took damage");
    game.enemies[0].guardState=2;check(game.damageEnemy(0,1000)&&game.enemies[0].guardState==4,"Open guard did not enter recoverable down state");
    check(game.nearbyPost()==0&&game.duel.points[0]==10&&game.duel.combos[0]==1&&game.duel.comboPhases[0]==1,"Down guard did not release post or request the source combo update");
    game.tick(world,{0,0,0,lp::Attack},{});for(int i=0;i<120;i++)game.tick(world,{},{});
    check(game.posts[0].owner==0&&game.posts[0].captures==1&&game.duel.points[0]==260,"Post ownership/first capture score incorrect");
    game.actor(1).player.position=game.actor(1).player.previous={0,0,0};game.tick(world,{},lp::CampaignInput{0,0,0,lp::Attack});for(int i=0;i<180;i++)game.tick(world,{},{});
    check(game.posts[0].owner==1&&game.duel.points[0]==260&&game.duel.points[1]==300,"Retaking post changed earned points instead of the displayed penalty");
    {
        auto owned=game;owned.enemies[0].dead=false;owned.enemies[0].guardState=2;owned.enemies[0].health=500;
        owned.enemies[0].action=1200;owned.enemies[0].cyclops={};
        {lp::Campaign::ActorScope owner(owned,1);check(owned.damageEnemy(0,1)&&owned.enemies[0].health==499,"Post capture incorrectly made its guardian immune to the owner");}
        check(owned.damageEnemy(0,1)&&owned.enemies[0].health==498,"Neutral Cyclops rejected the other player's hit");
        lp::Campaign copy;lp::decodeCampaignState(copy,lp::encodeCampaignState(owned));
        check(copy.enemies[0].health==498&&copy.posts[0].owner==1,"Neutral guardian damage or post ownership was lost across checkpoint/replication");
    }
    game.health=0;game.lastAttacker=1;game.tick(world,{},{});check(game.duel.deaths[0]==1&&game.phase==lp::CampaignPhase::Playing,"Versus death incorrectly failed campaign");
    for(int i=0;i<114;i++)game.tick(world,{},{});check(game.duel.respawnTicks[0]==0&&game.health==1000&&game.player.position.x==game.duel.spawns[0].x,"Versus player failed to respawn at own spawn");
    for(int i=0;i<500;i++)game.tick(world,{},{});check(!game.enemies[0].dead&&game.enemies[0].guardState!=4,"Cyclops failed to recover");
    auto state=lp::campaignState(game);lp::Campaign replica;lp::restoreCampaignState(replica,state);check(lp::campaignState(replica)==state,"Duel snapshot lost rules/ownership/guard state");
    game.duel.limitTicks=game.ticks+1;game.tick(world,{},{});check(game.phase==lp::CampaignPhase::Success&&game.duel.winner==1&&!game.missionCompleted,"Duel timer/result contaminated campaign completion");
    game.tick(world,{0,0,0,0,lp::Confirm},{});check(game.phase==lp::CampaignPhase::Menu,"Duel result acknowledgement softlocked");
    if(argc>1){auto assets=std::filesystem::path(argv[1]);auto manifest=lp::readJson(assets/"manifest.json");auto arena=lp::loadArena(assets,manifest);
        auto collision=lp::CollisionWorld::decode(lp::readBinary(assets/lp::assetByKey(manifest.at("assets"),"stage.jar!/stage8Area1.elv").at("file").get<std::string>()));
        game.reset(arena.mission,collision);game.enableDuel(collision,arena.rivalSpawn,arena.rivalYaw,arena.timeLimit,true);
        for(int i=0;i<600;i++)game.tick(collision,{},{});
        check(game.duel.cpu.releases>0||game.actor(1).postAction>=0,"Original arena CPU rival did not perform a recovered action");
        std::cout<<"Original arena: map="<<arena.mission.map<<" enemies="<<arena.mission.enemies.size()<<" limit="<<arena.timeLimit<<" CPU shots="<<game.actor(1).shots<<'\n';}
    std::cout<<"Guard vulnerability/recovery, post capture/retake, independent rival, death/respawn, scores, snapshots, timer/results passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
