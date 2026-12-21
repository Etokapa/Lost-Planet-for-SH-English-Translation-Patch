#include "campaign.hpp"
#include "source_collision.hpp"
#include "auto_aim.hpp"
#include "player_shot.hpp"
#include "state_codec.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cmath>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc==3&&std::string(argv[1])=="--player-blast"){
        std::ifstream input(argv[2]);check(input.good(),"Missing original player blast trace");std::string line;int cases=0,contexts=0;
        while(std::getline(input,line))if(line.starts_with("playerBlast,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int method,owner,mounted,life,gate,hp,suitHp,damage,state;float yaw;lp::Vec3 position,origin;
            check(static_cast<bool>(row>>tag>>method>>owner>>mounted>>life>>yaw>>gate>>position.x>>position.y>>position.z>>origin.x>>origin.y>>origin.z>>hp>>suitHp>>damage>>state),"Malformed original player blast row");
            for(int id=0;id<2;id++)for(int type=0;type<2;type++){
                lp::Mission mission;mission.life=mounted?731:life;mission.heat=1000;
                lp::MissionVehicle suit;suit.type=type;suit.life=life;suit.heat=1000;mission.vehicles.push_back(suit);
                lp::Campaign game;lp::CollisionWorld world;game.reset(mission,world);game.enableCoop(world);auto& actor=game.actor(id);actor.player.position=position;actor.player.yaw=yaw*3.141592653589793/180;actor.hurtTicks=gate?1:0;
                if(mounted){actor.mountedVehicle=0;game.vehicles[0].owner=id;}
                {lp::Campaign::ActorScope view(game,id);game.damagePlayerBlast(origin,owner==0?id:-1,method==2);}
                bool hit=mounted?game.vehicles[0].health!=life:actor.health!=life;int actual=mounted?(hit?actor.hitReactionAction:1000):hit?(actor.health<=0?60:actor.hitReactionAction==28?32:42):0;
                if(actor.health!=hp||game.vehicles[0].health!=suitHp||actor.damageTaken!=damage||actual!=state)
                    throw std::runtime_error("Original player blast differs: "+line+" native="+lp::Json({actor.health,game.vehicles[0].health,actor.damageTaken,actual}).dump());
                check((hit?actor.hudHitTick==0&&actor.hudLifeBeforeHit==life&&actor.hudHitVehicle==(mounted?0:-1):actor.hudHitTick==-1)&&
                      (!mounted||actor.lifeSubTicks==0),"LIFE trail did not capture the right meter, or changed suit ejection timing");
                ++contexts;
            }++cases;
        }
        check(cases==8064&&contexts==32256,"Incomplete original player blast comparison");std::cout<<cases<<" original player blast cases / "<<contexts<<" native actor/suit contexts matched\n";return 0;
    }
    {
        lp::CollisionWorld world;lp::Campaign game;game.coop=true;game.duel.enabled=true;
        game.player.position={0,0,0};game.actor(1).player.position={100,0,-1500};
        auto close=[](lp::Vec3 a,lp::Vec3 b){return std::abs(a.x-b.x)<1e-5&&std::abs(a.y-b.y)<1e-5&&std::abs(a.z-b.z)<1e-5;};
        for(bool mounted:{false,true}){
            auto aim=game.aimSolution(world,game.player.position,0,0,mounted);
            check(aim.locked&&aim.rival&&close(aim.point,{100,200,-1500}),"Versus reticle and firing ray disagree on rival target");
            game.manualAim=true;auto manual=game.aimSolution(world,game.player.position,0,.3,mounted);
            check(!manual.locked&&!manual.rival,"Manual aim retained a rival lock");game.manualAim=false;
            game.actor(1).health=0;check(!game.aimSolution(world,game.player.position,0,0,mounted).rival,"Dead rival was targeted");game.actor(1).health=1000;
        }
        game.target=0;game.autoAim.current=0;game.autoAim.slots[0]={true,false,0,0,{20,180,-500},500};
        auto nearEnemy=game.aimSolution(world,game.player.position,0,0,false);
        check(nearEnemy.locked&&!nearEnemy.rival&&close(nearEnemy.point,{20,180,-500}),"Farther rival displaced a nearer enemy lock");
        game.autoAim.slots[0].position.z=-2500;check(game.aimSolution(world,game.player.position,0,0,false).rival,"Nearer rival did not replace farther enemy lock");
        game.target=-1;game.actor(1).player.position={1000,0,0};check(!game.aimSolution(world,game.player.position,0,0,false).rival,"Rival outside aim cone was locked");
        game.actor(1).player.position={0,0,-4096};check(!game.aimSolution(world,game.player.position,0,0,false).rival,"Rival at exclusive range limit was locked");
        game.actor(1).player.position={0,0,-1500};
        lp::CollisionTriangle wall;wall.vertices={lp::Vec3{-2000,-2000,-600},lp::Vec3{2000,-2000,-600},lp::Vec3{0,3000,-600}};
        wall.expanded=wall.vertices;wall.minimum={-2000,-2000,-600};wall.maximum={2000,3000,-600};wall.normal={0,0,4096};world.layers[2].push_back(wall);
        check(!game.aimSolution(world,game.player.position,0,0,false).rival,"Rival through world obstruction was locked");
        world.layers[2].clear();game.player.position={100,0,1500};game.actor(1).player.position={0,0,0};
        {lp::Campaign::ActorScope view(game,1);auto aim=game.aimSolution(world,game.player.position,3.141592653589793,0,false);
            check(aim.rival&&close(aim.point,{100,200,1500}),"Guest aim used host instead of viewed actor ownership");}
        std::cout<<"Shared HUD/foot/suit aiming: rival cone/range/obstruction, nearest enemy, manual/dead targets and actor ownership passed\n";
    }
    {
        constexpr double pi=3.141592653589793;
        auto close=[](lp::Vec3 a,lp::Vec3 b){return std::abs(a.x-b.x)<1e-5&&std::abs(a.y-b.y)<1e-5&&std::abs(a.z-b.z)<1e-5;};
        const lp::Vec3 offsets[]{{0,150,-100},{71,150,-71},{100,150,0},{71,150,71},
                                 {0,150,100},{-71,150,71},{-100,150,0},{-71,150,-71}};
        for(int i=0;i<8;++i){
            const lp::Vec3 root{13.5,-20.25,340.75};const auto& d=offsets[i];
            check(close(lp::playerFootMuzzle(root,pi*i/4),{root.x+d.x,root.y+d.y,root.z+d.z}),
                  "On-foot source muzzle lost root, reflected Z or quantized yaw");
        }
        lp::CollisionWorld stage;lp::Mission gun;gun.life=1000;gun.heat=500;gun.weapons={lp::MissionWeapon{0,600},lp::MissionWeapon{-1}};
        lp::Campaign firing;firing.reset(gun,stage);firing.enableCoop(stage);
        firing.actor(1).player.position={900,0,700};
        firing.tick(stage,{0,0,0,lp::Attack,0},{0,0,0,lp::Attack,0});
        check(firing.projectiles.size()==2,"Two ordinary fire inputs did not create independent shots");
        for(int id=0;id<2;id++){
            auto flash=std::find_if(firing.effects.active.begin(),firing.effects.active.end(),[&](const auto& effect){return effect.footActor==id;});
            const auto& actor=firing.actor(id);
            check(flash!=firing.effects.active.end()&&flash->kind==lp::EffectKind::MachineMuzzle&&
                  close(flash->position,lp::playerFootMuzzle(actor.player.position,actor.player.yaw+actor.cameraYawOffset)),
                  "Foot flash did not use its own firing actor's root/yaw");
            auto shot=std::find_if(firing.projectiles.begin(),firing.projectiles.end(),[&](const auto& projectile){return projectile.owner==id;});
            check(shot!=firing.projectiles.end()&&!close(shot->previous,flash->position),"Visible flash moved the collision ray origin");
        }
    }
    {
        lp::CollisionWorld stage;lp::CollisionTriangle floor;
        floor.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};
        floor.minimum={-10000,0,-10000};floor.maximum={10000,0,10000};stage.layers[0].push_back(floor);
        lp::Mission source;source.life=1000;source.heat=500;source.weapons={lp::MissionWeapon{2},lp::MissionWeapon{-1}};
        lp::Campaign game;game.reset(source,stage);game.enableCoop(stage);
        lp::CampaignInput hold{0,0,0,lp::Attack,0};
        for(int i=0;i<47;i++)game.tick(stage,hold,{});
        check(game.chargeTicks==47&&lp::energyChargeValue(game.chargeTicks)==16&&game.firing&&game.shots==0&&game.actor(1).chargeTicks==0,
              "Charge glow fired early, was not visible at the critical pulse, or leaked to the guest");
        lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(game));
        for(int i=47;i<316;i++){
            game.tick(stage,hold,hold);restored.tick(stage,hold,hold);
            check(game.energyChargePhase==i%12&&game.actor(1).energyChargePhase==(i-47)%12,
                  "Actor-owned energy charge animation stalled or changed phase at its cap");
        }
        check(game.chargeTicks==300&&game.actor(1).chargeTicks==269&&lp::campaignState(restored)==lp::campaignState(game),
              "Replicated charge/cycle did not resume exactly");
        game.tick(stage,{},hold);restored.tick(stage,{},hold);
        auto released=std::find_if(game.effects.active.begin(),game.effects.active.end(),[](const auto& effect){return effect.footActor==0&&effect.kind==lp::EffectKind::EnergyMuzzle;});
        check(game.chargeTicks==0&&!game.firing&&game.shots==1&&game.actor(1).shots==0&&game.actor(1).chargeTicks==270&&
              released!=game.effects.active.end()&&released->age==0&&lp::campaignState(restored)==lp::campaignState(game),
              "Release failed to replace the glow with a single independent shot");
        check(game.projectiles.size()==1&&game.projectiles.front().charge==300,"Visual clock changed authoritative projectile charge");
    }
    {
        lp::CollisionWorld stage;lp::Mission source;source.life=1000;source.heat=500;source.spawn={0,0,3000};
        lp::MissionEnemy generator;generator.enabled=1;generator.type=12;generator.life=5000;
        source.enemies.push_back(generator);generator.position.x=1000;generator.defence=1000;source.enemies.push_back(generator);
        lp::Campaign game;game.reset(source,stage);
        for(int x:{1000,0})game.projectiles.push_back({{double(x),50,500},{double(x),50,500},{0,0,-30000},1,90,0,false,0,0,0});
        game.tick(stage,{});
        auto marker=game.enemyHitFlash();
        check(game.projectiles.empty()&&marker&&marker->x==1000&&game.enemies[0].health==4910&&game.enemies[1].health==5000&&game.enemies[1].hitPending,
              "Simultaneous hits lost the highest-index feedback or changed defended damage");
        auto splashes=game.effects.emitted[static_cast<size_t>(lp::EffectKind::AkridSplash)];
        check(splashes==2&&game.effects.emitted[static_cast<size_t>(lp::EffectKind::EnemyHitFlash)]==0,
              "Species splashes and shared impact slot were conflated");
        lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(game));
        check(restored.enemyHitFlash()&&restored.enemyHitFlash()->x==1000,"Enemy impact flash was lost during checkpoint restore");
        restored.enemies[1].definition.enabled=0;
        check(restored.enemyHitFlash()&&std::abs(restored.enemyHitFlash()->x)<1e-6,"Disabled highest enemy did not reveal the other valid flash");
        game.tick(stage,{});game.tick(stage,{});
        check(game.enemyHitFlash().has_value(),"Source flash disappeared before all three native samples");
        game.tick(stage,{});
        check(!game.enemyHitFlash(),"A shared hit flash outlived its source frame");
    }
    if(argc>1&&std::string(argv[1])=="--aim"){
        check(argc==3,"Missing original auto-aim trace path");std::ifstream trace(argv[2]);check(trace.good(),"Missing original auto-aim trace");std::string line;int compared=0;
        auto vector=[](const lp::Json& row){return lp::Vec3{row[0],row[1],row[2]};};
        while(std::getline(trace,line)){if(line.empty()||line[0]!='{')continue;auto sample=lp::Json::parse(line);lp::AutoAimState state;const auto& initial=sample.at("initial");state.current=initial.at("current");
            for(int i=0;i<10;i++){const auto& slot=initial.at("slots")[i];state.slots[i]={slot.at("enabled"),slot.at("rounded"),slot.at("enemy"),slot.at("point"),vector(slot.at("position")),slot.at("distance")};}
            std::vector<lp::AimRequest> requests;for(const auto& item:sample.at("candidates"))requests.push_back({item.at("enemy"),item.at("point"),vector(item.at("position"))});
            state.refresh(requests,vector(sample.at("camera")));const auto& expected=sample.at("expected");check(state.current==expected.at("current"),"Original target retention/clear differs");
            for(int i=0;i<10;i++){const auto& actual=state.slots[i];const auto& wanted=expected.at("slots")[i];auto position=vector(wanted.at("position"));
                if(actual.enabled!=wanted.at("enabled")||actual.rounded!=wanted.at("rounded")||actual.enemy!=wanted.at("enemy")||actual.point!=wanted.at("point")||
                    std::abs(actual.position.x-position.x)>.001||std::abs(actual.position.y-position.y)>.001||std::abs(actual.position.z-position.z)>.001||std::abs(actual.distance-wanted.at("distance").get<float>())>.001)
                    throw std::runtime_error("Original auto-aim slot differs at sample "+std::to_string(compared)+" slot "+std::to_string(i));}
            ++compared;
        }check(compared==1200,"Incomplete original target-slot trace");std::cout<<compared<<" original target-slot refreshes matched\n";
    }
    else if(argc>1&&std::string(argv[1])=="--bullet"){
        check(argc==4,"Missing original bullet trace/assets path");std::ifstream trace(argv[2]);check(trace.good(),"Missing original bullet trace");std::string line;int count=0,defended=0;
        auto manifest=lp::readJson(std::filesystem::path(argv[3])/"manifest.json");lp::HitTracks hitTracks;hitTracks.load(argv[3],manifest,20);bool counterexample=false;
        auto vector=[](const lp::Json& row){return lp::Vec3{row[0],row[1],row[2]};};
        while(std::getline(trace,line)){if(line.empty()||line[0]!='{')continue;auto sample=lp::Json::parse(line);lp::Campaign game;game.hitTracks=hitTracks;
            if(sample.value("kind",std::string{})=="defended-hit"){
                for(int actor:{0,1}){lp::Mission mission;mission.life=1000;mission.heat=1000;mission.spawn={0,0,4000};mission.weapons[0].type=mission.weapons[1].type=-1;
                    lp::MissionEnemy enemy;enemy.type=sample.at("type");enemy.life=1000;enemy.enabled=1;enemy.defence=sample.at("defence");mission.enemies.push_back(enemy);
                    lp::CollisionWorld world;lp::Campaign hit;hit.reset(mission,world);if(actor)hit.enableCoop(world);hit.enemies[0].guardState=2;
                    {lp::Campaign::ActorScope shooter(hit,actor);auto applied=hit.damageEnemy(0,sample.at("power"));const auto& target=hit.enemies[0];
                        check(sample.at("hit").get<bool>()&&target.hitPending,"Original zero-damage collision notification was lost");
                        check((target.definition.type==23?target.cyclops.hit:target.soldierHit)==sample.at("alert").get<bool>(),"Original defended-hit awareness was lost");
                        check(target.health==1000-sample.at("damage").get<int>()&&applied==(sample.at("damage").get<int>()>0)&&hit.kills==0,"Defended hit changed health/score or damage result incorrectly");}
                    lp::Campaign restored;lp::restoreCampaignState(restored,lp::campaignState(hit));check(lp::campaignState(restored)==lp::campaignState(hit),"Defended-hit awareness did not survive checkpoint encoding");
                    if(enemy.type!=23){hit.tick(world,{},{});restored.tick(world,{},{});
                        check(hit.enemies[0].soldierAlert&&!hit.enemies[0].soldierHit,"Defended hit did not alert at the actual AI decision boundary outside normal detection range");
                        check(lp::campaignState(hit)==lp::campaignState(restored),"Defended-hit AI decision diverged after checkpoint continuation");}
                }++defended;continue;
            }
            if(sample.value("kind",std::string{})=="quantized-short-segment"){
                check(sample.at("shortHit").get<bool>()&&!sample.at("fullHit").get<bool>(),"Missing original short-step numeric counterexample");
                lp::EnemyState mantis;mantis.definition.type=11;
                check(!game.enemyIntersection(mantis,{1000,0,0},{1000,133,0})&&!game.enemyIntersection(mantis,{1000,0,0},{1000,399,0}),"Native short segment falsely hit a sphere 1000 units away");
                counterexample=true;continue;
            }
            game.player.yaw=sample.at("yaw").get<double>()*3.141592653589793/180;
            lp::EnemyState first;first.definition.type=sample.at("type");first.yaw=game.player.yaw;
            auto from=vector(sample.at("from")),to=vector(sample.at("to"));auto actual=game.enemyIntersection(first,from,to);int selected=actual?0:-1;
            if(sample.at("secondType").get<int>()>=0){auto second=first;second.definition.type=sample.at("secondType");second.position=vector(sample.at("secondPosition"));
                auto hit=game.enemyIntersection(second,from,to);if(hit&&(!actual||hit->priority<actual->priority)){actual=hit;selected=1;}}
            auto wanted=vector(sample.at("position"));
            if(selected!=sample.at("selected").get<int>()||sample.at("damage").get<int>()!=(actual?123:0)||actual.has_value()!=sample.at("hit").get<bool>()||actual&&(std::abs(actual->position.x-wanted.x)>.015||std::abs(actual->position.y-wanted.y)>.015||std::abs(actual->position.z-wanted.z)>.015))
                throw std::runtime_error("Original bullet selection differs at sample "+std::to_string(count)+": "+line);
            ++count;
        }check(count==2592&&defended==27&&counterexample,"Incomplete original bullet selection/defended-hit/counterexample trace");std::cout<<count<<" original bullet-dispatch selections/impacts and "<<defended<<" defended-hit awareness cases matched (native host/guest/checkpoint); original short-step false positive verified and avoided\n";
    }
    else if(argc>1&&std::string(argv[1])=="--blast"){
        check(argc==4,"Missing original blast trace/assets path");std::ifstream trace(argv[2]);check(trace.good(),"Missing original blast trace");std::string line;int count=0;
        auto manifest=lp::readJson(std::filesystem::path(argv[3])/"manifest.json");lp::Campaign game;game.hitTracks.load(argv[3],manifest,20);
        auto vector=[](const lp::Json& row){return lp::Vec3{row[0],row[1],row[2]};};
        while(std::getline(trace,line)){if(line.empty()||line[0]!='{')continue;auto sample=lp::Json::parse(line);lp::EnemyState enemy;
            enemy.definition.type=sample.at("type");enemy.position=vector(sample.at("position"));enemy.yaw=sample.at("yaw").get<double>()*3.141592653589793/180;
            bool actual=game.enemyBlastIntersection(enemy,vector(sample.at("origin")),800);int damage=actual?sample.at("power").get<int>()*750/1000:0;
            if(actual!=sample.at("hit").get<bool>()||damage!=sample.at("damage").get<int>())throw std::runtime_error("Original blast decision differs at sample "+std::to_string(count)+": "+line);
            ++count;
        }check(count==2448,"Incomplete original blast trace");std::cout<<count<<" original grenade/charged-blast enemy decisions matched (quarter turns, zero-root adapter, initial radius 800)\n";
    }
    else if(argc>1){std::ifstream trace(argv[1]);check(trace.good(),"Missing original box trace");std::string line;std::getline(trace,line);int count=0;
        while(std::getline(trace,line)){if(line.empty())continue;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);lp::Vec3 center,half,from,to,expected;int hit;
            check(static_cast<bool>(row>>center.x>>center.y>>center.z>>half.x>>half.y>>half.z>>from.x>>from.y>>from.z>>to.x>>to.y>>to.z>>hit>>expected.x>>expected.y>>expected.z),"Malformed original box sample");
            auto actual=lp::sourceBoxCollision(center,from,to,half);if(actual.has_value()!=(hit!=0)||actual&&(std::abs(actual->position.x-expected.x)>.015||std::abs(actual->position.y-expected.y)>.015||std::abs(actual->position.z-expected.z)>.015))
                throw std::runtime_error("Box intersection differs from untouched original sample "+std::to_string(count)+": "+line);
            ++count;
        }check(count==6324,"Incomplete original box intersection trace");std::cout<<count<<" original box intersections/positions matched\n";
    }
    check(!lp::chargedEnergy(45)&&!lp::chargedEnergy(47)&&lp::chargedEnergy(48),"Charged blast starts before source update sixteen");
    {lp::AutoAimState aim;std::vector<lp::AimRequest> requests{{3,0,{0,25,-400}},{4,0,{0,70,-300}}};aim.update(requests,{},false);check(aim.locked()&&aim.locked()->enemy==4,"Initial aim did not select nearest camera distance");
        requests[0].position.z=-100;aim.update(requests,{},false);check(aim.locked()->enemy==4&&aim.locked()->position.y==270,"Current aim was not sticky or lost original +200 refresh offset");
        aim.update(requests,{},true);check(aim.locked()->enemy==3&&aim.slots[0].position.y==0,"Cycle/Dispose semantics differ from original");
        aim.update(requests,{},true);check(aim.locked()->enemy==3,"All-rounded cycle did not restart at nearest target");
        aim.update(requests,{},true);check(aim.locked()->enemy==4,"New cycle did not select the remaining target");
        aim.update({}, {},false);check(!aim.locked()&&aim.current==-1,"Expired target survived refresh");}
    lp::CollisionWorld world;lp::Mission mission;mission.life=1000;mission.heat=500;mission.weapons[0].type=mission.weapons[1].type=-1;
    lp::CollisionWorld impactWorld;lp::CollisionTriangle impactWall;
    impactWall.vertices={lp::Vec3{-2000,-2000,0},lp::Vec3{2000,-2000,0},lp::Vec3{0,2000,0}};
    impactWall.expanded=impactWall.vertices;impactWall.minimum={-2000,-2000,0};impactWall.maximum={2000,2000,0};impactWall.normal={0,0,4096};impactWorld.layers[2].push_back(impactWall);
    for(int layer:{0,2})for(int flags:{0,1,2,3})for(int owner:{-1,0,1})for(bool snow:{false,true})for(bool explosive:{false,true}){
        auto source=mission;source.spawn={5000,0,0};source.snow=snow;
        lp::CollisionWorld stage;auto wall=impactWall;wall.flags=flags;stage.layers[layer].push_back(wall);
        lp::Campaign game;game.reset(source,stage);game.enableCoop(stage);
        game.projectiles.push_back({{0,150,100},{0,150,100},{0,0,-6000},1,500,1,false,explosive?1:0,0,owner});
        game.tick(stage,{},{});
        auto emitted=[&](lp::EffectKind kind){return game.effects.emitted[static_cast<size_t>(kind)];};
        check(game.projectiles.empty()&&emitted(lp::EffectKind::SnowImpact)==(!explosive&&(flags&1))&&
              emitted(lp::EffectKind::RockImpact)==(!explosive&&!(flags&1))&&emitted(lp::EffectKind::Explosion)==explosive,
              "Terrain projectile effect did not follow hit-face material or emitted a redundant blast impact");
    }
    for(int owner:{-1,0,1})for(int weapon=0;weapon<4;weapon++){
        constexpr int steps[]{33,45,63,63};auto source=mission;source.spawn={400,0,0};
        for(bool impact:{false,true}){
            lp::Campaign game;const auto& stage=impact?impactWorld:world;game.reset(source,stage);game.enableCoop(stage);game.actor(1).player.position={-400,0,0};
            double z=steps[weapon]-0.5;
            game.projectiles.push_back({{0,150,z},{0,150,z},{0,0,-30},lp::weaponDefinition(weapon).lifetime,500,1,false,weapon,weapon==2?48:0,owner});
            for(int i=1;i<steps[weapon];i++){game.tick(stage,{},{});check(game.projectiles.size()==1,"Shot expired before its final original movement interval");}
            lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(game));
            game.tick(stage,{},{});restored.tick(stage,{},{});
            check(game.projectiles.empty()&&lp::campaignState(restored)==lp::campaignState(game),"Shot expiry or final collision changed after checkpoint");
            bool explosive=weapon==1||weapon==2;
            auto explosions=game.effects.emitted[static_cast<size_t>(lp::EffectKind::Explosion)];
            auto charged=game.effects.emitted[static_cast<size_t>(lp::EffectKind::ChargedExplosion)];
            auto rocks=game.effects.emitted[static_cast<size_t>(lp::EffectKind::RockImpact)];
            if(!impact)check(explosions==0&&charged==0&&rocks==0&&game.health==1000&&game.actor(1).health==1000,"Air expiry produced impact effects or damage");
            else check(explosions==(weapon==1)&&charged==(weapon==2)&&(explosive||rocks>0),"Last-segment collision selected the wrong impact effect");
        }
    }
    for(int below:{799,800,801}){auto bossMission=mission;bossMission.spawn={5000,0,0};lp::MissionEnemy boss;
        boss.type=20;boss.life=5000;boss.enabled=1;boss.position={0,600,0};bossMission.enemies.push_back(boss);lp::Campaign game;game.reset(bossMission,world);
        lp::Vec3 origin{0,-298.-below,0};lp::Projectile grenade;grenade.previous=grenade.position=origin;grenade.remaining=1;grenade.grenade=true;grenade.weapon=4;grenade.power=2300;
        grenade.flight.ticks=48;grenade.flight.from=grenade.flight.target=origin;game.projectiles.push_back(grenade);game.tick(world,{});
        check(game.enemies[0].health==(below==799?2700:5000),"Real grenade path lost Queen absolute lower region or strict blast boundary");
        check(game.health==1000,"Distant grenade fixture damaged its owner");
    }
    {auto guardedMission=mission;guardedMission.spawn={5000,0,0};lp::MissionEnemy enemy;enemy.type=12;enemy.life=5000;enemy.enabled=1;guardedMission.enemies.push_back(enemy);
        lp::Campaign game;game.reset(guardedMission,impactWorld);game.projectiles.push_back({{0,100,100},{0,100,100},{0,0,-6000},1,500,1,false,2,300,-1});game.tick(impactWorld,{});
        check(game.projectiles.empty()&&game.effects.emitted[static_cast<size_t>(lp::EffectKind::ChargedExplosion)]==1&&game.effects.emitted[static_cast<size_t>(lp::EffectKind::Explosion)]==0&&game.enemies[0].health==5000,"NPC charged blast selected the wrong effect or damaged enemies despite the source ownership restriction");
    }
    {lp::Campaign game;lp::EnemyState generator;generator.definition.type=12;generator.position={100,0,300};game.player.yaw=0;
        auto hit=game.enemyIntersection(generator,{-1000,50,300},{1000,50,300});
        check(hit&&hit->position.x==100&&hit->position.y==150&&hit->position.z==350&&hit->priority==1100,"Generator center-priority/source effect offset changed");
        game.player.yaw=3.141592653589793/2;hit=game.enemyIntersection(generator,{-1000,50,300},{1000,50,300});
        check(hit&&std::abs(hit->position.x-50)<.001&&std::abs(hit->position.z-300)<.001,"Generator effect does not follow shooter's yaw");
        check(!game.enemyIntersection(generator,{-1000,201,300},{1000,201,300}),"Generator retains enlarged native hitbox above source +200 limit");
        check(!game.enemyIntersection(generator,{-1000,50,451},{1000,50,451}),"Generator retains enlarged native 200-unit width");
        lp::EnemyState spider;spider.definition.type=10;spider.yaw=3.141592653589793/2;
        hit=game.enemyIntersection(spider,{-1000,150,0},{1000,150,0});check(hit&&std::abs(hit->position.x+50)<.001&&hit->priority==850,"Spider impact and face priority were conflated");
        lp::EnemyState suit;suit.definition.type=22;
        hit=game.enemyIntersection(suit,{-1000,390,0},{1000,390,0});check(hit&&hit->position.x==-150&&hit->priority==1073,"Type-22 suit box must order by feet while retaining the face impact");
        hit=game.enemyIntersection(suit,{-1000,200,0},{1000,200,0});check(hit&&hit->position.x==0&&hit->position.y==150&&hit->priority==1001,"Type-22 suit fallback sphere did not compete with its box using source priority");
        suit.definition.type=31;hit=game.enemyIntersection(suit,{-1000,200,0},{1000,200,0});
        check(hit&&hit->position.x==0&&hit->position.y==200&&hit->priority==800,"Type-31 suit must order by face while retaining the center impact");
        lp::EnemyState queen;queen.definition.type=20;queen.position.y=1000;
        hit=game.enemyIntersection(queen,{-1000,300,0},{1000,300,0});check(hit&&hit->position.x==-250&&hit->position.y==300&&hit->priority==750,"Queen fixed-height body box was translated a second time");
        suit.definition.type=22;
        check(!lp::sourceBoxCollision({0,200,0},{0,100,-300},{0,100,0},{150,200,150}),"Suit fallback fixture no longer traverses an original omitted face region");
        hit=game.enemyIntersection(suit,{0,100,-300},{0,100,0});check(hit&&hit->position.y==150&&hit->priority==304,"Suit fallback sphere does not fill the source box's omitted region");
        lp::EnemyState mantis;mantis.definition.type=11;
        for(int pieces:{1,3,30,60}){bool found=false;for(int i=0;i<pieces;i++){
            double a=-1000.+2000.*i/pieces,b=-1000.+2000.*(i+1)/pieces;
            found|=game.enemyIntersection(mantis,{200,0,a},{200,0,b}).has_value();
        }check(found,"Continuous sphere collision depends on segment subdivision");}
        check(game.enemyIntersection(mantis,{250,0,-1000},{250,0,1000}).has_value()&&!game.enemyIntersection(mantis,{250.01,0,-1000},{250.01,0,1000}),"Sphere tangent/just-outside boundary changed");
    }
    {lp::Campaign game;game.reset(mission,world);lp::Vec3 from{190,340,-500},to{190,340,500};
        check(game.playerProjectileIntersection(game,from,to).has_value(),"Original on-foot box was replaced by a small torso sphere");
        check(!game.playerProjectileIntersection(game,{201,150,-500},{201,150,500}),"On-foot box width grew beyond source extent");
        check(!lp::sourceBoxCollision({0,150,0},{0,150,0},{1,150,0},{200,200,200}),"Wholly inside segment became a source box face hit");
        check(!lp::sourceBoxCollision({0,150,0},{0,120,-300},{0,120,-100},{200,200,200}),"Original omitted lower front-face region was silently filled");
        game.projectiles.push_back({from,from,{0,0,30000},1,100,1,false,0,0,-1});game.tick(world,{});
        check(game.health==900&&game.projectiles.empty(),"Recovered player box is not wired into NPC shooting");
        game.reset(mission,world);game.hurtTicks=30;game.projectiles.push_back({from,from,{0,0,30000},1,100,1,false,0,0,-1});game.tick(world,{});
        check(game.health==1000&&game.projectiles.size()==1,"Immunity consumed a bullet instead of removing the player hit candidate");
        lp::MissionVehicle suit;suit.life=4000;suit.heat=300;suit.yaw=180;auto mountedMission=mission;mountedMission.vehicles.push_back(suit);
        game.reset(mountedMission,world);game.player.grounded=true; // Explicit supplied state: this fixture has no terrain.
        check(game.mountOrExit(),"Projectile fixture could not mount suit");
        check(game.playerProjectileIntersection(game,{290,390,-500},{290,390,500}).has_value(),"Mounted suit does not use source 300/200/300 extents");
        game.projectiles.push_back({{290,390,-500},{290,390,-500},{0,0,30000},1,100,1,false,0,0,-1});game.tick(world,{});
        check(game.vehicles[0].health==3900&&game.health==1000,"Suit projectile hit damaged the pilot or missed its original hitbox");}
    {for(int layer:{0,1,2,3,4}){lp::CollisionWorld barrier;lp::CollisionTriangle wall;
        wall.vertices={lp::Vec3{-1000,-1000,-300},lp::Vec3{1000,-1000,-300},lp::Vec3{0,1000,-300}};wall.expanded=wall.vertices;
        wall.normal={0,0,4096};wall.minimum={-1000,-1000,-300};wall.maximum={1000,1000,-300};barrier.layers[layer].push_back(wall);
        auto guarded=mission;guarded.spawn={0,0,-500};lp::Campaign game;game.reset(guarded,barrier);
        game.projectiles.push_back({{0,150,0},{0,150,0},{0,0,-24000},1,100,1,false,0,0,-1});game.tick(barrier,{});
        check(game.health==(layer==0||layer==2?1000:900),"Projectile stage priority used upper/player barriers or missed ground/visible walls");
    }}
    for(int weapon:{1,2})for(double distance:{400.,600.}){lp::Campaign game;game.reset(mission,world);game.player.position={distance,0,0};
        game.projectiles.push_back({{0,100,100},{0,100,100},{0,0,-6000},1,weapon==1?1450:500,1,false,weapon,weapon==2?300:0,-1});game.tick(impactWorld,{});
        check(game.health==(weapon==1||distance<500?700:1000),"NPC blast used enemy damage or the wrong player radius");}
    for(bool friendly:{false,true}){lp::Campaign game;game.reset(mission,world);game.enableCoop(world);game.friendlyFire=friendly;
        game.player.position={};game.actor(1).player.position={400,0,0};
        game.projectiles.push_back({{0,100,100},{0,100,100},{0,0,-6000},1,500,1,false,2,300,0});game.tick(impactWorld,{},{});
        check(game.health==1000&&game.actor(1).health==(friendly?700:1000),"Charged energy owner immunity or Friendly Fire differs from source policy");}
    for(int id=0;id<2;id++)for(int type=0;type<2;type++){
        lp::CollisionWorld cover;lp::CollisionTriangle wall;wall.vertices={lp::Vec3{-1000,-1000,-300},lp::Vec3{1000,-1000,-300},lp::Vec3{0,1000,-300}};
        wall.expanded=wall.vertices;wall.minimum={-1000,-1000,-300};wall.maximum={1000,1000,-300};wall.normal={0,0,4096};cover.layers[2].push_back(wall);
        auto mounted=mission;lp::MissionVehicle suit;suit.type=type;suit.life=4000;suit.heat=1000;mounted.vehicles.push_back(suit);
        lp::Campaign game;game.reset(mounted,cover);game.enableCoop(cover);game.actor(id).mountedVehicle=0;game.vehicles[0].owner=id;game.actor(id).player.position={400,0,-150};game.actor(1-id).player.position={5000,0,5000};
        game.projectiles.push_back({{0,150,0},{0,150,0},{0,0,-18000},1,500,1,false,2,300,id});game.tick(cover,{},{});
        check(game.projectiles.empty()&&game.vehicles[0].health==3700&&game.actor(id).health==1000&&game.actor(id).damageTaken==0,"Charged wall impact gave its mounted owner on-foot immunity or damaged the pilot");
    }
    lp::MissionEnemy enemy;enemy.type=12;enemy.life=5000;enemy.enabled=1;enemy.position={0,0,-500};mission.enemies={enemy};
    for(int charge:{45,48}){lp::Campaign game;game.reset(mission,world);
        game.projectiles.push_back({{0,130,-300},{0,130,-300},{0,0,-6000},1,500,1,false,2,charge,0});game.tick(world,{});
        check(game.enemies[0].health==(charge==45?4500:2600),"Energy projectile direct/charged damage boundary changed");
        check(game.health==1000,"Original owner was hurt by its own charged energy blast");}
    lp::Campaign missile;missile.reset(mission,world);missile.projectiles.push_back({{0,130,-300},{0,130,-300},{0,0,-6000},1,1450,1,false,1,0,0});missile.tick(world,{});
    check(missile.health==700&&missile.enemies[0].health==3550,"Missile did not separate player self-damage from enemy blast damage");
    mission.enemies.clear();
    for(int weapon:{1,2})for(int charge:{45,48}){lp::Campaign game;game.reset(mission,world);game.enableCoop(world);game.friendlyFire=true;
        game.player.position={};game.actor(1).player.position={0,0,-500};
        // Pass through an actual original face, not the omitted lower region
        // that a generic filled AABB/sphere used to accept erroneously.
        game.projectiles.push_back({{0,200,-300},{0,200,-300},{0,0,-6000},1,weapon==1?1450:500,1,false,weapon,weapon==2?charge:0,0});game.tick(world,{},{});
        bool explosive=weapon==1||charge==48;
        check(game.effects.emitted[static_cast<size_t>(lp::EffectKind::RockImpact)]==0,"Player collision produced a terrain ricochet");
        if(game.actor(1).health!=(explosive?700:500))throw std::runtime_error("Friendly projectile damage mismatch: weapon="+std::to_string(weapon)+" charge="+std::to_string(charge)+" HP="+std::to_string(game.actor(1).health)+" projectiles="+std::to_string(game.projectiles.size()));
        check(game.health==(weapon==1?700:1000),"Friendly projectile owner immunity/self damage changed");
    }
    std::cout<<"Recovered charged threshold, NPC blasts, player radii, self immunity, Friendly Fire and separate enemy damage passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
