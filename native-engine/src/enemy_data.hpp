#pragma once
#include "core.hpp"

namespace lp {
struct EnemyRig {const char* model;std::vector<std::string> textures;const char* animation;int deathAction;double deathSeconds,center,radius;};
inline const EnemyRig& enemyRig(int type){
    static const std::map<int,EnemyRig> rigs{
        {10,{"ak_spider",{"ak_spider.bmp"},"ak_spider_default",6,2.8,130,125}},
        {11,{"ak_mantis",{"ak_mantis.bmp"},"ak_mantis_default",2,5.6,350,350}},
        {12,{"ak_spider_generater",{"ak_spider_generater.bmp"},"ak_spider_generater",0,0,130,200}},
        {13,{"ak_spider_generater_break",{"ak_spider_generater.bmp"},"ak_spider_generater_break",0,0,130,200}},
        {14,{"ak_worm",{"ak_worm.bmp"},"ak_worm_",2,1,120,160}},
        {15,{"hm_nevec",{"hm_nevec_soldier.bmp"},"hm_nevect",11,1.9,120,70}},
        {20,{"ak_queen_mantis",{"ak_queen_mantis.bmp"},"ak_queen_mantis",15,7.2,700,700}},
        {22,{"vs_new",{"arms_01.bmp","vs_new.bmp"},"vs_new",21,2.5,280,250}},
        {23,{"cyclops",{"cyclops.bmp"},"cyclops",0,20.1,60,100}},
        {31,{"vs_old_old",{"hm_nevec_soldier.bmp","arms_01.bmp","vs_old_old.bmp"},"vs_old_old",9,1.3,250,220}}
    };
    auto found=rigs.find(type);if(found==rigs.end())throw std::runtime_error("Unsupported enemy archetype: "+std::to_string(type));return found->second;
}
inline Vec3 enemyCenter(int type,Vec3 position){position.y+=enemyRig(type).center;return position;}
inline int enemyWeaponType(int type,int configured){
    // LoadEnemyData explicitly overrides the MDT weapon field for both suits.
    if(type==22)return 2;if(type==31)return 1;if(type==23)return 3;
    return configured>=0&&configured<=3?configured:0;
}
}
