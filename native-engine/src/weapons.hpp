#pragma once
#include <array>
#include <stdexcept>

namespace lp {
// DriveBullet/DriveBullet2 move the shot before decrementing its remaining
// source frames, and disable it only when the counter becomes negative.
constexpr double projectileLifetime(int sourceRestFrames){return (sourceRestFrames+1)/10.0;}
struct WeaponDefinition {
    const char* name;const char* model;const char* sound;
    int capacity,clip,power,speed,heatCost;double lifetime,cadence;
};
// Runtime initialization in GameMain is authoritative: its type 2 is the
// chargeable energy gun, not the outdated rifle constants in SWeaponData.
inline const WeaponDefinition& weaponDefinition(int type){
    static constexpr std::array<WeaponDefinition,5> definitions{{
        {"Machine Gun","hm_machine_gun","lp_se011_1",600,20,90,8000,0,projectileLifetime(10),.2},
        {"Missile Launcher","hm_missile_launcher","lp_se014_1",100,1,1450,6000,0,projectileLifetime(14),.6},
        {"Energy Gun","hm_plasma_gun","lp_se013_2",1000,1000,500,4000,20000,projectileLifetime(20),.6},
        {"Plasma Gun","hm_rifle","lp_se015_1",1000,1000,300,4000,20000,projectileLifetime(20),.6},
        {"Hand Grenade","","lp_se013_1",40,40,2300,2250,0,2,0}
    }};
    if(type<0||type>4)throw std::runtime_error("Invalid weapon type");return definitions[type];
}
struct WeaponSlot {int type{-1},rounds{},magazine{};};
// Bullet collision changes from direct to charged blast above 15 original
// charge updates (three native ticks each), not at the charge cue's frame 15.
inline bool chargedEnergy(int ticks){return ticks>=48;}
}
