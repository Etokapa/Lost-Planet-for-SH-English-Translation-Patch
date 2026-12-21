#include "campaign.hpp"
#include "state_codec.hpp"
#include <iostream>
#include <cmath>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    std::vector<unsigned char> bytes;
    auto put=[&](unsigned value,int count){for(int i=count-1;i>=0;i--)bytes.push_back(static_cast<unsigned char>(value>>(8*i)));};
    put(1,4);put(2,4);put(3,4);bytes.insert(bytes.end(),{'t','i','p'});
    put(100,2);put(200,2);put(300,2);put(150,2);put(250,2);put(350,2);
    auto track=lp::HitTrack::decode(bytes);check(track.points.size()==1&&track.points[0].size()==2&&track.points[0][0].z==-300,"Original authored hit-point format/Z conversion differs");
    bytes.pop_back();bool rejected=false;try{lp::HitTrack::decode(bytes);}catch(const std::exception&){rejected=true;}check(rejected,"Truncated authored point data accepted");
    lp::Campaign game;lp::EnemyState soldier;soldier.definition.type=15;
    auto hit=game.enemyIntersection(soldier,{-1000,100,0},{1000,100,0});check(hit&&hit->position.x==0&&hit->priority==1000,"Soldier impact/priority must use its center, not the box face");
    check(!game.enemyIntersection(soldier,{-1000,300,0},{1000,300,0}),"Soldier hitbox extends above original limits");
    lp::EnemyState guard;guard.definition.type=23;check(game.enemyIntersection(guard,{-1000,100,0},{1000,100,0}).has_value(),"Cyclops is missing its recovered bullet AABB");
    check(!game.enemyIntersection(guard,{-1000,200,0},{1000,200,0}),"Cyclops AABB extends above original +150 limit");
    check(game.enemyBlastIntersection(soldier,{0,800,0},800)&&!game.enemyBlastIntersection(soldier,{0,801,0},800),"Blast uses an infinite-height cylinder or changed inclusive radius");
    lp::EnemyState queen;queen.definition.type=20;check(game.enemyBlastIntersection(queen,{0,1500,-105.2152},800),"Queen head is omitted from blast collision");
    if(argc>1){std::filesystem::path root=argv[1];auto manifest=lp::readJson(root/"manifest.json");
        for(int type:{10,11,20}){game.hitTracks.load(root,manifest,type);int count=type==20?16:11;
            for(int action=0;action<count;action++)for(double frame:{0.0,1.0,12.0,100.0}){
                auto points=game.hitTracks.sample(type,action,frame,{100,200,300},1.0);
                check(points.size()>=(type==10?2:type==11?4:5),"Original authored bank lacks required target/claw/body points");
                for(auto point:points)check(std::isfinite(point.x)&&std::isfinite(point.y)&&std::isfinite(point.z),"Non-finite original authored contact point");
            }
        }
        int rootFrames=0;for(const auto& entry:manifest.at("assets")){auto key=entry.at("key").get<std::string>();if(!key.starts_with("ak_spider_bone.jar!/")||!key.ends_with(".bin"))continue;
            auto bank=lp::HitTrack::decode(lp::readBinary(root/entry.at("file").get<std::string>()));for(auto point:bank.points[0]){check(point.x==0&&point.y==0&&point.z==0,"Original spider blast root is no longer zero; re-audit TransVector_64 semantics");++rootFrames;}}
        check(rootFrames==174,"Incomplete source spider blast-root proof");
        lp::EnemyState spider;spider.definition.type=10;spider.position={100,200,300};auto point=game.authoredAimPoint(spider);
        check(point&&point->x==100&&point->y==225&&point->z==300,"Spider target ignored authored point 1 or the original -150 translation");
        for(int type:{11,20}){
            lp::Mission source;source.life=1000;source.heat=1000;source.weapons[0].type=source.weapons[1].type=-1;
            lp::MissionEnemy boss;boss.type=type;boss.enabled=1;boss.life=10000;boss.power[0]=137;boss.power[1]=73;source.enemies.push_back(boss);
            lp::CollisionWorld empty;game.reset(source,empty);game.enableCoop(empty);game.hitTracks.load(root,manifest,type);
            game.actor(0).player.position=game.actor(0).player.previous={0,0,0};game.actor(1).player.position=game.actor(1).player.previous={10,0,0};
            game.enemies[0].action=type==11?210:608;if(type==20)game.enemies[0].queen.active=true;game.tick(empty,{},{});
            check(game.actor(0).health==927&&game.actor(1).health==927,"Boss body contact did not independently damage both nearby co-op players");
            lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));
            for(int i=0;i<2;i++){game.tick(empty,{},{});resumed.tick(empty,{},{});check(lp::campaignState(game)==lp::campaignState(resumed),"Boss simultaneous contact checkpoint diverged");}
            check(game.actor(0).health==927&&game.actor(1).health==927,"Boss contact bypassed independent invulnerability windows");
        }
    }
    std::cout<<"Original authored binary hit tracks, coordinate conversion, all boss actions and soldier AABB tests passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
