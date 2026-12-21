#include "campaign.hpp"
#include "state_codec.hpp"
#include "source_collision.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <set>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
lp::CollisionWorld flatCpuWorld(){lp::CollisionWorld world;lp::CollisionTriangle floor;floor.vertices={lp::Vec3{-100000,0,-100000},lp::Vec3{100000,0,-100000},lp::Vec3{0,0,100000}};floor.expanded=floor.vertices;floor.normal={0,4096,0};floor.minimum={-100000,0,-100000};floor.maximum={100000,0,100000};world.layers[0].push_back(floor);return world;}
lp::CollisionWorld motionWorld(bool floor,int walls){auto world=floor?flatCpuWorld():lp::CollisionWorld{};
    for(auto& triangle:world.layers[0]){for(auto& point:triangle.vertices)point.y=75;triangle.expanded=triangle.vertices;triangle.minimum.y=triangle.maximum.y=75;}
    auto wall=[&](int layer,double x){lp::CollisionTriangle triangle;triangle.vertices={lp::Vec3{x,-2000,-2000},lp::Vec3{x,2000,-2000},lp::Vec3{x,0,2000}};triangle.expanded=triangle.vertices;triangle.normal={-4096,0,0};triangle.minimum={x,-2000,-2000};triangle.maximum={x,2000,2000};world.layers[layer].push_back(triangle);};
    if(walls>=1&&walls<=3)wall(4,walls==3?5:10);if(walls==2||walls==3)wall(3,walls==3?10:5);if(walls==4)wall(2,5);return world;}
