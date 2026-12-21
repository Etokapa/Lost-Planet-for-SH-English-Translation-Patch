#include "campaign.hpp"
#include <algorithm>
namespace lp {
void Campaign::applyTesting(){
    assisted|=testing.assisted();
    if(testing.unlimitedHeat){heat=999000;if(mountedVehicle>=0)vehicles.at(mountedVehicle).heat=999000;}
    if(testing.unlimitedAmmo){
        grenades=40;
        for(auto& slot:inventory)if(slot.type>=0&&slot.type<4){const auto& definition=weaponDefinition(slot.type);slot.rounds=definition.capacity;slot.magazine=definition.clip;}
        if(weaponType>=0&&weaponType<4){const auto& definition=weaponDefinition(weaponType);rounds=definition.capacity;magazine=definition.clip;}
        if(mountedVehicle>=0)vehicles.at(mountedVehicle).missiles={5,5};
    }
}
}
