#include "campaign.hpp"
#include "state_codec.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cctype>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    lp::CollisionWorld world;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};floor.minimum={-10000,0,-10000};floor.maximum={10000,0,10000};world.layers[0].push_back(floor);
    lp::Mission mission;mission.life=1000;mission.heat=500;mission.yaw=180;mission.weapons={lp::MissionWeapon{0,600},lp::MissionWeapon{-1}};
    lp::Campaign game;game.reset(mission,world);game.reloadTicks=40;game.grenadeTicks=20;game.chargeTicks=15;
    game.damagePlayer(100,-1,lp::Vec3{0,0,-500});
    check(game.health==900&&game.hitReactionTicks==18&&game.hurtTicks==54&&game.playerAnimation(0).upper.action==24,"Front-light reaction timing/animation mismatch");
    check(!game.reloadTicks&&!game.grenadeTicks&&!game.chargeTicks,"Damage did not interrupt actions");
    game.damagePlayer(100);check(game.health==900,"Damage bypassed original immunity");
    for(int tick=0;tick<18;tick++)game.tick(world,{1,0,0,lp::Attack});
    check(game.player.position.z==0&&game.shots==0&&!game.hitReactionTicks,"Hurt state accepted movement/fire or did not end after six source frames");
    game.tick(world,{1,0,0,lp::Attack});check(game.player.position.z<0&&game.shots==1,"Hurt state never released input");
    game.hurtTicks=0;game.damagePlayer(100,-1,lp::Vec3{0,0,500},true);
    check(game.hitReactionTicks==75&&game.hurtTicks==144&&game.playerAnimation(0).upper.action==29,"Rear knockdown timing/animation mismatch");
    game.hurtTicks=0;game.damagePlayer(100,-1,lp::Vec3{0,0,-500},true);
    check(game.hurtTicks==114&&game.playerAnimation(0).upper.action==28,"Front knockdown did not retain separate immunity duration");
    if(argc>=3&&std::string(argv[1])=="--hurt-cycle"){
        std::ifstream input(argv[2]);check(input.good(),"Missing original coupled hurt trace");std::string line;int frames=0,contacts=0,checkpoints=0,vitals=0,audits=0;std::array<lp::Campaign,2> cycles;
        while(std::getline(input,line)){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;row>>tag;
            if(tag=="contactVectorAudit"){
                int classes,reads,writes,reflection;check(static_cast<bool>(row>>classes>>reads>>writes>>reflection)&&classes==79&&reads==1&&writes==1&&reflection==0,"Original suit contact vector is no longer immutable zero");++audits;
            }else if(tag=="hurtCycle"){
                int initial,frame,state,stateFrame,action,animFrame,immune,anchor,next,remaining,special;
                check(static_cast<bool>(row>>initial>>frame>>state>>stateFrame>>action>>animFrame>>immune>>anchor>>next>>remaining>>special),"Malformed original hurt chronology");
                for(int id=0;id<2;id++){
                    auto& cycle=cycles[id];if(!frame){cycle.reset(mission,world);cycle.enableCoop(world);lp::Campaign::ActorScope victim(cycle,id);
                        cycle.damagePlayer(100,-1,lp::Vec3{0,0,initial==40||initial==42?500.:-500.},initial==32||initial==42);}
                    {lp::Campaign::ActorScope victim(cycle,id);auto pose=cycle.playerAnimation(0).upper;
                        check((cycle.hurtTicks>0)==(immune!=0),"Coupled original hurt immunity differs");
                        check((cycle.hitReactionTicks>0)==(state!=0)&&pose.action==action&&(state==0||pose.frame==animFrame),"Coupled original hurt state/pose differs");
                        check(!cycle.anchorTicks&&!cycle.anchorConnected&&!anchor,"Hurt state retained an enabled anchor");
                    }
                    lp::Campaign controls;lp::decodeCampaignState(controls,lp::encodeCampaignState(cycle));auto before=controls.actor(id).player.position;
                    lp::CampaignInput request{1,0,0,lp::Attack};controls.tick(world,id?lp::CampaignInput{}:request,id?request:lp::CampaignInput{});
                    check((controls.actor(id).shots==0)==(state!=0)&&(controls.actor(id).player.position.z==before.z)==(state!=0),"Hurt control lock did not release at original state boundary");
                    for(int part=0;part<3;part++){
                        lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(cycle));cycle.tick(world,{},{});restored.tick(world,{},{});
                        check(lp::campaignState(cycle)==lp::campaignState(restored),"Partial hurt recovery changed across checkpoint");++checkpoints;
                    }
                }++frames;
            }else if(tag=="contactDamage"){
                int state,heavy,life,damage,result;float yaw,x,z;
                check(static_cast<bool>(row>>state>>yaw>>heavy>>x>>z>>life>>damage>>result),"Malformed original contact damage row");
                for(int id=0;id<2;id++){
                    lp::Campaign contact;contact.reset(mission,world);contact.enableDuel(world,{2000,0,0},0,90,false);contact.actor(id).player.position={};contact.actor(id).player.yaw=yaw*3.141592653589793/180;
                    if(state==84)contact.duel.respawnTicks[id]=20;
                    lp::Campaign::ActorScope victim(contact,id);contact.damagePlayerContact(100,{x,0,z},heavy!=0);
                    int actual=contact.hitReactionTicks?(contact.hitReactionAction==24?30:contact.hitReactionAction==25?40:contact.hitReactionAction==28?32:42):state;
                    if(contact.health!=life||contact.damageTaken!=damage||actual!=result)throw std::runtime_error("Original contact direction/get-up policy differs: "+line+" native="+std::to_string(actual));
                }++contacts;
            }else if(tag=="vitalContact"){
                int kind,initial,position,life,result;float yaw,x,z;check(static_cast<bool>(row>>kind>>initial>>position>>yaw>>x>>z>>life>>result),"Malformed original suit contact row");
                for(int id=0;id<2;id++)for(int type=0;type<2;type++){
                    auto source=mission;lp::MissionVehicle suit;suit.type=type;suit.life=initial;suit.heat=100;source.vehicles.push_back(suit);
                    lp::Campaign contact;contact.reset(source,world);contact.enableCoop(world);contact.actor(id).player.position={double(position),0,-double(position)};contact.actor(id).player.yaw=yaw*3.141592653589793/180;
                    contact.actor(id).mountedVehicle=0;contact.vehicles[0].owner=id;lp::Campaign::ActorScope victim(contact,id);
                    int amount=kind==0?100:kind==1?200:kind==2?800:kind==3?300:750;contact.damagePlayerContact(amount,{x,0,z},kind==2||kind==4);
                    if(contact.vehicles[0].health!=life||contact.hitReactionAction!=result||contact.health!=1000||contact.damageTaken!=0)throw std::runtime_error("Original suit contact differs: "+line+" native="+std::to_string(contact.vehicles[0].health)+","+std::to_string(contact.hitReactionAction)+","+std::to_string(contact.health)+","+std::to_string(contact.damageTaken));
                }++vitals;
            }
        }
        check(frames==216&&contacts==144&&checkpoints==1296&&vitals==720&&audits==1,"Incomplete coupled hurt/contact trace");
        for(int id=0;id<2;id++){
            lp::Campaign contact;contact.reset(mission,world);contact.enableDuel(world,{2000,0,0},0,90,false);contact.duel.respawnTicks[id]=20;
            {lp::Campaign::ActorScope victim(contact,id);contact.damagePlayerContact(100,{});check(contact.health==1000&&contact.cues.empty(),"Get-up contact changed resources or emitted damage audio");
                contact.damagePlayer(100);check(contact.health==900&&contact.duel.respawnTicks[id]==0&&contact.hitReactionTicks>0,"Contact protection incorrectly blocked projectiles during get-up");}
        }
        check(argc>=4,"Suit contact integration requires packaged hit tracks");auto assets=std::filesystem::path(argv[3]);auto manifest=lp::readJson(assets/"manifest.json");
        for(int id=0;id<2;id++)for(bool heavy:{false,true})for(bool authored:{false,true}){
            auto source=mission;lp::MissionVehicle suit;suit.life=1000;suit.heat=100;source.vehicles.push_back(suit);lp::MissionEnemy mantis;mantis.type=11;mantis.life=1000;mantis.enabled=1;mantis.power[0]=7;mantis.power[1]=9;mantis.position={0,0,100};source.enemies.push_back(mantis);
            lp::Campaign contact;contact.reset(source,world);contact.enableCoop(world);contact.actor(id).player.position={};contact.actor(1-id).player.position={2000,0,2000};contact.actor(id).mountedVehicle=0;contact.vehicles[0].owner=id;
            auto& enemy=contact.enemies[0];enemy.action=heavy?205:204;enemy.mantis.motion.substep=1;enemy.mantis.motion.poseFrame=heavy?10:0;enemy.mantis.motion.from=enemy.mantis.motion.target=enemy.position;
            if(authored)contact.hitTracks.load(assets,manifest,11);
            contact.tick(world,{},{});check(contact.vehicles[0].health==(heavy?200:800),"Mantis live fallback/authored contact used on-foot power against a suit");
        }
        std::cout<<frames<<" original hurt callbacks for both actors, "<<contacts<<" original contact/get-up cases, "<<vitals<<" suit cases, "<<checkpoints<<" partial checkpoints, eight Mantis live contact bindings and separate direct-hit interruption passed\n";
    }else if(argc>=3&&std::string(argv[1])=="--original-requests"){
        std::ifstream input(argv[2]);check(input.good(),"Missing original held-action request trace");std::string line;int compared=0;
        while(std::getline(input,line))if(line.starts_with("playerRequest,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int mode,state,held,ground,ammo,flag,result,anchor;
            check(static_cast<bool>(row>>tag>>mode>>state>>held>>ground>>ammo>>flag>>result>>anchor),"Malformed original request row");
            auto source=mission;source.scoring[3]=flag;source.grenades=ammo;game.reset(source,world);game.player.grounded=ground!=0;
            if(!ground)game.player.position.y=game.player.previous.y=1000;
            if(state==13)game.grenadeTicks=12;
            if(state==70){game.anchorTicks=2;game.anchorPhase=lp::AnchorPhase::Windup;}
            std::uint32_t actions=((held&1)?lp::Anchor:0)|((held&2)?lp::Grenade:0);
            game.tick(world,{0,0,0,actions});
            if((game.anchorTicks>0)!=(anchor!=0)||(game.grenadeTicks>0)!=(result==13)||game.grenades!=ammo)
                throw std::runtime_error("Held-action selection differs from untouched original: "+line);
            ++compared;
        }check(compared==144,"Incomplete original held-action request samples");std::cout<<compared<<" original held-key request selections matched\n";
        if(argc>=4){std::filesystem::path assets=argv[3];auto manifest=lp::readJson(assets/"manifest.json");int count=0,disabled=0;
            for(int chapter=1;chapter<=8;chapter++)for(int number=1;number<=6;number++){
                auto key="mission.jar!/mis_"+std::to_string(chapter)+"_"+std::to_string(number)+".mdt";
                auto entry=std::find_if(manifest["assets"].begin(),manifest["assets"].end(),[&](const auto& value){return value["key"]==key;});
                if(entry==manifest["assets"].end())continue;
                auto bytes=lp::readBinary(assets/(*entry)["file"].template get<std::string>());auto decoded=lp::Mission::decode(bytes);
                check(decoded.canAnchor()==((bytes.at(42)*256+bytes.at(43))==1),"Decoded anchor flag differs from original MDT header");
                check(decoded.canAnchor()==(chapter!=2),"Unexpected campaign anchor restriction");++count;if(!decoded.canAnchor())++disabled;
            }check(count==36&&disabled==3,"Incomplete authored anchor-flag inventory");std::cout<<count<<" campaign anchor flags decoded; "<<disabled<<" restrictions retained\n";
        }
    }else if(argc>1){std::ifstream input(argv[1]);check(input.good(),"Missing original player reaction trace");std::string line;int compared=0;
        while(std::getline(input,line))if(line.starts_with("playerReaction,")&&line.size()>15&&std::isdigit(static_cast<unsigned char>(line[15]))){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int state,frame,animation,animationFrame;
            check(static_cast<bool>(row>>tag>>state>>frame>>animation>>animationFrame),"Malformed original reaction sample");
            int duration=state==30||state==40?18:state==60?57:75;game.health=state==60?0:1000;
            game.hitReactionAction=state==30?24:state==40?25:state==32?28:state==42?29:34;game.hitReactionTicks=duration-frame*3;
            auto pose=game.playerAnimation(0).upper;check(pose.action==animation&&pose.frame==animationFrame,"Player damage/death pose differs from untouched original method");++compared;
        }check(compared==81,"Incomplete original player reaction samples");std::cout<<compared<<" original player damage/death poses matched\n";
    }
    game.reset(mission,world);game.enableCoop(world);game.damagePlayer(2000);check(game.playerAnimation(0).upper.frame==0,"Death animation jumped to its final pose");
    for(int tick=0;tick<27;tick++)game.tick(world,{},{});
    check(game.health==0&&game.playerAnimation(0).upper.action==34&&game.playerAnimation(0).upper.frame==9,"Downed death animation did not progress independently of surviving partner");
    for(int tick=0;tick<90;tick++)game.tick(world,{},{});check(game.playerAnimation(0).upper.frame==18,"Downed death pose did not remain settled");
    mission.grenades=10;mission.weapons[1]={1,10};
    mission.objects.push_back({1,100,1,0,0,{0,0,-100}});game.reset(mission,world);
    game.tick(world,{0,0,0,lp::Attack,lp::Attack|lp::Anchor|lp::Grenade|lp::Pickup|lp::Reload});
    check(game.postAction==0&&!game.anchorTicks&&!game.grenadeTicks&&game.grenades==10&&!game.shots,"Post activation did not win simultaneous action requests");
    mission.objects.clear();game.reset(mission,world);game.magazine=1;
    game.tick(world,{0,0,0,lp::Attack,lp::Reload|lp::Pickup|lp::Anchor|lp::Grenade});
    check(game.reloadTicks==lp::footReloadTicks&&game.activeSlot==0&&!game.anchorTicks&&!game.grenadeTicks&&!game.shots,"Reload priority did not block lower-priority requests");
    game.tick(world,{0,0,0,lp::Attack,lp::Pickup|lp::Anchor|lp::Grenade});
    check(game.reloadTicks==lp::footReloadTicks-1&&game.activeSlot==0&&!game.anchorTicks&&!game.grenadeTicks&&!game.shots,"Committed reload accepted an interrupting action");
    game.reset(mission,world);game.magazine=0;game.tick(world,{0,0,0,0,lp::Anchor});
    check(game.reloadTicks==lp::footReloadTicks&&!game.anchorTicks,"Empty magazine did not take priority over anchor");
    game.reset(mission,world);game.tick(world,{0,0,0,lp::Attack,lp::Pickup|lp::Anchor|lp::Grenade});
    check(game.activeSlot==0&&game.pendingSwap==1&&game.pickupTicks==15&&!game.shots&&!game.anchorTicks&&!game.grenadeTicks,"Pickup/swap request did not take priority over anchor and fire");
    game.reset(mission,world);game.tick(world,{0,0,0,lp::Attack,lp::Anchor|lp::Grenade});
    check(game.anchorTicks&&!game.shots&&!game.grenadeTicks&&game.grenades==10,"Anchor did not take priority over grenade and gunfire");
    game.reset(mission,world);game.tick(world,{0,0,0,lp::Attack,lp::Grenade});
    check(game.grenadeTicks==38&&game.grenades==10&&game.projectiles.empty()&&!game.shots,"Grenade windup consumed ammo or allowed simultaneous gunfire");
    game.reset(mission,world);game.player.grounded=false;game.player.position.y=1000;game.tick(world,{0,0,0,0,lp::Grenade});
    check(!game.grenadeTicks&&game.grenades==10,"Airborne player threw a grenade despite source ground requirement");
    game.reset(mission,world);game.inventory[1].type=-1;game.tick(world,{0,0,0,lp::Attack,lp::Pickup});
    check(game.shots==1&&!game.pickupTicks,"Unavailable pickup consumed a valid fire action");
    game.reset(mission,world);game.enableCoop(world);game.magazine=0;game.actor(1).health=0;game.actor(1).player.position=game.player.position;
    game.tick(world,{0,0,0,lp::Attack,lp::Pickup},{});
    check(game.actor(1).health==mission.life&&game.actor(1).heat==300000&&game.reviveTicks==66&&!game.reloadTicks&&!game.shots,"Automatic reload consumed native one-press revival");
    mission.life=50;game.reset(mission,world);check(game.health==50,"Low-health mission initialization was changed");
    for(int tick=0;tick<200;tick++)game.tick(world,{});
    check(game.health==lp::PlayerState::maximumHealth,"Mission initial HP was incorrectly used as regeneration maximum");
    game.reset(mission,world);game.enableCoop(world);game.actor(1).health=0;game.actor(1).player.position=game.player.position;
    game.actor(1).player.quickTurnState.request(game.actor(1).player.yaw,false);game.tick(world,{0,0,0,0,lp::Pickup},{});
    check(game.actor(1).health==lp::PlayerState::maximumHealth,"Low initial-HP mission revived partner to partial instead of full health");
    check(!game.actor(1).player.quickTurnState.active,"Revival retained a dead player's unfinished turn");
    game.reset(mission,world);double facing=game.player.yaw;game.tick(world,{0,0,0,0,lp::QuickTurn});
    check(game.player.previousYaw==facing&&std::abs(game.player.yaw-facing+48*3.141592653589793/180)<1e-8,"Quick turn did not advance a real intermediate 30-Hz pose");
    check(std::abs(lp::interpolateAngle(game.player.previousYaw,game.player.yaw,.25)-facing+12*3.141592653589793/180)<1e-8,"Quick turn cannot render an intermediate heading");
    for(int tick=1;tick<9;tick++){game.tick(world,{});if(tick==2)check(std::abs(game.player.yaw-facing+144*3.141592653589793/180)<1e-8,"First recovered quick-turn endpoint differs");
        if(tick==5)check(std::abs(game.player.yaw-facing+172*3.141592653589793/180)<1e-8,"Second recovered quick-turn endpoint differs");}
    check(!game.player.quickTurnState.active&&std::abs(game.player.yaw-facing+3.141592653589793)<1e-8,"Quick turn did not settle after three source updates");
    {auto source=mission;source.life=1000;source.weapons={lp::MissionWeapon{0,80},lp::MissionWeapon{1,5}};
        for(int elapsed:{3,6}){game.reset(source,world);game.tick(world,{0,0,0,0,lp::Pickup});
            for(int i=0;i<elapsed;i++)game.tick(world,{});check(game.activeSlot==(elapsed<6?0:1),"Swap event did not occur at six 30-Hz steps");
            game.damagePlayer(100);check(game.pendingSwap==-1&&game.pickupTicks==0,"Damage retained a scheduled swap event");
            for(int i=0;i<30;i++)game.tick(world,{});check(game.activeSlot==(elapsed<6?0:1),"Interrupted swap fired late or rolled back an already committed weapon");}
        source.weapons[0].rounds=0;game.reset(source,world);game.tick(world,{0,0,0,0,lp::Pickup});
        for(int i=0;i<6;i++)game.tick(world,{});check(game.activeSlot==1&&game.inventory[0].type==-1,"Swap did not disable the spent original ammunition weapon");
        source.weapons[0]={2,1000};source.grenades=1;
        for(auto action:{lp::Pickup,lp::Anchor,lp::Grenade}){game.reset(source,world);for(int i=0;i<15;i++)game.tick(world,{0,0,0,lp::Attack});
            check(game.chargeTicks==15,"Energy interruption fixture never charged");game.tick(world,{0,0,0,lp::Attack,action});
            check(game.chargeTicks==0&&game.shots==0,"Higher-priority action released an unintended charged shot");
            if(action==lp::Pickup)check(game.pendingSwap==1&&game.weaponType==2,"Swap no longer defers its weapon change");
            if(action==lp::Anchor)check(game.anchorTicks>0,"Accepted anchor disappeared while canceling charge");
            if(action==lp::Grenade)check(game.grenades==1&&game.grenadeTicks>0,"Accepted grenade windup disappeared or consumed ammo while canceling charge");
        }
        game.reset(source,world);for(int i=0;i<15;i++)game.tick(world,{0,0,0,lp::Attack});game.player.grounded=false;
        game.tick(world,{0,0,0,lp::Attack,lp::Anchor});check(game.chargeTicks==16&&!game.anchorTicks&&!game.shots,"Unavailable airborne anchor consumed the current charge");
    }
    {auto source=mission;source.life=1000;source.heat=1000;source.weapons={lp::MissionWeapon{0,600},lp::MissionWeapon{1,10}};source.grenades=3;
        game.reset(source,world);game.tick(world,{0,0,0,lp::Grenade});check(game.grenades==3&&game.grenadeTicks==38,"Held-only grenade windup never started");
        for(int i=0;i<38;i++)game.tick(world,{0,0,0,lp::Grenade});check(game.grenades==2&&!game.grenadeTicks,"Held grenade bypassed its 13-source-frame throw lock");
        game.tick(world,{0,0,0,lp::Grenade});check(game.grenades==2&&game.grenadeTicks==38,"Held grenade did not retry at the end of its throw lock");
        for(int i=0;i<39;i++)game.tick(world,{0,0,0,lp::Grenade});check(game.grenades==1&&game.grenadeTicks==38,"Holding grenade did not repeat without another press");
        for(int i=0;i<12;i++)game.tick(world,{0,0,0,lp::Grenade});check(game.grenades==0,"Final held grenade did not commit ammunition at release");
        game.reset(source,world);game.hitReactionTicks=3;for(int i=0;i<3;i++)game.tick(world,{0,0,0,lp::Grenade});
        check(game.grenades==3,"Held request bypassed hurt lock");game.tick(world,{0,0,0,lp::Grenade});check(game.grenades==3&&game.grenadeTicks==38,"Held request was lost after hurt recovery");
        game.reset(source,world);game.hitReactionTicks=3;game.tick(world,{0,0,0,lp::Grenade});for(int i=0;i<5;i++)game.tick(world,{});
        check(game.grenades==3,"Released request was queued past an action lock");
        game.reset(source,world);int launches=0;for(int i=0;i<80;i++){game.tick(world,{0,0,0,lp::Anchor});if(game.anchorTicks==2)++launches;}
        check(launches>=2,"Held anchor did not retry after unhooked recovery");
        game.reset(source,world);game.tick(world,{0,0,0,lp::Pickup|lp::Reload|lp::QuickTurn});
        check(!game.pickupTicks&&!game.reloadTicks&&!game.player.quickTurnState.active,"Edge-only actions became continuous requests");
        game.reset(source,world);game.player.grounded=false;game.player.position.y=1;
        game.vehicleVerticalTicks=2;game.vehicleVerticalStep=-1;game.vehicleVerticalTarget=0;game.vehicleVerticalGrounded=true;
        game.tick(world,{0,0,0,lp::Attack|lp::Grenade});
        check(game.player.grounded&&game.shots==1&&game.grenades==3,"Landing admitted grenade and gun after resolving airborne action priority");
        source.weapons[0]={2,1000};source.scoring[3]=0;game.reset(source,world);
        for(int i=0;i<15;i++)game.tick(world,{0,0,0,lp::Attack});auto position=game.player.position;auto facing=game.player.yaw;
        game.tick(world,{1,1,1,lp::Anchor|lp::Grenade});
        check(!game.anchorTicks&&!game.grenadeTicks&&game.grenades==3&&game.chargeTicks==15&&!game.shots,"Disabled anchor fell through to grenade or released a retained charge");
        check(std::hypot(position.x-game.player.position.x,position.y-game.player.position.y,position.z-game.player.position.z)<1e-8&&facing==game.player.yaw,"Disabled anchor fell through to movement");
        game.tick(world,{});check(game.chargeTicks==0&&game.shots==1,"Disabled anchor lost a retained charge instead of deferring its release");
        source.scoring[3]=2;game.reset(source,world);game.tick(world,{0,0,0,lp::Anchor});check(!game.anchorTicks,"Non-one anchor flag was accepted");
        source.scoring[3]=1;game.reset(source,world);game.enableCoop(world);
        game.tick(world,{0,0,0,lp::Grenade},{0,0,0,lp::Anchor});
        check(game.actor(0).grenades==3&&game.actor(0).grenadeTicks==38&&game.actor(1).anchorTicks>0,"Co-op held requests did not remain independent");
    }
    std::cout<<"Player reactions, action priority, held requests, mission anchor flags and edge-only controls passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