int main(int argc,char** argv){try{
    if(argc==3&&std::string(argv[1])=="--damage-reference"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original CPU damage trace");std::string line;int cpus=0,spiders=0;
        while(std::getline(file,line)){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;row>>tag;if(tag!="damage")continue;
            int type,life,amount,vehicle,after,dum,vit,kills;check(static_cast<bool>(row>>type>>life>>amount>>vehicle>>after>>dum>>vit>>kills),"Malformed original damage row");
            lp::Mission source;source.life=1000;source.heat=500;lp::Campaign game;auto world=flatCpuWorld();game.reset(source,world);
            if(type==30){
                check(after==life&&!dum&&vit==vehicle&&!kills,"Original CPU damage bypass changed");
                game.enableDuel(world,{1000,0,0},0,90,true);
                {lp::Campaign::ActorScope rival(game,1);game.health=life;}
                auto before=lp::campaignState(game);
                {lp::Campaign::ActorScope rival(game,1);game.damagePlayer(amount,0,lp::Vec3{},vehicle!=0);}
                check(lp::campaignState(game)==before,"Training CPU damage mutated health, action, score or latches");
                ++cpus;
            }else{
                lp::EnemyState enemy;enemy.definition.type=10;enemy.definition.enabled=1;enemy.definition.life=life;enemy.health=life;game.enemies.push_back(enemy);
                game.damageEnemy(0,vehicle?200:amount,true);
                check(game.enemies[0].health==after&&game.enemies[0].hitPending==(dum!=0)&&!vit&&game.kills==kills,"Nonfatal original spider positive control differs");++spiders;
            }
        }
        check(cpus==24&&spiders==4,"Incomplete original damage reference");
        for(int mode=0;mode<3;mode++)for(int actor=0;actor<(mode?2:1);actor++){
            lp::Mission source;source.life=1000;source.heat=500;lp::Campaign game;auto world=flatCpuWorld();game.reset(source,world);
            if(mode==1)game.enableCoop(world);if(mode==2)game.enableDuel(world,{1000,0,0},0,90,false);
            {lp::Campaign::ActorScope victim(game,actor);game.damagePlayer(100,actor^1);check(game.health==900&&game.hitReactionTicks>0,"CPU immunity leaked into a human player");}
        }
        std::cout<<cpus<<" original immune CPU damage cases and "<<spiders<<" spider controls matched; real player damage isolation passed\n";return 0;
    }
    if(argc==3&&std::string(argv[1])=="--poses"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original CPU pose trace");std::string line;int poses=0,uppers=0;
        while(std::getline(file,line)){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;row>>tag;
            if(tag=="cpuPose"){
                float angle,prior,pitch,yaw,upperPitch,upperYaw,objectYaw;int moving,firing,backwards,frame,action,poseFrame,direction;
                check(static_cast<bool>(row>>angle>>prior>>moving>>firing>>backwards>>frame>>action>>poseFrame>>pitch>>yaw>>upperPitch>>upperYaw>>direction>>objectYaw),"Malformed original pose row");
                lp::CpuRivalPose seed;seed.pitch=12.75f;seed.yaw=prior;auto actual=lp::cpuRivalMovingPose(seed,25.75f,angle,0,0,frame,moving,firing,backwards);
                check(actual.action==action&&actual.frame==poseFrame&&actual.direction==direction&&actual.pitch==pitch&&actual.yaw==yaw&&actual.upperPitch==upperPitch&&actual.upperYaw==upperYaw&&lp::sourceGameWrap(137.25f+lp::cpuRivalUpperOffset(actual.action))==objectYaw,"Original relative pose or upper-object mapping differs");++poses;
            }else if(tag=="cpuUpper"){int action;float yaw,expected;check(static_cast<bool>(row>>action>>yaw>>expected),"Malformed original upper-object row");
                check(lp::sourceGameWrap(yaw+lp::cpuRivalUpperOffset(action))==expected,"SetRivalAnim whole-object orientation differs");++uppers;}
        }
        check(poses==1080&&uppers==135,"Incomplete original CPU pose reference");
        lp::Campaign game;lp::Mission source;source.life=1000;source.heat=500;game.reset(source,flatCpuWorld());game.enableDuel(flatCpuWorld(),{1000,0,0},0,90,true);
        auto& brain=game.duel.cpu;brain.motionActive=brain.poseActive=true;brain.clock=5;brain.pose.action=brain.previousPose.action=11;brain.pose.frame=4;brain.previousPose.frame=3;
        {lp::Campaign::ActorScope rival(game,1);auto sample=game.playerAnimation(.5);check(sample.lower.action==11&&sample.lower.frame==3.5&&sample.upper.action==11&&std::abs(game.playerUpperYawOffset()+3.141592653589793/2)<1e-9,"Live CPU presentation lost pose interpolation or upper/leg separation");}
        check(!game.usesCpuRivalPose()&&game.playerUpperYawOffset()==0,"CPU pose changed the human profile");
        brain.pose.action=brain.previousPose.action=12;brain.pose.frame=0;brain.previousPose.frame=15;
        {lp::Campaign::ActorScope rival(game,1);auto sample=game.playerAnimation(.5);check(sample.lower.frame==15.5,"CPU locomotion interpolated backward at its loop seam");}
        auto before=lp::campaignState(game),bad=before;bad["duel"]["cpu"]["pose"]["action"]=100;bool rejected=false;try{lp::restoreCampaignState(game,bad);}catch(const std::exception&){rejected=true;}check(rejected&&lp::campaignState(game)==before,"Malformed CPU pose mutated the checkpoint");
        std::cout<<poses<<" original CPU relative poses and "<<uppers<<" upper-object orientations matched; live interpolation/separation and rejection passed\n";return 0;
    }
    if(argc==3&&std::string(argv[1])=="--motion"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original CPU motion trace");std::string line;int collisions=0,moves=0;
        auto point=[](const lp::Json& j){return lp::Vec3{j[0],j[1],j[2]};};auto close=[](lp::Vec3 a,lp::Vec3 b){return std::max({std::abs(a.x-b.x),std::abs(a.y-b.y),std::abs(a.z-b.z)})<.003;};
        while(std::getline(file,line))if(line.starts_with("{")){
            auto row=lp::Json::parse(line);auto world=motionWorld(row.at("floor"),row.value("walls",0));lp::Mission source;source.life=1000;source.heat=500;source.footOffset=7;source.weapons[0].type=source.weapons[1].type=-1;
            if(row.contains("collision")){
                if(row.at("boundary").get<bool>())source.objects.push_back({6,1,0,0,0,{}}); // Disabled boundary still owns the source global.
                int prior=row.at("prior");auto step=lp::sourceRivalStep({0,100,0},prior==0?lp::Vec3{0,100,0}:lp::Vec3{-5,120,0},{30,0,0},row.at("upper"),row.at("rival"),prior!=0,world,source);
                if(!close(step.position,point(row.at("position")))||step.enemyUpper!=row.at("afterUpper").get<int>()||step.rivalUpper!=row.at("afterRival").get<int>()||step.grounded!=row.at("grounded").get<bool>()||step.wallHit!=row.at("wallHit").get<bool>())
                    throw std::runtime_error("CPU collision differs: "+row.dump()+" native="+lp::Json({step.position.x,step.position.y,step.position.z,step.enemyUpper,step.rivalUpper,step.grounded,step.wallHit}).dump());
                ++collisions;continue;
            }
            int action=row.at("action"),frame=row.at("frame");double yaw=row.at("yaw");source.spawn=point(row.at("player"));if(action==1011)source.objects.push_back({1,0,1,0,0,point(row.at("tag"))});
            lp::Campaign game;game.reset(source,world);game.enableDuel(world,{137,100,299},yaw*3.141592653589793/180,90,true);game.ticks=frame*3;game.seconds=game.ticks*lp::tickSeconds;
            auto& rival=game.actor(1);rival.player.position=rival.player.previous={137,100,299};rival.player.yaw=rival.player.previousYaw=yaw*3.141592653589793/180;rival.player.grounded=true;
            auto& brain=game.duel.cpu;brain.action=action;brain.frame=frame;brain.clock=frame*3;brain.remaining=action==1011?6:lp::cpuRivalDuration(action)-frame*3;brain.destination=point(row.at("tag"));brain.heading=rival.player.yaw;brain.post=action==1011?0:-1;
            for(int tick=0;tick<3;tick++){lp::Campaign resumed;lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));game.tick(world,{},{});resumed.tick(world,{},{});check(lp::campaignState(game)==lp::campaignState(resumed),"CPU moving partial-step checkpoint diverged");}
            if(!close(rival.player.position,point(row.at("position")))||std::abs(std::remainder(rival.player.yaw-row.at("angle").get<double>()*3.141592653589793/180,6.283185307179586))>1e-5||brain.enemyUpper!=row.at("upper").get<int>()||brain.rivalUpper!=row.at("rival").get<int>()||
                rival.player.grounded!=row.at("grounded").get<bool>()||(brain.remaining==0)!=row.at("ending").get<bool>()||game.duel.points[1]!=row.at("points").get<int>())
                throw std::runtime_error("CPU live movement differs: "+row.dump()+" native="+lp::Json({rival.player.position.x,rival.player.position.y,rival.player.position.z,rival.player.yaw*180/3.141592653589793,brain.enemyUpper,brain.rivalUpper,rival.player.grounded,brain.remaining,game.duel.points[1]}).dump());
            check(brain.poseActive&&brain.pose.action==row.at("pose").get<int>()&&brain.pose.frame==row.at("poseFrame").get<int>()&&brain.pose.pitch==row.at("relativePitch").get<float>()&&brain.pose.yaw==row.at("relativeYaw").get<float>()&&brain.walkFrames==row.at("walkFrames").get<int>()&&brain.frame==frame+1,"Live CPU movement did not submit the original pose/counter state");
            ++moves;
        }
        check(collisions==360&&moves==180,"Incomplete CPU collision/movement reference");
        auto world=motionWorld(true,0);lp::Mission source;source.life=1000;source.heat=500;source.objects.push_back({1,0,1,0,0,{1000,75,-1200}});lp::Campaign pending;pending.reset(source,world,17);pending.enableDuel(world,{137,75,299},0,90,true);
        pending.duel.cpu.action=1011;pending.duel.cpu.remaining=6;pending.duel.cpu.destination=source.objects[0].position;pending.duel.cpu.post=0;auto seed=pending.rng;
        for(int tick=0;tick<12;tick++)pending.tick(world,{},{});check(pending.duel.cpu.action==1011&&pending.duel.cpu.remaining>0&&pending.rng==seed,"Post task expired into another random order before arrival");
        auto before=lp::campaignState(pending),bad=before;bad["duel"]["cpu"]["enemyUpper"]=-101;bool rejected=false;try{lp::restoreCampaignState(pending,bad);}catch(const std::exception&){rejected=true;}check(rejected&&lp::campaignState(pending)==before,"Malformed CPU vertical state changed the world");
        std::cout<<collisions<<" original CPU collisions and "<<moves<<" live movement states / 540 native updates with checkpoints matched; persistent post task passed\n";return 0;
    }
    if(argc==3&&std::string(argv[1])=="--post-return"){
        std::ifstream file(argv[2]);check(file.good(),"Missing original post return trace");std::string line;int count=0;lp::Campaign game,resumed;
        while(std::getline(file,line))if(line.starts_with("postReturn,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int start,frame,pose,returning,army,up,points,heat;
            check(static_cast<bool>(row>>tag>>start>>frame>>pose>>returning>>army>>up>>points>>heat),"Malformed post return row");
            if(frame==0){lp::Mission source;source.life=1000;source.heat=500;source.objects.push_back({1,0,1,0,0,{}});
                game.reset(source,{});game.enableDuel({}, {350,0,0},0,90,true);game.duel.points[0]=game.duel.displayedPoints[0]=300;
                game.posts[0].owner=0;game.posts[0].raiseTicks=start*3;game.posts[0].active=start==24;
                game.duel.cpu.action=1011;game.duel.cpu.remaining=3;game.duel.cpu.post=0;
                auto before=game.actor(1).player.position;auto input=game.rivalPilot({});
                check(input.held==0&&game.actor(1).postAction<0&&game.actor(1).player.position.x==before.x,"CPU handoff incorrectly kneels or teleports");
                check(game.duel.points[1]==100&&game.posts[0].owner==0&&game.duel.pendingCpuPost==0,"CPU signal was not deferred until the post stage");game.processCpuPostSignal();}
            for(int tick=0;tick<3;tick++){
                // Every native substep is serializable, including the extra
                // zero-frame callback and both directions of return animation.
                lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));
                lp::advancePostReturn(game.posts[0]);lp::advancePostReturn(resumed.posts[0]);
                check(lp::campaignState(game)==lp::campaignState(resumed),"Post return partial-step checkpoint diverged");}
            const auto& post=game.posts[0];
            check(post.raiseTicks==pose*3&&post.returning==(returning!=0)&&post.owner==army-1&&post.captures==up&&game.duel.displayedPoints[0]==points&&game.duel.points[0]==300&&heat==0&&game.heat==500000&&game.actor(1).heat==500000,"Native CPU return differs from original DriveDataPost");++count;
        }check(count==204,"Incomplete original post return samples");
        auto baseline=lp::campaignState(game),bad=baseline;bad["posts"][0]["returnTicks"]=148;bool rejected=false;
        try{lp::restoreCampaignState(game,bad);}catch(const std::exception&){rejected=true;}
        check(rejected&&lp::campaignState(game)==baseline,"Malformed return clock mutated the world");
        // Supplied mid-rise fixture: a CPU reach must not cancel an already
        // running auto-rise, reward the former player, or award a second 250.
        auto world=flatCpuWorld();lp::Mission source;source.life=1000;source.heat=500;source.weapons[0].type=source.weapons[1].type=-1;
        source.objects.push_back({1,0,1,0,0,{}});lp::MissionEnemy guard;guard.type=23;guard.number=0;source.enemies.push_back(guard);
        lp::Campaign pending;pending.reset(source,world);pending.enableDuel(world,{350,0,0},0,90,true);
        pending.posts[0].owner=0;pending.posts[0].activator=0;pending.posts[0].rising=true;pending.posts[0].raiseTicks=36;
        auto guardiansBefore=lp::campaignState(pending).at("enemies");
        pending.captureCpuPost(0);pending.duel.training=false; // Passive second actor; isolate the post callback, not AI play.
        check(lp::campaignState(pending).at("enemies")==guardiansBefore,"CPU post signal invented a guardian allegiance change");
        for(int tick=1;tick<=183;tick++){pending.tick(world,{},{});pending.cues.clear();
            const int expectedHeat=500000-450*((tick+2)/3); // Source vitality runs on ticks 1,4,7,...
            check(pending.heat==expectedHeat&&pending.actor(1).heat==expectedHeat,"CPU return incorrectly rewarded the former player or CPU with T-ENG");
            if(tick==36)check(!pending.posts[0].rising&&pending.posts[0].returning&&pending.posts[0].raiseTicks==72&&pending.posts[0].captures==1,"Pending return preempted source auto-rise");}
        check(pending.posts[0].active&&!pending.posts[0].returning&&pending.posts[0].captures==2&&pending.duel.points[1]==100,"CPU return did not finish once or received player capture points");
        std::cout<<count<<" original CPU return frames / 612 native substeps and checkpoints matched; 183-tick pending-rise fixture passed\n";return 0;
    }
    if(argc>1){std::ifstream file(argv[1]);check(file.good(),"Missing original CPU order trace");std::string line;int count=0;
        while(std::getline(file,line))if(line.starts_with("cpuOrder,")){
            std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int choice,post,grenade,range,tagged,action,afterTag,afterPost,afterGrenade,hundreds,purposes;
            check(static_cast<bool>(row>>tag>>choice>>post>>grenade>>range>>tagged>>action>>afterTag>>afterPost>>afterGrenade>>hundreds>>purposes),"Malformed original CPU row");
            check(lp::cpuRivalDecision(choice,post,grenade,range)==action,"CPU request differs from original");
            check(afterTag==(choice<60)&&afterPost==(action==1011?280:post)&&afterGrenade==(action==1004?100:grenade)&&hundreds==1&&purposes==!tagged,"Original CPU tag/delay/RNG contract differs");++count;
        }check(count==3200,"Incomplete original CPU order comparison");std::cout<<count<<" original CPU order/tag/delay/RNG cases matched\n";
    }
    auto world=flatCpuWorld();
    lp::Mission mission;mission.life=1000;mission.heat=1000;mission.grenades=40;mission.weapons[0]={0,600};mission.weapons[1].type=-1;
    lp::Campaign game,resumed;game.reset(mission,world,17);game.enableDuel(world,{1000,0,0},0,90,true);
    std::set<int> actions;
    for(int tick=1;tick<=1800;tick++){
        game.tick(world,{},{});game.cues.clear();actions.insert(game.duel.cpu.action);
        if(tick==257)lp::decodeCampaignState(resumed,lp::encodeCampaignState(game));
        else if(tick>257){resumed.tick(world,{},{});resumed.cues.clear();check(lp::campaignState(game)==lp::campaignState(resumed),"CPU partial action/RNG checkpoint diverged");}
    }
    check(actions.contains(1001)&&actions.contains(1008)&&actions.contains(1009)&&actions.contains(1004)&&actions.contains(1012),"CPU live actions did not exercise source advance/strafe/grenade/retreat");
    check(game.duel.cpu.releases>0&&game.actor(1).shots==0,"CPU failed to throw or retained heuristic continuous gunfire");
    {lp::Campaign close;close.reset(mission,world,17);close.enableDuel(world,{1000,0,0},0,90,true);
        close.duel.cpu.action=1001;close.duel.cpu.remaining=30;close.duel.cpu.destination={0,0,-4000};
        close.player.position={1000,0,300};
        check(close.rivalPilot(world).forward==0&&close.duel.cpu.remaining==2,"CPU stopped against stale TagPos instead of the live player");}
    auto before=lp::campaignState(game),bad=before;bad["duel"]["cpu"]["action"]=999;bool rejected=false;
    try{lp::restoreCampaignState(game,bad);}catch(const std::exception&){rejected=true;}
    check(rejected&&lp::campaignState(game)==before,"Bad CPU action mutated world state");
    std::cout<<"1800 native CPU ticks, recovered live actions and exact mid-action checkpoint/RNG continuation passed; grenade releases="<<game.duel.cpu.releases<<'\n';return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
