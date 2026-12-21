#include "campaign.hpp"
#include "source_collision.hpp"
#include "source_game_angles.hpp"
#include <algorithm>
#include <cmath>

namespace lp {
namespace {
std::optional<double> ball(Vec3 a,Vec3 b,Vec3 center,double radius){
    Vec3 d{b.x-a.x,b.y-a.y,b.z-a.z},p{a.x-center.x,a.y-center.y,a.z-center.z};
    double aa=d.x*d.x+d.y*d.y+d.z*d.z,bb=p.x*d.x+p.y*d.y+p.z*d.z,cc=p.x*p.x+p.y*p.y+p.z*p.z-radius*radius;
    if(cc<=0)return 0;if(aa<1e-9)return {};double disc=bb*bb-aa*cc;if(disc<0)return {};double t=(-bb-std::sqrt(disc))/aa;
    if(t<0||t>1)return {};return t;
}
double distance3(Vec3 a,Vec3 b){return std::sqrt((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z));}
float blastDistance(Vec3 a,Vec3 b){
    float x=static_cast<float>(a.x)-static_cast<float>(b.x),y=static_cast<float>(a.y)-static_cast<float>(b.y),z=static_cast<float>(a.z)-static_cast<float>(b.z);
    return std::sqrt(x*x+y*y+z*z);
}
}
void Campaign::damagePlayerBlast(Vec3 origin,int attacker,bool charged){
    // BombCollisionCommon/2 first use an 800-unit half-open source-space box.
    // Native Z is reflected, so its excluded face is the POSITIVE Z face.
    float p[]{static_cast<float>(player.position.x),static_cast<float>(player.position.y),-static_cast<float>(player.position.z)};
    float o[]{static_cast<float>(origin.x),static_cast<float>(origin.y),-static_cast<float>(origin.z)};
    for(int axis=0;axis<3;axis++)if(!(o[axis]-800.f<p[axis]&&p[axis]<=o[axis]+800.f))return;
    if(blastDistance(player.position,origin)>(charged?500.f:800.f))return;
    // Only the on-foot branch exempts the owner of a charged energy shot.
    // Boarding a suit before impact must not make that suit blast-immune.
    if(charged&&attacker==activeActor_&&mountedVehicle<0)return;
    int bearing=static_cast<int>(sourceGameDamageBearing(player.position,origin));
    int body=static_cast<int>(sourceGameWrap(static_cast<float>(std::remainder(player.yaw*180/3.141592653589793,360.))));
    bool behind=std::abs(sourceGameWrap(static_cast<float>(bearing-body)))>90;
    receivePlayerDamage(300,attacker,behind,true,{});
}
std::optional<Vec3> Campaign::playerProjectileIntersection(const PlayerState& actor,Vec3 from,Vec3 to)const{
    if(actor.health<=0||actor.hurtTicks>0)return {};
    bool suit=actor.mountedVehicle>=0;auto center=actor.player.position;center.y+=suit?200:150;
    auto hit=sourceBoxCollision(center,from,to,suit?Vec3{300,200,300}:Vec3{200,200,200});if(!hit)return {};
    // DriveBullet uses the feet for on-foot hit position AND distance priority;
    // mounted suits use GetCollision's face intersection instead.
    return suit?hit->position:actor.player.position;
}
std::optional<EnemyProjectileHit> Campaign::enemyIntersection(const EnemyState& enemy,Vec3 from,Vec3 to)const{
    if(enemy.bulletImmune())return {};
    std::optional<EnemyProjectileHit> closest;
    auto take=[&](Vec3 impact,Vec3 order){
        float x=static_cast<float>(order.x)-static_cast<float>(from.x),y=static_cast<float>(order.y)-static_cast<float>(from.y),z=static_cast<float>(order.z)-static_cast<float>(from.z);
        int priority=static_cast<int>(std::min(std::sqrt(x*x+y*y+z*z),2147483520.f));
        if(!closest||priority<closest->priority)closest=EnemyProjectileHit{impact,priority};
    };
    auto at=[&](double y){auto point=enemy.position;point.y+=y;return point;};
    auto box=[&](Vec3 center,Vec3 half,std::optional<Vec3> impact={},std::optional<Vec3> order={}){
        if(auto hit=sourceBoxCollision(center,from,to,half))take(impact.value_or(hit->position),order.value_or(hit->position));
    };
    // The original integer HitSp coefficients lose small 30-Hz segments.
    // Use continuous intersections with its authored regions and dispatch;
    // numeric parity with the phone's quantized predicate is not claimed.
    auto sphere=[&](Vec3 center,double radius,Vec3 impact,Vec3 order){if(ball(from,to,center,radius))take(impact,order);};
    auto effectPoint=[&](double yaw){auto p=at(150);p.x-=50*std::sin(yaw);p.z+=50*std::cos(yaw);return p;};
    switch(enemy.definition.type){
    case 10:box(at(150),{150,150,150},effectPoint(enemy.yaw));break;
    case 11:sphere(enemy.position,250,at(150),at(150));box(at(200),{150,400,150});box(at(400),{150,250,150});break;
    // Original generator impact follows the shooter's yaw, not the generator's.
    case 12:box(at(50),{150,150,150},effectPoint(player.yaw),at(50));break;
    case 14:box(at(-50),{150,200,150});break;
    case 15:box(at(100),{70,150,70},at(100),at(100));break;
    // DriveBullet falls through to its generic sphere test after these suit
    // boxes. Its scratch center is still at +200, not at the actor's feet.
    case 22:box(at(200),{150,200,150},{},enemy.position);sphere(at(200),150,at(150),at(150));break;
    case 23:box(at(-50),{150,200,150});break;
    case 31:box(at(200),{200,200,200},at(200));sphere(at(200),150,at(150),at(150));break;
    case 20:{
        auto base=enemy.position;base.y=-165;
        if(auto hit=ball(from,to,base,500))take(interpolate(from,to,*hit),at(150));
        base.y=300;box(base,{250,600,250});
        // Mgr3d.transform truncates the authored head vector before rotation.
        auto head=at(895);head.x+=std::sin(enemy.yaw)*105;head.z-=std::cos(enemy.yaw)*105;sphere(head,600,head,head);
        if(hitTracks.contains(20)){auto [action,frame]=enemy.animation(0);auto points=hitTracks.sample(20,action,frame,enemy.position,enemy.yaw);
            constexpr double radii[]{400,400,200,200,400};
            for(size_t i:{0u,2u,1u,3u,4u})if(i<points.size())sphere(points[i],radii[i],points[i],points[i]);}
        break;}
    default:break;
    }
    return closest;
}
bool Campaign::enemyBlastIntersection(const EnemyState& enemy,Vec3 origin,double radius)const{
    if(enemy.bulletImmune())return false;
    // BombCollisionCommon/2 deliberately do not raycast walls. They use a
    // three-dimensional radius, not the old native infinite-height XZ cylinder.
    float limit=static_cast<float>(radius);
    // Ordinary enemies include an exact-radius hit. Queen uses strict '<'
    // for every one of her regions in both BombCollisionCommon routines.
    if(enemy.definition.type!=20)return blastDistance(enemy.position,origin)<=limit;
    if(blastDistance(enemy.position,origin)<limit)return true;
    auto point=enemy.position;point.y=-165;if(blastDistance(point,origin)<limit)return true;
    point.y=-298;if(blastDistance(point,origin)<limit)return true;
    point=enemy.position;point.y+=895;point.x+=std::sin(enemy.yaw)*105;point.z-=std::cos(enemy.yaw)*105;
    if(blastDistance(point,origin)<limit)return true;
    if(hitTracks.contains(20)){auto [action,frame]=enemy.animation(0);for(auto position:hitTracks.sample(20,action,frame,enemy.position,enemy.yaw))if(blastDistance(position,origin)<limit)return true;}
    return false;
}
void Campaign::authoredContact(const EnemyState& enemy){
    int type=enemy.definition.type;if(!hitTracks.contains(type)||enemy.dead||enemy.bulletImmune()||!enemy.definition.enabled||enemy.action==200)return;
    auto [action,frame]=enemy.animation(0);auto points=hitTracks.sample(type,action,frame,enemy.position,enemy.yaw);
    // AI picks one target, but the shared world must test every player's body.
    // Keep independent damage/invulnerability/resource contexts for both peers.
    for(int id=0;id<actorCount();id++){
    ActorScope victim(*this,id);
    bool touching=false;
    if(type==11){
        touching=std::abs(enemy.position.y-player.position.y)<100&&distance3(enemy.position,player.position)<275;
        constexpr double radii[]{400,400,400,400};
        for(size_t i=0;i<std::min(points.size(),std::size(radii));i++){
            auto point=points[i];if(i==1)point.y-=100;
            double radius=radii[i];if(missionKey=="3-4"&&(i==1||i==3))radius=350;
            touching|=distance3(point,player.position)<radius;}
        bool heavy=enemy.action==205||enemy.action==206||enemy.action==207||enemy.action==208||enemy.action==211||enemy.action==212;
        if(touching)damagePlayerContact(mountedVehicle>=0?(heavy?800:200):enemy.definition.power[heavy?0:1],enemy.position,heavy);
    }else if(type==20){
        touching=blastDistance(enemy.position,player.position)<500;constexpr double radii[]{300,600,700,700,600};
        for(size_t i=0;i<std::min(points.size(),std::size(radii));i++)touching|=blastDistance(points[i],player.position)<radii[i];
        bool heavy=action>=6&&action<=11;
        if(touching)damagePlayerContact(mountedVehicle>=0?(heavy?750:300):enemy.definition.power[heavy?0:1],enemy.position,heavy);
    }
    }
}
}
