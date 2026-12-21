#include "route_pilot.hpp"
#include "campaign_data.hpp"
#include "state_codec.hpp"
#include "input_tape.hpp"
#include <algorithm>
#include <iostream>
int main(int argc,char** argv){try{
    if(argc<2)throw std::runtime_error("Supply converted assets; optional first/last mission ordinal");
    std::filesystem::path root=argv[1];auto manifest=lp::readJson(root/"manifest.json");std::map<int,lp::CollisionWorld> worlds;
    int first=argc>2?std::stoi(argv[2]):1,last=argc>3?std::stoi(argv[3]):36,passed=0;lp::Json report=lp::Json::array();
    int firstStrategy=0,lastStrategy=16;bool coop=false;
    std::filesystem::path inputTapePath;std::vector<lp::CampaignInput> inputTape;
    for(int argument=5;argument<argc;argument++){std::string option=argv[argument];if(option=="--coop")coop=true;
        else if(option=="--objective-first")firstStrategy=8;
        else if(option.starts_with("--strategy=")){firstStrategy=std::stoi(option.substr(11));lastStrategy=firstStrategy+1;}
        else if(option.starts_with("--input-tape="))inputTapePath=option.substr(13);
        else throw std::runtime_error("Unknown acceptance strategy option");}
    if(firstStrategy<0||lastStrategy>16||firstStrategy>=lastStrategy)throw std::runtime_error("Invalid acceptance strategy range");
    if(!inputTapePath.empty()){if(coop||first!=last)throw std::runtime_error("A recorded tape requires exactly one solo mission");inputTape=lp::loadInputTape(inputTapePath);firstStrategy=0;lastStrategy=1;}
    for(int ordinal=first;ordinal<=last;ordinal++){
        auto id=lp::missionId(ordinal);auto mission=lp::Mission::decode(lp::readBinary(root/lp::assetByKey(manifest["assets"],"mission.jar!/mis_"+std::to_string(id.chapter)+"_"+std::to_string(id.stage)+".mdt")["file"].get<std::string>()));
        if(!worlds.contains(mission.map))worlds[mission.map]=lp::CollisionWorld::decode(lp::readBinary(root/lp::assetByKey(manifest["assets"],"stage.jar!/stage"+std::to_string(mission.map+1)+"Area1.elv")["file"].get<std::string>()));
        auto& world=worlds.at(mission.map);lp::Campaign game;lp::Json recording,grenadeTrace,attemptReports=lp::Json::array();int strategy=0,attempts=0,lastAttempt=0,newSuitJumpTicks=0;bool alternateHooks=false;
        // Try ordinary objective/post and direct/cautious navigation strategies.
        // Avoiding visible scenery is a route choice, not changing body collision.
        // Every attempt starts from the unchanged authored mission; retries do
        // not keep resources, kills or checkpoint edits.
        // Preserve the established four control strategies first, then retry
        // unresolved routes with alternative ordinary hook angles. Every
        // attempt starts a fresh authored mission, never a fabricated checkpoint.
        std::vector<int> attemptOrder;for(int attempt=firstStrategy;attempt<lastStrategy;attempt++)attemptOrder.push_back(attempt);
        if(firstStrategy==0&&lastStrategy==16&&inputTape.empty()){
            bool resourceGoal=std::any_of(mission.triggers.begin(),mission.triggers.end(),[](const auto& trigger){return trigger.type==3;});
            bool unarmedEscape=mission.life<=100&&std::none_of(mission.weapons.begin(),mission.weapons.end(),[](const auto& weapon){return weapon.type>=0&&weapon.rounds>0;});
            int preferred=resourceGoal?(mission.heat==0?15:8):unarmedEscape?13:0;
            // Prioritize a suitable ordinary-control policy, not a mission ID,
            // stored checkpoint, desired outcome or fabricated game state.
            std::rotate(attemptOrder.begin(),attemptOrder.begin()+preferred,attemptOrder.begin()+preferred+1);
            if(unarmedEscape&&!resourceGoal){auto armed=std::find(attemptOrder.begin()+1,attemptOrder.end(),12);std::rotate(attemptOrder.begin()+1,armed,armed+1);}
        }
        for(int attempt:attemptOrder){
            strategy=attempt>=12?0:attempt%4;++attempts;lastAttempt=attempt;alternateHooks=attempt>=4;game.reset(mission,world);game.initializeMissionEntities(world);game.initializeMissionVehicle();game.missionKey=id.key();
            if(coop)game.enableCoop(world);
            for(int type:{10,11,20})if(std::any_of(game.enemies.begin(),game.enemies.end(),[&](const auto& enemy){return enemy.definition.type==type;}))game.hitTracks.load(root,manifest,type);
            lp::RoutePilot pilot((strategy&1)!=0,strategy>=2,alternateHooks,attempt>=8,attempt>=12?500+(attempt-12)*200:0,attempt==13),guestPilot=pilot;pilot.bind(world);guestPilot.bind(world);recording=lp::Json::array();grenadeTrace=lp::Json::array();
            newSuitJumpTicks=0;
            auto encode=[](const lp::CampaignInput& input){return lp::Json::array({input.forward,input.right,input.turn,input.held,input.pressed,input.pitch});};
            for(int frames=0;frames<18000&&game.phase!=lp::CampaignPhase::Success&&game.phase!=lp::CampaignPhase::Failed&&!game.allPlayersDown();frames++){
                if(!inputTape.empty()&&static_cast<size_t>(frames)>=inputTape.size())break;
                auto input=inputTape.empty()?pilot.next(game,world):inputTape[static_cast<size_t>(frames)];lp::CampaignInput guest;
                if(coop){lp::Campaign::ActorScope scope(game,1);guest=guestPilot.next(game,world);}
                bool playing=game.phase==lp::CampaignPhase::Playing;
                recording.push_back(coop?lp::Json::array({encode(input),encode(guest)}):encode(input));game.tick(world,input,guest);game.cues.clear();
                if(playing)newSuitJumpTicks+=static_cast<int>(std::count_if(game.enemies.begin(),game.enemies.end(),[](const auto& enemy){return enemy.definition.type==22&&enemy.definition.enabled&&!enemy.dead&&!enemy.removed&&enemy.action==909;}));
                for(const auto& projectile:game.projectiles)if(projectile.grenade&&(projectile.flight.ticks==1||projectile.flight.ticks==49)){
                    lp::Json trace{{"tick",game.ticks},{"sequence",projectile.sequence},{"detonate",projectile.flight.ticks==49},{"position",{projectile.position.x,projectile.position.y,projectile.position.z}},
                        {"yaw",projectile.flight.yaw},{"player",{game.player.position.x,game.player.position.y,game.player.position.z}},{"health",game.health},{"living",lp::Json::array()}};
                    for(const auto& enemy:game.enemies)if(enemy.definition.enabled&&!enemy.dead&&enemy.definition.type!=13)trace["living"].push_back({{"type",enemy.definition.type},{"hp",enemy.health},{"position",{enemy.position.x,enemy.position.y,enemy.position.z}}});
                    grenadeTrace.push_back(std::move(trace));}
            }
            auto position=game.player.position,destination=pilot.destination();
            attemptReports.push_back({{"strategy",attempt},{"completed",game.missionCompleted},{"ticks",game.ticks},{"health",game.health},{"heat",game.heat},{"kills",game.kills},{"posts",game.activePosts()},
                {"position",{position.x,position.y,position.z}},{"destination",{destination.x,destination.y,destination.z}}});
            if(game.missionCompleted)break;
        }
        auto finalState=lp::campaignState(game);
        // Replay only recorded controls. The checkpoint is captured from that
        // replay, not manufactured from the desired end state or objective.
        lp::Campaign replay;replay.reset(mission,world);replay.initializeMissionEntities(world);replay.initializeMissionVehicle();replay.missionKey=id.key();replay.hitTracks=game.hitTracks;if(coop)replay.enableCoop(world);
        lp::Json checkpoint;size_t halfway=recording.size()/2;
        auto decode=[](const lp::Json& row){lp::CampaignInput input;input.forward=row[0];input.right=row[1];input.turn=row[2];input.held=row[3];input.pressed=row[4];input.pitch=row[5];return input;};
        auto step=[&](lp::Campaign& target,size_t index){const auto& row=recording[index];
            target.tick(world,decode(coop?row[0]:row),coop?decode(row[1]):lp::CampaignInput{});target.cues.clear();};
        for(size_t index=0;index<recording.size();index++){if(index==halfway)checkpoint=lp::campaignState(replay);step(replay,index);}
        if(lp::campaignState(replay)!=finalState)throw std::runtime_error(id.key()+" recorded-input replay diverged");
        lp::Campaign resumed;resumed.hitTracks=game.hitTracks;lp::restoreCampaignState(resumed,checkpoint);
        for(size_t index=halfway;index<recording.size();index++)step(resumed,index);
        if(lp::campaignState(resumed)!=finalState)throw std::runtime_error(id.key()+" checkpoint continuation diverged");
        bool success=game.missionCompleted;passed+=success;
        if(success){auto continued=game;continued.tick(world,{0,0,0,0,lp::Confirm});if(continued.phase!=lp::CampaignPhase::Menu)throw std::runtime_error("Host result continuation failed");
            if(coop){continued=game;continued.tick(world,{},lp::CampaignInput{0,0,0,0,lp::Confirm});if(continued.phase!=lp::CampaignPhase::Menu)throw std::runtime_error("Guest result continuation failed");}}
        lp::Json result{{"mission",id.key()},{"completed",success},{"ticks",game.ticks},{"health",game.health},{"heat",game.heat},{"kills",game.kills},{"posts",game.activePosts()},{"shots",game.shots},{"hits",game.hits},{"phase",game.phase},{"position",{game.player.position.x,game.player.position.y,game.player.position.z}},{"assisted",game.assisted},{"forcedStateEdits",false}};
        result["enemies"]=lp::Json::array();for(const auto& enemy:game.enemies)result["enemies"].push_back({{"type",enemy.definition.type},{"enabled",enemy.definition.enabled},{"dead",enemy.dead},{"removed",enemy.removed},{"health",enemy.health},{"position",{enemy.position.x,enemy.position.y,enemy.position.z}}});
        result["objects"]=lp::Json::array();for(const auto& object:game.mission.objects)result["objects"].push_back({{"type",object.type},{"enabled",object.enabled},{"range",object.range},{"position",{object.position.x,object.position.y,object.position.z}}});
        result["remainingTriggers"]=game.triggerRemaining;result["triggerElapsed"]=game.triggerElapsed;result["grenadeTrace"]=grenadeTrace;
        result["world"]=finalState;result["recordedInputReplay"]=true;result["checkpointReplayMatches"]=true;result["newSuitJumpTicks"]=newSuitJumpTicks;
        result["coop"]=coop;result["networkTest"]=false;result["resultContinuation"]=success;result["guestHealth"]=coop?game.actor(1).health:-1;
        result["routeStrategy"]=std::string((strategy&1)?"optional-posts":"required-objectives")+(strategy>=2?"-cautious":"-direct")+(alternateHooks?"-alternate-hooks":"")+(lastAttempt>=8?"-objective-first":"")+(lastAttempt>=12?"-evasive-combat":"");result["attempts"]=attempts;result["attemptReports"]=attemptReports;
        result["finalStateSha256"]=lp::sha256(lp::Json::to_cbor(finalState));result["inputSha256"]=lp::sha256(lp::Json::to_cbor(recording));
        result["gameplaySha256"]=lp::gameplayFingerprint(root,manifest);result["nativeStateVersion"]=lp::nativeStateVersion;
        if(!inputTape.empty()){result["routeStrategy"]="recorded-input-tape";result["sourceInputSha256"]=lp::sha256(lp::readBinary(inputTapePath));}
        report.push_back(result);auto output=argc>4?std::filesystem::path(argv[4]):std::filesystem::absolute(argv[0]).parent_path()/"route-tests";
        lp::writeJson(output/(id.key()+"-inputs.json"),recording);lp::writeJson(output/(id.key()+"-result.json"),result);
        std::cout<<id.key()<<" ordinary-input route: "<<(success?"COMPLETE":"UNRESOLVED")<<" ticks="<<game.ticks<<" health="<<game.health<<" kills="<<game.kills<<" posts="<<game.activePosts()<<" position="<<game.player.position.x<<","<<game.player.position.z<<std::endl;
    }
    auto output=argc>4?std::filesystem::path(argv[4]):std::filesystem::absolute(argv[0]).parent_path()/"route-tests";
    lp::writeJson(output/"report.json",report);
    std::cout<<passed<<" / "<<last-first+1<<" ordinary-input routes complete; failures remain acceptance gaps (not forced script passes)\n";return passed==last-first+1?0:1;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
