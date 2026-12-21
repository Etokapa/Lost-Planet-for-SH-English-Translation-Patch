#include "campaign.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace lp {
void Campaign::updateVitality(){
    // GetHeat -> UseHeat -> RecoverLife, after combat damage. The original
    // mutates resources once per 100-ms source frame, not every native substep.
    if((ticks-1)%3!=0)return;
    if(health<=0){autoRecover=false;if(duel.enabled)heat=std::max(0,heat-450);return;} // Campaign incapacitation never heals itself.
    bool mounted=mountedVehicle>=0;
    int& life=mounted?vehicles.at(mountedVehicle).health:health;
    int& energy=mounted?vehicles.at(mountedVehicle).heat:heat;
    int maximum=mounted?4000:maximumHealth;
    if(mounted||recoverTicks==0)energy=std::max(0,energy-(mounted?1000:450));
    int frame=(ticks-1)/3,lastFrame=lastDamage>0?(lastDamage-1)/3:0;
    if(frame-lastFrame>12&&life>0)autoRecover=true;
    if(energy<=0||life>=maximum)autoRecover=false;
    if(autoRecover){life=std::min(maximum,life+20);energy=std::max(0,energy-2000);}
}
bool Campaign::spawnHeat(Vec3 position,int amount,double yaw,int speed,int upLevel){
    auto slot=std::find_if(heatDrops.begin(),heatDrops.end(),[](const HeatDrop& drop){return drop.collected||drop.expired;});
    if(slot==heatDrops.end()){
        if(heatDrops.size()>=30)return false;
        heatDrops.emplace_back();slot=std::prev(heatDrops.end());
    }
    *slot=HeatDrop{};slot->position=slot->previous=position;slot->amount=amount;
    slot->yaw=yaw;slot->speed=speed;slot->upLevel=upLevel;return true;
}
void Campaign::updateHeat(const CollisionWorld& world){
    // Duel drops are a single world pool. Update it once, then award the
    // pickup to the first eligible seat. Co-op still has independent drops.
    if(duel.enabled&&activeActor_!=0)return;
    for(auto& drop:heatDrops){
        if(drop.collected||drop.expired)continue;
        // GetHeat precedes DriveHeats in the recovered game. All three axes
        // use inclusive 200-unit bounds, including when riding a Vital Suit.
        auto inRange=[&](const PlayerState& p){return p.health>0&&std::abs(drop.position.x-p.player.position.x)<=200&&
           std::abs(drop.position.y-p.player.position.y)<=200&&std::abs(drop.position.z-p.player.position.z)<=200;};
        const int collector=inRange(*this)?activeActor_:duel.enabled&&inRange(actor(1))?1:-1;
        if(collector>=0){
            drop.collected=true;
            auto& recipient=actor(collector);
            if(recipient.mountedVehicle>=0){auto& suit=vehicles.at(recipient.mountedVehicle);suit.heat=std::min(2000000,suit.heat+drop.amount);}
            else recipient.heat=static_cast<int>(std::min<long long>(std::numeric_limits<int>::max(),static_cast<long long>(recipient.heat)+drop.amount));
            recipient.lastHeatPickupTick=ticks;
            cues.push_back({Cue::Heat,0,collector});continue;
        }
        // Preserve the original 100-ms discrete ballistic path and lifetime,
        // rather than multiplying its per-frame gravity by the new 30-Hz rate.
        // Presentation interpolates these poses independently.
        if(ticks%3!=0)continue;
        drop.previous=drop.position;
        if(drop.speed>0){drop.position.x+=std::sin(drop.yaw)*drop.speed;drop.position.z-=std::cos(drop.yaw)*drop.speed;}
        drop.speed=std::max(0,drop.speed-10);
        if(!drop.onGround){double oldY=drop.position.y;drop.position.y+=drop.upLevel;
            if(auto floor=world.ground(drop.position,oldY+150);floor&&drop.position.y<*floor){drop.position.y=*floor;drop.onGround=true;}}
        drop.upLevel=std::max(-50,drop.upLevel-30);
        if(--drop.restFrames<0){drop.restFrames=0;drop.expired=true;auto position=drop.position;position.y-=5;
            // DriveHeats -> AddSnowSplash(4) -> four additive type 11 frames
            // centered on the expired drop, not the collector's three-frame cue.
            effects.spawn(EffectKind::HeatPickup,position);}
    }
}
}
