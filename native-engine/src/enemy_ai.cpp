#include "campaign.hpp"
#include "worm_ai.hpp"
#include "mantis_ai.hpp"
#include "source_collision.hpp"
#include "enemy_muzzle.hpp"
#include "enemy_contact.hpp"
#include <algorithm>
#include <cmath>

namespace lp {
void Campaign::updateGenerators(){
    // GameMain.DriveEnemyGenerateSpiderCommom runs on the original 10 Hz
    // clock and reuses the linked child slots, never allocating extra actors.
    if((ticks-1)%3)return;
    for(size_t i=0;i<enemies.size();i++){
        auto& generator=enemies[i];const auto& source=generator.definition;
        if(source.type!=12||!source.enabled||generator.dead||source.cycle<=0||
            ((ticks-1)/3)%source.cycle!=source.cycleOffset)continue;
        for(auto& child:enemies){
            if(child.definition.type!=10||child.definition.parent!=static_cast<int>(i)||
                (child.definition.enabled&&!child.removed))continue;
            child.dead=child.removed=child.deathNotified=child.attackHit=child.reservedSpawn=false;
            child.impactTick=-1;
            child.definition.enabled=1;child.health=child.definition.life;
            child.age=child.stateTime=child.angered=0;child.action=104;child.randomStep=-1;
            child.spider.surface=source.direction==11||source.direction==12?source.direction:10;child.spider.afterSurface=10;
            child.spider.generatorPosition=generator.position;child.spider.generatorNormal={};
            child.spider.serialFrame=0;child.spider.visual.motion.substep=0;child.spider.visual.motion.ending=false;
            break;
        }
    }
}

void Campaign::updateSoldier(EnemyState& enemy,const CollisionWorld& world){
    bool nevec=enemy.definition.type==15,shooting=false;
    if(nevec)shooting=updateNevec(enemy,world);
    else if(enemy.definition.type==31)shooting=updateOldSuit(enemy,world);
    else if(enemy.definition.type==22)shooting=updateNewSuit(enemy,world);
    bool sourceUpdate=nevec?enemy.nevec.substep==1:enemy.action==909?(ticks-1)%3==0:enemy.suit.motion.substep==1;
    if(!nevec&&shooting&&sourceUpdate)enemy.soldierAimHistory=random(9);
    enemy.shotCooldown=std::max(0.0,enemy.shotCooldown-tickSeconds);
    // Bandaro's shot routine deliberately has no pre-shot obstruction/range
    // test. Its projectile still collides with world geometry normally.
    if(shooting&&sourceUpdate){
        bool suit=enemy.definition.type==22||enemy.definition.type==31;
        int sourceFrame=(ticks-1)/3,side=(sourceFrame&2)==2?0:1;
        bool ready=suit?enemy.suit.arms[side].ready:enemy.shotCooldown<=1e-9&&sourceFrame%5==0;
        if(ready){
            int type=enemyWeaponType(enemy.definition.type,enemy.definition.weapon);
            const auto& spec=weaponDefinition(type);
            // Moving Nevec shots follow collision at the source endpoint, not
            // the first third of the desktop interpolation towards it.
            auto root=nevec?enemy.nevec.target:suit?enemy.suit.motion.target:enemy.position;
            auto start=root,end=player.position;
            if(!playerHistory.empty()){auto history=std::min(enemy.soldierAimHistory,static_cast<int>(playerHistory.size())-1);end=playerHistory[static_cast<size_t>(history)];}
            else end=player.position;
            if(nevec)end.y+=150; // Suits use historical feet, not the soldier's raised target.
            if(suit)start=enemySuitMuzzle(root,enemy.yaw,side);
            else start.y=root.y+150;
            // Nevec queries GROUND and VISIBLE; DVital queries only GROUND;
            // Bandaro does not pre-test obstruction. No extra range cutoff.
            bool blocked=enemy.definition.type!=22&&(sourceCollision(world,start,end,0)||(nevec&&sourceCollision(world,start,end,2)));
            if(!blocked){
                Vec3 delta{end.x-start.x,end.y-start.y,end.z-start.z};
                double length=std::sqrt(delta.x*delta.x+delta.y*delta.y+delta.z*delta.z);
                if(length>1){projectiles.push_back({start,start,{delta.x/length*spec.speed,delta.y/length*spec.speed,delta.z/length*spec.speed},spec.lifetime,spec.power,++shotSequence,false,type,enemy.definition.type==22?300:0,-1});cues.push_back({Cue::Shot,type});
                    if(!suit)effects.spawn(muzzleEffect(type),start,enemy.yaw);else if(enemy.definition.type==22)++effects.emitted[static_cast<size_t>(muzzleEffect(type))];}
                if(suit)fireSuitArm(enemy.suit.arms[side]);else enemy.shotCooldown=std::max(.5,spec.cadence);
                enemy.shotSide=side;
            }
        }
    }
    if(!nevec)for(int id=0;id<actorCount();id++){
        ActorScope victim(*this,id);
        // RespDamageVital has no suit-versus-suit body damage branch. Keep
        // independent on-foot co-op victims, not only the nearest AI target.
        if(mountedVehicle<0&&suitBodyContact(enemy.position,player.position))
            damagePlayerContact(enemy.definition.type==31?500:enemy.definition.power[0],enemy.position,true,enemy.definition.power[0]);
    }
}

}
