#include "campaign.hpp"
#include "state_codec.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){try{
    {
        auto drop=lp::heatDropGlow;
        check(drop.atlas==2&&drop.u==0&&drop.v==128&&drop.width==128&&drop.height==64&&drop.left==-50&&drop.right==50&&drop.bottom==0&&drop.top==50&&drop.blend==lp::SpriteBlend::Add,
              "World T-ENG did not use type 22 geometry and the second additive bank");
        check(!lp::heatCollectionGlow({},0,2,-1)&&!lp::heatCollectionGlow({},0,2,3),"Collection effect appeared without a valid pickup");
        for(int frame=0;frame<3;frame++)for(int sub=0;sub<3;sub++){
            int ticks=1+frame*3+sub;
            auto glow=lp::heatCollectionGlow({10,20,30},0,ticks,1);
            check(glow&&glow->position.x==10&&glow->position.y==20&&glow->position.z==80&&glow->sprite.atlas==1&&
                  glow->sprite.u==64*frame&&glow->sprite.v==64,"Collection glow did not follow its player or use the three authored frames");
        }
        check(!lp::heatCollectionGlow({},0,10,1),"Collection glow exceeded three original frames");
        auto moved=lp::heatCollectionGlow({90,60,-40},3.141592653589793/2,5,4);
        check(moved&&moved->position.x==40&&moved->position.y==60&&moved->position.z==-40&&moved->sprite.u==64,"Camera turn or repeated collection changed the global frame phase");
    }
    lp::CollisionWorld world;lp::CollisionTriangle floor;
    floor.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};
    floor.minimum={-10000,0,-10000};floor.maximum={10000,0,10000};world.layers[0].push_back(floor);
    lp::Campaign game;game.player.position={5000,0,0};
    check(game.spawnHeat({0,0,0},40000,0,80,105),"Drop allocation failed");
    for(int tick=1;tick<=3;tick++){game.ticks=tick;game.updateHeat(world);}
    auto& drop=game.heatDrops[0];check(drop.position.y==105&&drop.position.z==-80&&drop.speed==70&&drop.upLevel==75,"Source ballistic step mismatch");
    for(int tick=4;tick<=60;tick++){game.ticks=tick;game.updateHeat(world);}
    check(drop.onGround&&drop.position.y==0&&drop.speed==0,"Drop did not settle on terrain");
    for(int tick=61;tick<=360;tick++){game.ticks=tick;game.updateHeat(world);}
    check(!drop.expired&&drop.restFrames==0,"Drop expired before original lifetime");
    game.ticks=363;game.updateHeat(world);check(drop.expired,"Drop did not expire after 121 source updates");
    check(game.effects.active.back().kind==lp::EffectKind::HeatPickup&&game.effects.active.back().position.y==drop.position.y-5,"Expired heat used a rock-impact placeholder instead of original heat frames");
    for(int i=0;i<30;i++)check(game.spawnHeat({0,0,0},40000),"Expired slot not reused");
    check(game.heatDrops.size()==30&&!game.spawnHeat({0,0,0},40000),"Original 30-slot cap missing");
    game.player.position={200,201,200};game.ticks=364;game.updateHeat(world);check(!game.heatDrops[0].collected,"Collection ignored vertical separation");
    game.player.position.y=200;game.heat=1000000;game.updateHeat(world);
    check(game.heat==2200000&&game.heatDrops[0].collected,"Inclusive cube collection or uncapped foot T-ENG mismatch");
    check(game.lastHeatPickupTick==364&&game.effects.active.size()==1,"Simultaneous pickups emitted per-drop flashes instead of one actor-owned visual");
    game.spawnHeat({200,200,200},40000);game.mountedVehicle=0;game.vehicles.resize(1);game.vehicles[0].heat=1990000;game.updateHeat(world);
    check(game.vehicles[0].heat==2000000,"Vital Suit T-ENG cap missing");
    lp::Mission mission;mission.life=1000;mission.spawn={5000,0,0};mission.enemies.resize(1);auto& enemy=mission.enemies[0];enemy.enabled=1;enemy.life=100;enemy.heat=55;
    {lp::Campaign pair;auto source=mission;source.enemies.clear();pair.reset(source,world);pair.enableCoop(world);
        {lp::Campaign::ActorScope guest(pair,1);pair.spawnHeat(pair.player.position,40000);}
        pair.tick(world,{},{});
        check(pair.lastHeatPickupTick==-1&&pair.actor(1).lastHeatPickupTick==pair.ticks&&pair.actor(1).heatDrops[0].collected,
              "Guest pickup leaked into host presentation");
        lp::Campaign restored;lp::decodeCampaignState(restored,lp::encodeCampaignState(pair));
        check(lp::campaignState(restored)==lp::campaignState(pair),"Collection glow clock was lost during checkpoint restore");
    }
    enemy.type=11;game.reset(mission,world);game.damageEnemy(0,1000);
    check(game.heatDrops.size()==8&&game.heatDrops[0].speed==80&&game.heatDrops[0].upLevel==105&&game.heatDrops[0].amount==55000,"Mantis emission table mismatch");
    game.ticks=3;game.updateHeat(world);check(game.heatDrops[0].position.x>27&&game.heatDrops[0].position.x<28&&game.heatDrops[0].position.z>75,"Heat angles were not interpreted as source degrees");
    enemy.type=12;game.reset(mission,world);game.damageEnemy(0,1000);
    check(game.heatDrops.size()==5&&game.heatDrops[0].speed==70&&game.heatDrops[0].upLevel==90&&game.heatDrops[2].upLevel==60,"Generator directional emission mismatch");
    for(int type:{10,14,15,22,31}){enemy.type=type;game.reset(mission,world);game.damageEnemy(0,1000);
        check(game.heatDrops.size()==static_cast<size_t>(type==22||type==31?5:1),"Enemy emission count mismatch");}
    std::cout<<"Heat trajectories, terrain, expiry, slot reuse and collection bounds passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
