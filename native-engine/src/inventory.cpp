#include "campaign.hpp"
#include <algorithm>
#include <cmath>

namespace lp {
void Campaign::equip(int slot){
    if(slot<0||slot>1||inventory[slot].type<0)return;
    pendingSwap=-1;
    inventory[activeSlot]={weaponType,rounds,magazine};activeSlot=slot;
    weaponType=inventory[slot].type;rounds=inventory[slot].rounds;magazine=inventory[slot].magazine;
    reloadTicks=chargeTicks=0;attackCooldown=0;
}
int Campaign::nearbyPickup()const{
    int nearest=-1;double best=1e30;
    for(size_t i=0;i<pickups.size();i++){const auto& pickup=pickups[i];if(!pickup.enabled)continue;
        double range=std::hypot(pickup.definition.position.x-player.position.x,pickup.definition.position.z-player.position.z);
        if(range<=best&&std::abs(pickup.definition.position.x-player.position.x)<=350&&std::abs(pickup.definition.position.z-player.position.z)<=350&&std::abs(pickup.definition.position.y-player.position.y)<=350){best=range;nearest=static_cast<int>(i);}}
    return nearest;
}
bool Campaign::pickupOrSwap(bool allowVehicle){
    inventory[activeSlot]={weaponType,rounds,magazine};
    int nearest=nearbyPickup();
    if(nearest<0){if(allowVehicle&&nearbyVehicle()>=0)return mountOrExit();int other=activeSlot^1;if(inventory[other].type<0)return false;
        pendingSwap=other;pickupState=20;pickupTicks=15;reloadTicks=chargeTicks=0;cues.push_back({Cue::Pickup,0,activeActor_});return true;}
    auto& pickup=pickups[nearest];int type=pickup.definition.type;
    if(type<0||type>4)throw std::runtime_error("Unsupported ground weapon type");
    if(type==4){pickupState=28;grenades=std::min(40,grenades+std::max(0,pickup.definition.rounds));pickup.enabled=false;}
    else{
        const auto& spec=weaponDefinition(type);int owned=-1;
        for(int i=0;i<2;i++)if(inventory[i].type==type){owned=i;break;}
        if(owned>=0){auto& slot=inventory[owned];
            pickupState=owned==activeSlot?23:24;
            slot.rounds=type>=2?spec.capacity:std::min(spec.capacity,slot.rounds+std::max(0,pickup.definition.rounds));
            // MoveMan3 state 24 merges holstered ammunition without reloading
            // its magazine. State 23 refills only the selected weapon.
            if(owned==activeSlot)slot.magazine=std::min(spec.clip,slot.rounds);
            if(owned==activeSlot){rounds=slot.rounds;magazine=slot.magazine;}pickup.enabled=false;
        }else{
            int slot=inventory[activeSlot].type<0?activeSlot:inventory[activeSlot^1].type<0?(activeSlot^1):activeSlot;
            pickupState=slot==activeSlot?21:22;
            auto old=inventory[slot];int incoming=type>=2?spec.capacity:std::clamp(pickup.definition.rounds,0,spec.capacity);
            if(slot==activeSlot){weaponType=type;rounds=incoming;magazine=std::min(incoming,spec.clip);inventory[slot]={weaponType,rounds,magazine};}
            else{int previous=activeSlot;inventory[slot]={type,incoming,std::min(incoming,spec.clip)};equip(slot);
                if(inventory[previous].type>=0&&inventory[previous].type<2&&inventory[previous].rounds<=0)inventory[previous]={};}
            // Swapping a full inventory leaves the old usable weapon on the
            // same ground slot. Never discard another weapon's ammunition.
            pickup.enabled=old.type>=2||(old.type>=0&&old.rounds>0);
            if(pickup.enabled)pickup.definition={old.type,old.rounds,player.position};
        }
    }
    if(duel.enabled)actor(1-activeActor_).pickups=pickups;
    reloadTicks=chargeTicks=0;pickupTicks=15;pendingSwap=-1;cues.push_back({Cue::Pickup,0,activeActor_});return true;
}
}
