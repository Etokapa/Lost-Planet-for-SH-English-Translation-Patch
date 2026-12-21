#include "mission.hpp"
#include "skeleton.hpp"
#include "topology.hpp"
#include "camera.hpp"
#include "campaign_text.hpp"
#include <iostream>
#include <cmath>
#include <stdexcept>

void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    check(lp::mbacTriangles(4)==std::vector<std::array<size_t,3>>{{0,1,2},{2,1,3}},"MBAC quad diagonal changed");
    lp::CollisionWorld world;
    lp::CollisionTriangle ground;
    ground.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};
    ground.minimum={-10000,0,-10000};ground.maximum={10000,0,10000};world.layers[0].push_back(ground);
    check(world.ground({0,100,0},100)==0,"Flat ground query failed");
    check(!world.ground({20000,0,0},100),"Ground exists outside triangle");
    check(!world.ground({0,0,0},-1),"Ground query ignores ceiling");
    lp::Mission mission;mission.yaw=180;lp::Explorer player;player.reset(mission,world);
    // Original camera at yaw zero: +game X is screen LEFT, +Y is UP.
    // Compare the recovered Rz(180)*Ry(-yaw) basis at several bearings.
    for(double yaw:{0.0,.7,-1.2,3.14}){
        double s=std::sin(yaw),c=std::cos(yaw);
        auto view=lp::gameView({0,20,0},{s*1000,20,-c*1000});
        lp::Vec3 landmark{123,40,-789};
        double x=view[0]*landmark.x+view[4]*(landmark.y-20)+view[8]*landmark.z;
        check(std::abs(x-(-c*123+s*789))<.001,"Level handedness differs from original camera");
        check(view[5]>0,"Camera vertically inverted");
        lp::Explorer strafe;strafe.reset(mission,world);strafe.yaw=yaw;strafe.tick(world,0,1,0);
        double screenDelta=view[0]*strafe.position.x+view[8]*strafe.position.z;
        check(screenDelta>0,"Right input moves left after handedness conversion");
        lp::Explorer turn;turn.reset(mission,world);turn.yaw=yaw;turn.tick(world,0,0,1);
        double facingX=view[0]*std::sin(turn.yaw)-view[8]*std::cos(turn.yaw);
        check(facingX>0,"Right turn rotates left after handedness conversion");
        auto ahead=lp::radarOffset({},yaw,{s*1000,0,-c*1000});
        check(ahead&&std::abs((*ahead)[0])<.00001&&(*ahead)[1]<0,"Radar forward does not match screen forward");
        auto right=lp::radarOffset({},yaw,{-c*1000,0,-s*1000});check(right&&(*right)[0]>0,"Radar right mirrored");
    }
    check(!lp::radarOffset({},0,{4000,0,0}),"Radar exceeded recovered 3072-unit range");
    for(int i=0;i<30;i++)player.tick(world,1,0,0);
    check(std::abs(player.position.z+800)<.001,"30 Hz walk changed original pace");
    for(int fps:{30,60,144,1000}){
        lp::Explorer walker;walker.reset(mission,world);lp::Clock clock;
        for(int frame=0;frame<fps*10;frame++){int steps=clock.advance(1.0/fps);for(int i=0;i<steps;i++)walker.tick(world,1,0,0);}
        check(std::abs(walker.position.z+8000)<.001,"Mission walking depends on presentation FPS");}
    lp::CollisionTriangle wall;wall.vertices={lp::Vec3{-1000,-100,-900},lp::Vec3{1000,-100,-900},lp::Vec3{0,1000,-900}};
    wall.minimum={-1000,-100,-900};wall.maximum={1000,1000,-900};world.layers[2].push_back(wall);
    auto stopped=world.move({0,0,-800},{0,0,-500});check(stopped.z>-870,"Cylinder tunneled through wall");
    auto hit=world.raycast({0,200,-800},{0,200,-1000});check(hit&&std::abs(*hit-.5)<.000001,"Camera ray missed wall");
    check(!world.raycast({0,200,0},{0,300,0}),"Camera ray hit outside segment");
    for(int fps:{30,60,144,1000}){
        lp::Explorer walker;walker.reset(mission,world);walker.position=walker.previous={0,0,-800};lp::Clock clock;
        for(int frame=0;frame<fps;frame++)for(int tick=clock.advance(1./fps);tick>0;tick--)walker.tick(world,1,0,0);
        check(std::abs(walker.position.z+1600)<.001,"Visible-only camera/projectile wall incorrectly blocks player movement");
    }
    for(int layer:{3,4}){
        world.layers[layer].push_back(wall);lp::Explorer walker;walker.reset(mission,world);walker.position=walker.previous={0,0,-800};
        for(int i=0;i<30;i++)walker.tick(world,1,0,0);
        check(walker.position.z>-870,"Player crossed authored invisible/player wall");
        world.layers[layer].clear();
    }
    world.layers[2].clear();world.layers[3].push_back(wall);
    check(!world.raycast({0,200,-800},{0,200,-1000}),"Invisible body barrier incorrectly occludes the camera/projectile ray");
    check(world.raycast({0,200,-800},{0,200,-1000},lp::CollisionWorld::playerBodyLayers).has_value(),"Explicit body ray ignores invisible barrier");
    world.layers[3].clear();world.layers[2].push_back(wall);
    bool failed=false;try{lp::Mission::decode(std::vector<unsigned char>{0,1});}catch(const std::exception&){failed=true;}
    check(failed,"Truncated mission accepted");
    failed=false;try{lp::CollisionWorld::decode(std::vector<unsigned char>(20));}catch(const std::exception&){failed=true;}
    check(failed,"Invalid collision magic accepted");
    if(argc>1){
        std::filesystem::path root=argv[1];auto manifest=lp::readJson(root/"manifest.json");int missions=0,collisions=0;lp::Json catalog=lp::Json::array();
        auto texts=lp::readJson(root/"texts.json");
        for(int ordinal=1;ordinal<=36;ordinal++){
            auto id=lp::missionId(ordinal);auto briefing=lp::missionBriefing(texts,id);
            check(!briefing.title.empty()&&!briefing.goal.empty()&&!briefing.message.empty(),"Original briefing block missing");
            check(!lp::resultNarrative(texts,id,true).empty()&&!lp::resultNarrative(texts,id,false).empty(),"Original translated success/failure debrief missing");
        }
        std::cout<<"36 translated mission briefing blocks and 72 success/failure debriefs validated\n";
        for(const auto& item:manifest.at("assets")){
            std::string key=item.at("key");
            if(key.ends_with(".mdt")){
                auto m=lp::Mission::decode(lp::readBinary(root/item.at("file").get<std::string>()));++missions;
                lp::Json entry={{"key",key},{"map",m.map},{"weapons",{m.weapons[0].type,m.weapons[1].type}},{"events",lp::Json::array()},{"triggers",lp::Json::array()},{"enemies",lp::Json::array()},{"vehicles",lp::Json::array()},{"objects",lp::Json::array()}};
                for(const auto& e:m.events)entry["events"].push_back({{"number",e.number},{"type",e.type},{"parameters",e.parameters},{"next",e.next},{"text",e.text}});
                for(const auto& t:m.triggers)entry["triggers"].push_back({{"type",t.type},{"parameters",t.parameters},{"index",t.area},{"lifetime",t.lifetime}});
                for(const auto& e:m.enemies)entry["enemies"].push_back({{"type",e.type},{"enabled",e.enabled},{"routine",e.routine},{"weapon",e.weapon},{"hp",e.life},{"power",{e.power[0],e.power[1],e.power[2]}},{"defence",e.defence},{"range",e.range},{"parent",e.parent},{"cycle",e.cycle},{"offset",e.cycleOffset},{"direction",e.direction},{"yaw",e.yaw},{"movement",e.movement},{"position",{e.position.x,e.position.y,e.position.z}}});
                for(const auto& v:m.vehicles)entry["vehicles"].push_back({{"type",v.type},{"event",v.event},{"flags",v.flags}});
                for(const auto& o:m.objects)entry["objects"].push_back({{"type",o.type},{"event",o.event},{"range",o.range},{"enabled",o.enabled}});
                catalog.push_back(entry);
                std::cout<<key<<" enemies="<<m.enemies.size()<<" objects="<<m.objects.size()<<" events="<<m.events.size()<<" triggers="<<m.triggers.size()<<'\n';
                if(key=="mission.jar!/mis_1_2.mdt"||key=="mission.jar!/mis_1_3.mdt"||key=="mission.jar!/mis_1_4.mdt"){
                    std::cout<<"Mission 2 source: map="<<m.map<<" spawn="<<m.spawn.x<<","<<m.spawn.y<<","<<m.spawn.z<<" yaw="<<m.yaw<<'\n';
                    for(const auto& enemy:m.enemies)std::cout<<"  enemy type="<<enemy.type<<" enabled="<<enemy.enabled<<" routine="<<enemy.routine<<" hp="<<enemy.life<<" at="<<enemy.position.x<<","<<enemy.position.y<<","<<enemy.position.z<<'\n';
                    for(const auto& object:m.objects)std::cout<<"  object type="<<object.type<<" enabled="<<object.enabled<<" event="<<object.event<<" range="<<object.range<<" at="<<object.position.x<<","<<object.position.y<<","<<object.position.z<<'\n';
                    for(const auto& event:m.events){std::cout<<"  event "<<event.number<<" type="<<event.type<<" next="<<event.next<<" params=";for(int p:event.parameters)std::cout<<p<<",";std::cout<<" text="<<event.text<<'\n';}
                    for(const auto& trigger:m.triggers){std::cout<<"  trigger "<<trigger.event<<" type="<<trigger.type<<" index="<<trigger.area<<" params=";for(int p:trigger.parameters)std::cout<<p<<",";std::cout<<'\n';}
                }
                if(key=="mission.jar!/mis_1_1.mdt"){
                    auto e=lp::assetByKey(manifest.at("assets"),"stage.jar!/stage1Area1.elv");
                    auto w=lp::CollisionWorld::decode(lp::readBinary(root/e.at("file").get<std::string>()));
                    auto y=w.ground(m.spawn,32767);check(y.has_value(),"Mission 1 spawn has no floor");
                    check(!m.enemies.empty()&&!m.events.empty(),"Mission 1 records missing");
                    std::cout<<"Mission 1 spawn "<<m.spawn.x<<","<<m.spawn.y<<","<<m.spawn.z<<" floor="<<*y<<" yaw="<<m.yaw<<" life="<<m.life<<" TENG="<<m.heat<<'\n';
                    for(const auto& enemy:m.enemies)std::cout<<"  actor type="<<enemy.type<<" at="<<enemy.position.x<<","<<enemy.position.y<<","<<enemy.position.z<<" enabled="<<enemy.enabled<<'\n';
                    for(const auto& object:m.objects)std::cout<<"  object type="<<object.type<<" at="<<object.position.x<<","<<object.position.y<<","<<object.position.z<<" range="<<object.range<<" enabled="<<object.enabled<<'\n';
                    std::cout<<"Music="<<m.music<<" weapon="<<m.weapons[0].type<<" rounds="<<m.weapons[0].rounds<<" grenades="<<m.grenades<<'\n';
                    for(const auto& enemy:m.enemies)std::cout<<"  stats life="<<enemy.life<<" speed="<<enemy.speed<<" power="<<enemy.power[0]<<","<<enemy.power[1]<<" defence="<<enemy.defence<<" heat="<<enemy.heat<<" routine="<<enemy.routine<<" path="<<enemy.path<<'\n';
                    for(const auto& event:m.events){std::cout<<"  event "<<event.number<<" type="<<event.type<<" next="<<event.next<<" params=";for(int p:event.parameters)std::cout<<p<<",";std::cout<<" text="<<event.text<<'\n';}
                    for(const auto& trigger:m.triggers){std::cout<<"  trigger event="<<trigger.event<<" index="<<trigger.area<<" type="<<trigger.type<<" lifetime="<<trigger.lifetime<<" params=";for(int p:trigger.parameters)std::cout<<p<<",";std::cout<<'\n';}
                }
            }
            if(key.ends_with(".elv")){
                auto w=lp::CollisionWorld::decode(lp::readBinary(root/item.at("file").get<std::string>()));++collisions;
                std::cout<<key<<" ground="<<w.layers[0].size()<<" walls="<<w.layers[2].size()<<" paths="<<w.paths.size()<<" areas="<<w.areas.size()<<'\n';
            }
        }
        lp::writeJson(std::filesystem::absolute(argv[0]).parent_path()/"test-data"/"mission-catalog.json",catalog);
        for(const auto& entry:manifest.at("models")){
            auto mesh=lp::readJson(root/entry.at("file").get<std::string>());lp::Skeleton skeleton(mesh);
            auto pose=skeleton.pose(nullptr,0,0);const auto& reference=mesh.at("vertices");
            check(pose.size()*3==reference.size(),"Bind pose vertex count differs");
            for(size_t i=0;i<pose.size();i++){
                check(std::abs(pose[i].x-reference[i*3].get<double>())<8,"Bind pose X differs from recovered Java");
                check(std::abs(pose[i].y-reference[i*3+1].get<double>())<8,"Bind pose Y differs from recovered Java");
                check(std::abs(pose[i].z-reference[i*3+2].get<double>())<8,"Bind pose Z differs from recovered Java");}
        }
        for(const auto& pair:std::array<std::pair<const char*,const char*>,3>{{
                {"hm_player_lower2.mbac","hm_player.mtra"},{"hm_player_upper2.mbac","hm_player.mtra"},{"ak_spider.mbac","ak_spider_default.mtra"}}}){
            auto mesh=lp::readJson(root/lp::assetByKey(manifest.at("models"),std::string("los_objs.jar!/")+pair.first).at("file").get<std::string>());
            auto anim=lp::readJson(root/lp::assetByKey(manifest.at("animations"),std::string("los_objs.jar!/")+pair.second).at("file").get<std::string>());
            lp::Skeleton skeleton(mesh);
            for(size_t action=0;action<anim.at("actions").size();action++)for(double frame:{0.0,.5,1.0,9.75}){
                auto pose=skeleton.pose(&anim,static_cast<int>(action),frame);
                for(auto v:pose)check(std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z),"Non-finite interpolated skeletal pose");}
            if(std::string(pair.first)=="hm_player_lower2.mbac"){
                auto a=skeleton.pose(&anim,12,0),b=skeleton.pose(&anim,12,.5);bool changed=false;
                for(size_t i=0;i<a.size();i++)if(std::abs(a[i].x-b[i].x)+std::abs(a[i].y-b[i].y)+std::abs(a[i].z-b[i].z)>.01)changed=true;
                check(changed,"Intermediate presentation repeats skeletal source frame");
            }
        }
        {
            auto animation=lp::readJson(root/lp::assetByKey(manifest.at("animations"),"los_objs.jar!/hm_player.mtra").at("file").get<std::string>());
            for(const char* key:{"los_objs.jar!/hm_player_lower2.mbac","los_objs.jar!/hm_player_upper2.mbac","arm.jar!/hm_machine_gun.mbac"}){
                auto mesh=lp::readJson(root/lp::assetByKey(manifest.at("models"),key).at("file").get<std::string>());
                lp::Skeleton skeleton(mesh);lp::AnimationSample walk{12,3.5},reload{21,2.5};
                auto base=skeleton.pose(&animation,walk),mixed=skeleton.pose(&animation,walk,&reload);
                size_t vertex=0;bool upperChanged=false;
                for(size_t bone=0;bone<mesh.at("bones").size();bone++){
                    int ancestor=static_cast<int>(bone);bool upper=false;
                    while(ancestor>=0){if(ancestor==2){upper=true;break;}ancestor=mesh.at("bones").at(ancestor).at("parent");}
                    int length=mesh.at("bones").at(bone).at("length");
                    for(int n=0;n<length;n++,vertex++){
                        auto a=base[vertex],b=mixed[vertex];double difference=std::abs(a.x-b.x)+std::abs(a.y-b.y)+std::abs(a.z-b.z);
                        if(!upper)check(difference<.000001,"Reload changed original pelvis/leg vertices");else if(difference>.01)upperChanged=true;
                    }
                }
                check(upperChanged,"Reload overlay did not move original torso/weapon vertices");
            }
            std::cout<<"Original split-body/weapon meshes preserve walking pelvis and independent reload\n";
        }
        check(missions>=36&&collisions==8,"Incomplete mission/collision coverage");
        {
            auto mesh=lp::readJson(root/lp::assetByKey(manifest.at("models"),"effect2.jar!/yuki.mbac").at("file").get<std::string>());
            auto anim=lp::readJson(root/lp::assetByKey(manifest.at("animations"),"effect2.jar!/yuki.mtra").at("file").get<std::string>());
            check(anim.at("actions").at(0).at("frames")==30,"Original snowfall action is not 30 frames");
            for(const auto& polygon:mesh.at("polygons"))check((polygon.at("blend").get<int>()&6)==4,"Original snow material not additive");
            lp::Skeleton skeleton(mesh);auto a=skeleton.pose(&anim,0,0),b=skeleton.pose(&anim,0,.5);bool moved=false;
            for(size_t i=0;i<a.size();i++)if(std::abs(a[i].x-b[i].x)+std::abs(a[i].y-b[i].y)+std::abs(a[i].z-b[i].z)>.01)moved=true;
            check(moved,"Original snowfall does not animate between source frames");
            std::cout<<"Original yuki geometry, 30-frame action and additive materials verified\n";
        }
        check(manifest.value("audioVersion",0)==2,"Rebuild Windows audio assets with current converter");
        for(const auto& sound:manifest.at("sounds")){
            auto bytes=lp::readBinary(root/sound.at("file").get<std::string>());
            auto frames=sound.at("frames").get<size_t>(),start=sound.at("loopStartFrame").get<size_t>(),end=sound.at("loopEndFrame").get<size_t>();
            check(bytes.size()==44+frames*4,"PCM frame length differs from manifest");
            check(start<end&&end<=frames,"Invalid music loop bounds");
            check(sound.at("sampleRate")==32000,"Unexpected PCM conversion sample rate");
            check(frames<=static_cast<size_t>(32000*(sound.at("music").get<bool>()?180:2)),"Repeated sound effect exported");
        }
        std::cout<<missions<<" original missions and "<<collisions<<" collision worlds decoded in full\n";
        std::cout<<"33 bounded PCM clips and loop ranges validated\n";
    }
    std::cout<<"Mission validation, collision and 30 Hz walking tests passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
