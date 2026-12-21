#include "navigation.hpp"
#include "route_pilot.hpp"
#include <cmath>
#include <iostream>
int main(){try{
    lp::CollisionWorld world;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};floor.minimum={-10000,0,-10000};floor.maximum={10000,0,10000};world.layers[0].push_back(floor);
    lp::CollisionTriangle wall;wall.vertices={lp::Vec3{-500,-100,0},lp::Vec3{500,-100,0},lp::Vec3{0,3000,0}};wall.expanded=wall.vertices;wall.normal={0,0,-1};wall.minimum={-500,-100,0};wall.maximum={500,3000,0};world.layers[2].push_back(wall);world.layers[4].push_back(wall);
    lp::RouteNavigation navigation;navigation.bind(world);lp::Vec3 from{0,0,-1000},goal{0,0,1000};
    if(!navigation.anchorWall({0,0,-500},3.141592653589793,.35)||navigation.anchorWall({0,0,-500},0,.35))throw std::runtime_error("Pilot wall-hook query ignored wall-only heading/range");
    if(navigation.anchorWall({0,0,-995},3.141592653589793,0)||!navigation.anchorWall({0,0,-980},3.141592653589793,0))throw std::runtime_error("Pilot wall-hook query still uses a 1000-unit head-origin ray instead of source feet-distance flight");
    {
        auto tied=world;auto groundWall=wall;for(auto& p:groundWall.vertices)p.z=-.4;groundWall.expanded=groundWall.vertices;groundWall.minimum.z=groundWall.maximum.z=-.4;
        auto nearWall=groundWall;for(auto& p:nearWall.vertices)p.z=-.6;nearWall.expanded=nearWall.vertices;nearWall.minimum.z=nearWall.maximum.z=-.6;
        tied.layers[0]={groundWall};tied.layers[2]={nearWall};lp::RouteNavigation forecast;forecast.bind(tied);
        if(forecast.anchorWall({0,0,-500},3.141592653589793,0))throw std::runtime_error("Pilot forecast ignored the original integer-distance ground tie");
    }
    if(navigation.walkLine(from,goal)||!navigation.plan(from,goal)||navigation.routeSize()<2)throw std::runtime_error("Wall inside one floor triangle was not routed around");
    for(int tick=0;tick<1000&&std::hypot(from.x-goal.x,from.z-goal.z)>80;tick++){
        auto point=navigation.waypoint(from,goal);double distance=std::hypot(point.x-from.x,point.z-from.z),scale=std::min(1.,26./std::max(1.,distance));
        from=world.move(from,{(point.x-from.x)*scale,0,(point.z-from.z)*scale});}
    if(std::hypot(from.x-goal.x,from.z-goal.z)>80)throw std::runtime_error("Collision-checked route did not reach destination");
    auto reference=world;for(auto& layer:reference.layers)for(auto& triangle:layer){triangle.minimum={-1e9,-1e9,-1e9};triangle.maximum={1e9,1e9,1e9};}
    for(int i=0;i<1000;i++){lp::Vec3 a{std::sin(i*1.7)*4000,std::cos(i)*1000,std::sin(i*2.3)*4000},b{std::cos(i*.7)*4000,std::sin(i*.3)*1000,std::cos(i*3.3)*4000};
        auto optimized=world.raycast(a,b),original=reference.raycast(a,b);if(optimized.has_value()!=original.has_value()||(optimized&&std::abs(*optimized-*original)>1e-10))throw std::runtime_error("Raycast broad phase changed narrow-phase result");}
    world.layers[4].clear();navigation.bind(world);
    if(!navigation.walkLine({0,0,-1000},{0,0,1000}))throw std::runtime_error("Walking pilot still treats visible-only geometry as a body barrier");
    lp::RouteNavigation cautious;cautious.bind(world,true);
    if(cautious.walkLine({0,0,-1000},{0,0,1000}))throw std::runtime_error("Cautious route strategy did not avoid visible geometry for cover");
    world.layers[2].clear();
    // The recovered grenade query needs authored normals and expanded verts,
    // not the regular-vertex-only navigation fixture above.
    auto grenadeFloor=floor;grenadeFloor.vertices={lp::Vec3{-1000,0,-3500},lp::Vec3{1000,0,-3500},lp::Vec3{0,0,500}};
    grenadeFloor.expanded=grenadeFloor.vertices;grenadeFloor.normal={0,1,0};grenadeFloor.minimum={-1000,0,-3500};grenadeFloor.maximum={1000,0,500};world.layers[0].push_back(grenadeFloor);
    lp::Mission mission;mission.life=1000;mission.heat=200;mission.grenades=10;
    mission.weapons[0].type=mission.weapons[1].type=-1;mission.yaw=180;
    lp::MissionEnemy enemy;enemy.type=12;enemy.enabled=1;enemy.life=1000;enemy.position={0,0,-2000};mission.enemies.push_back(enemy);
    lp::Campaign game;game.reset(mission,world);lp::RoutePilot pilot;pilot.bind(world);
    auto approach=pilot.next(game,world);if(approach.forward<=0&&!(approach.pressed&lp::Grenade))throw std::runtime_error("Grenade-only pilot neither approached nor used a valid longer arc");
    game.player.position.z=-600;
    if(!(pilot.next(game,world).pressed&lp::Grenade))throw std::runtime_error("Grenade-only pilot failed to throw inside range");
    auto lowWall=wall;lowWall.vertices={lp::Vec3{-1000,0,-1100},lp::Vec3{1000,0,-1100},lp::Vec3{0,220,-1100}};
    lowWall.expanded=lowWall.vertices;lowWall.normal={0,0,1};lowWall.minimum={-1000,0,-1100};lowWall.maximum={1000,220,-1100};world.layers[2].push_back(lowWall);pilot.bind(world);
    if(!world.raycast({0,150,-600},enemy.position)||!(pilot.next(game,world).pressed&lp::Grenade))throw std::runtime_error("Gun-blocking scenery prevented a valid grenade arc");
    world.layers[2].clear();pilot.bind(world);
    lp::Projectile pending;pending.grenade=true;pending.owner=0;pending.remaining=1;game.projectiles.push_back(pending);
    if(pilot.next(game,world).pressed&lp::Grenade)throw std::runtime_error("Grenade-only pilot wasted ammunition before its pending blast");
    game.projectiles.clear();game.grenadeTicks=30;
    if(pilot.next(game,world).pressed&lp::Grenade)throw std::runtime_error("Grenade-only pilot repeated a pending throw before release");
    {
        auto suitMission=mission;suitMission.grenades=0;suitMission.enemies[0].type=10;suitMission.enemies[0].position={0,0,-1500};
        auto crushWorld=world;for(int layer:{2,3,4})crushWorld.layers[layer].clear();
        lp::MissionVehicle suit;suit.life=4000;suit.heat=500;suit.yaw=180;suitMission.vehicles={suit};lp::Campaign mounted;mounted.reset(suitMission,crushWorld);
        if(!mounted.mountOrExit())throw std::runtime_error("Empty-pod pilot fixture could not mount its authored suit");mounted.vehicles[0].missiles={0,0};pilot.bind(crushWorld);
        auto input=pilot.next(mounted,crushWorld);if(input.pressed&lp::Pickup||input.forward<=0)throw std::runtime_error("Pilot abandoned a live suit instead of crushing its last spider");
    }
    {
        auto timed=mission;timed.weapons[0]={0,300};timed.enemies[0].type=15;timed.enemies[0].position={0,0,-1400};
        timed.triggers={{0,0,4,{2,15,10,0,0,0},1},{0,0,8,{90,0,0,0,0,0},1}};
        lp::Campaign clocked;clocked.reset(timed,world);clocked.heat=1000;clocked.health=950;clocked.heatDrops.push_back({{200,0,0},40000});pilot.bind(world);
        if(!(pilot.next(clocked,world).held&lp::Attack))throw std::runtime_error("Timed kill-quota pilot detoured for noncritical resources instead of attacking");
        clocked.health=200;if(pilot.next(clocked,world).held&lp::Attack)throw std::runtime_error("Timed kill-quota pilot ignored emergency healing");
        clocked.health=950;clocked.kills=10;if(pilot.next(clocked,world).held&lp::Attack)throw std::runtime_error("Timed kill-quota pilot did not resume resource collection after meeting its objective");
        clocked.mission.triggers[0].parameters[0]=5;
        if(!(pilot.next(clocked,world).held&lp::Attack))throw std::runtime_error("Timed eliminate-all pilot detoured for noncritical resources");
    }
    {
        auto postMission=mission;postMission.weapons[0]={0,300};postMission.objects={{1,70,1,0,0,{0,0,-100}}};
        postMission.triggers={{0,0,7,{1,0,0,0,0,0},1}};
        lp::Campaign posted;posted.reset(postMission,world);pilot.bind(world);
        if(!(pilot.next(posted,world).held&lp::Attack))throw std::runtime_error("Pilot abandoned an immediately usable Data Post for respawning combat");
        {
            auto remote=postMission;remote.objects[0].position={3000,0,0};remote.enemies[0].position={0,0,-1400};
            lp::Campaign goal;goal.reset(remote,world);lp::RoutePilot objectives(false,false,false,true);objectives.bind(world);
            auto input=objectives.next(goal,world);if(input.held&lp::Attack||input.turn>=-.9)throw std::runtime_error("Objective-first pilot farmed combat instead of pursuing its distant required Data Post");
        }
        posted.mission.triggers.clear();posted.triggerRemaining.clear();lp::RoutePilot optional(true);optional.bind(world);
        if(!(optional.next(posted,world).held&lp::Attack))throw std::runtime_error("Optional-post strategy did not activate an ordinary nearby post");
        postMission.triggers.clear();postMission.weapons[0]={3,0};postMission.heat=0;postMission.objects[0].position={1000,0,0};
        posted.reset(postMission,world);optional.bind(world);
        if(optional.next(posted,world).turn>=-.9)throw std::runtime_error("Resource-starved optional-post pilot ignored its nearby T-ENG source");
    }
    {
        auto wave=mission;wave.weapons[0]={0,300};wave.enemies[0].type=10;wave.enemies[0].enabled=0;wave.enemies[0].life=500;wave.enemies[0].range=1000;wave.enemies[0].position={};
        // This is a live source-action fixture, not the earlier regular-vertex
        // navigation-only geometry. Supply a valid ELV floor and walk range.
        auto waveWorld=world;for(auto& triangle:waveWorld.layers[0]){triangle.expanded=triangle.vertices;triangle.normal={0,4096,0};}
        wave.events={{1,3,{0,1,0,0,0,0},0,{}},{2,2,{1,0,0,0,0,0},0,{}}};
        wave.triggers={{1,0,8,{0,0,0,0,0,0},1},{2,1,4,{5,0,0,0,0,0},1}};
        lp::Campaign waiting;waiting.reset(wave,waveWorld);for(int tick=0;tick<3;tick++)waiting.tick(waveWorld,{});pilot.bind(waveWorld);
        if(!waiting.enemies[0].reservedSpawn||pilot.next(waiting,waveWorld).turn>=-.9)throw std::runtime_error("Reserved-wave pilot did not leave the source X-distance spawn band");
        for(int tick=0;tick<600&&!waiting.missionCompleted;tick++)waiting.tick(waveWorld,pilot.next(waiting,waveWorld));
        if(!waiting.missionCompleted)throw std::runtime_error("Ordinary pilot input did not release and defeat the reserved wave");
    }
    {
        auto exit=mission;exit.weapons[0]={0,300};exit.enemies[0].position={0,0,-1400};exit.objects={{4,100,1,0,0,{-3000,0,0}}};
        exit.events={{1,22,{1,0,0,0,0,0},-77,{}},{0,0,{},0,{}},{77,2,{1,0,0,0,0,0},0,{}}};exit.triggers={{1,0,7,{1,0,0,0,0,0},1}};
        lp::Campaign exiting;exiting.reset(exit,world);pilot.bind(world);
        if(!(pilot.next(exiting,world).held&lp::Attack))throw std::runtime_error("Pilot treated an unmet exit condition as a victory");
        exiting.eventFlags=1;
        if(pilot.next(exiting,world).turn<.9)throw std::runtime_error("Pilot ignored an available scripted exit to chase optional enemies");
        lp::RoutePilot cover(false,true);cover.bind(world);
        if(!(cover.next(exiting,world).held&lp::Attack))throw std::runtime_error("Cautious combat-first strategy ignored an immediate enemy to rush the exit");
        if(exiting.missionCompleted||exiting.eventFlags!=1||exiting.enemies[0].health!=1000)throw std::runtime_error("Exit forecasting mutated the campaign");
        exiting.eventFlags=0;exiting.mission.events[0]={1,20,{1,1,0,0,0,0},-77,{}};pilot.bind(world);
        if(pilot.next(exiting,world).turn<.9||exiting.eventFlags!=0)throw std::runtime_error("Read-only exit forecast lost an authored flag-setting chain");
        exiting.mission.events[2].next=1;exiting.mission.events.push_back({0,2,{0,0,0,0,0,0},0,{}});pilot.bind(world);
        if(!(pilot.next(exiting,world).held&lp::Attack))throw std::runtime_error("Exit forecast ignored original failure precedence later in the event chain");
        auto escape=exit;escape.enemies[0].position={0,0,-500};escape.objects[0].position={0,0,-3000};escape.events={{1,2,{1,0,0,0,0,0},0,{}}};
        lp::Campaign evading;evading.reset(escape,world);lp::RoutePilot steering(false,false,false,false,500);steering.bind(world);
        auto evasive=steering.next(evading,world);
        if(std::abs(evasive.right)<.1||evasive.held&lp::Attack||evading.health!=1000||evading.enemies[0].health!=1000||evading.missionCompleted)throw std::runtime_error("Escape pilot did not steer around a contact enemy using only ordinary input");
    }
    mission.enemies.clear();mission.objects={{4,100,1,0,0,{-3000,0,0}}};mission.triggers={{1,0,7,{1,0,0,0,0,0},1}};
    game.reset(mission,world);game.heat=500000;pilot.bind(world);pilot.next(game,world);
    game.heat=0;game.heatDrops.push_back({{0,0,-200},40000});pilot.next(game,world);
    game.heatDrops[0].collected=true;game.heat=500000;
    if(pilot.next(game,world).turn<.9)throw std::runtime_error("T-ENG detour replaced the cached mission-area destination");
    wall.vertices={lp::Vec3{-500,0,-2000},lp::Vec3{-500,0,2000},lp::Vec3{-500,3000,0}};wall.minimum={-500,0,-2000};wall.maximum={-500,3000,2000};world.layers[2].push_back(wall);
    game.reset(mission,world);game.heat=500000;game.player.position.y=1000;game.player.grounded=false;game.player.yaw=-3.141592653589793/2;pilot.bind(world);
    if(pilot.next(game,world).forward<=0)throw std::runtime_error("Airborne pilot kept aiming an unavailable anchor instead of using air movement");
    {
        lp::CollisionWorld hookWorld;auto hookWall=wall;
        hookWall.vertices={lp::Vec3{-2000,-2000,-500},lp::Vec3{2000,-2000,-500},lp::Vec3{0,4000,-500}};hookWall.expanded=hookWall.vertices;hookWall.normal={0,0,1};hookWall.minimum={-2000,-2000,-500};hookWall.maximum={2000,4000,-500};hookWorld.layers[2]={hookWall};
        auto hookMission=mission;hookMission.spawn={};hookMission.yaw=180;hookMission.objects[0].position={0,0,-3000};
        lp::Campaign hooked;hooked.reset(hookMission,hookWorld);hooked.player.grounded=true;hooked.aimPitch=.15;lp::RoutePilot retry(false,false,true);retry.bind(hookWorld);
        if(!(retry.next(hooked,hookWorld).pressed&lp::Anchor))throw std::runtime_error("Hook retry fixture did not attempt its first ordinary hook");
        auto next=retry.next(hooked,hookWorld);if(next.pressed&lp::Anchor||next.pitch<=0)throw std::runtime_error("Pilot repeated an ineffective hook angle without trying another");
    }
    {
        lp::Mission escape;escape.life=100;escape.spawn={0,0,-1000};escape.yaw=180;escape.weapons[0]={0,0};escape.weapons[1].type=-1;
        escape.pickups.push_back({0,300,{-1000,0,-1000}});lp::MissionEnemy attacker;attacker.type=10;attacker.enabled=1;attacker.life=500;attacker.position={0,0,-2500};escape.enemies.push_back(attacker);
        escape.objects.push_back({4,0,1,0,0,{1000,0,-1000}});escape.events.push_back({1,2,{1,0,0,0,0,0},0,{}});escape.triggers.push_back({0,0,7,{1,0,0,0,0,0},-1});
        lp::Campaign unarmed;unarmed.reset(escape,world);lp::RoutePilot direct(false,false,true,true),evasive(false,false,true,true,500);direct.bind(world);evasive.bind(world);
        (void)direct.next(unarmed,world);(void)evasive.next(unarmed,world);
        if(direct.destination().x<=0||evasive.destination().x>=0||unarmed.health!=100||unarmed.rounds!=0||unarmed.missionCompleted)throw std::runtime_error("Evasive pilot did not choose authored ammunition before the escape without state edits");
    }
    {
        lp::Mission elevated;elevated.life=1000;elevated.heat=1000;elevated.spawn={};elevated.yaw=180;elevated.weapons[0]={0,100};elevated.weapons[1].type=-1;
        lp::MissionEnemy worm;worm.type=14;worm.life=300;worm.enabled=1;worm.position={0,2000,-1500};elevated.enemies={worm};lp::CollisionWorld empty;lp::Campaign game;game.reset(elevated,empty);
        lp::RoutePilot aim;aim.bind(empty);auto controls=aim.next(game,empty);
        if(controls.pitch<=0||(controls.held&lp::Attack))throw std::runtime_error("Elevated-target pilot fired level instead of using ordinary camera pitch controls");
    }
    std::cout<<"Acceptance navigation, elevated aiming, grenade-only/evasive controls and 1000 exact broad-phase ray comparisons passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
