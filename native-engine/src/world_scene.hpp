#include "camera.hpp"
#include "campaign_data.hpp"
#include "arena.hpp"
#include "sound_bank.hpp"
#include "input_labels.hpp"
#include "hud_atlas.hpp"
#include "anchor_math.hpp"
#include "player_shot.hpp"
#include "enemy_death.hpp"
#include "enemy_muzzle.hpp"
#include "post_beacon.hpp"
#include "source_collision.hpp"
#include "world_presentation.hpp"
#include "worm_physics.hpp"
// Included after the OpenGL model/texture implementation in main.cpp.
// Kept separate from mission.hpp: simulation and binary parsing have no graphics dependency.
struct WorldScene {
    struct Resource { Model mesh;std::vector<GLuint> textures; };
    lp::Mission mission;lp::CollisionWorld collision;lp::Campaign game;lp::Explorer& player{game.player};
    std::vector<std::unique_ptr<Resource>> resources;
    std::array<int,4> guns{},backGuns{};
    std::map<int,int> enemyResources,vehicleResources;std::array<int,4> enemyGuns{};
    int field{-1},lower{-1},upper{-1},spider{-1},post{-1},gun{-1},snow{-1},generator{-1},debris{-1},mantis{-1};SpriteRenderer sprites;
    int beacon{-1},postBeaconDraws{},opposingBeaconDraws{};
    std::set<size_t> postBeaconIndices;
    std::array<float,3> postBeaconTint{};
    bool showSnow{true};int snowDraws{},spriteDraws{},anchorLineDraws{},missionNumber{1},localActor{},partnerDraws{},suitMuzzleDraws{};
    double snowFrame{},snowFps{};
    std::vector<std::vector<lp::Vec3>> snowFrames;
    int fogGeometryPasses{},fogEffectPasses{},vehicleDraws{},soldierFreezeDraws{},soldierTexturedDeathDraws{},spiderFreezeDraws{},spiderTexturedDeathDraws{},spiderTiltDraws{};
    int queenTexturedDeathDraws{},queenFreezeDraws{},queenDeadLifeDraws{},queenHiddenDeadLifeFrames{};
    int wormTexturedDeathDraws{},wormFreezeDraws{},newSuitJumpDraws{};
    int torsoAimDraws{};std::optional<lp::Vec3> aimedTorsoPosition;
    int muzzleDraws{},muzzleAtlasErrors{};std::optional<lp::Vec3> presentedMuzzlePosition;
    int energyChargeDraws{},energyPulseDraws{},energyReleaseDraws{},energyChargeFrameMask{};
    int energyFlightDraws{},plasmaFlightDraws{};
    int weaponMarkerDraws{},grenadeMarkerDraws{};
    int heatDropDraws{},heatCollectionDraws{};
    int hudLifeTrailDraws{},hudHeatHighlightDraws{},partnerHudFrames{};
    int enemyHitFlashDraws{};
    int cpuPoseDraws{},cpuSplitYawDraws{};std::optional<lp::Vec3> presentedCpuPosePosition;
    int humanDirectionalDraws{},humanBackwardDraws{};
    std::array<int,lp::effectKindCount> effectDraws{};
    int grenadeFlightDraws{},grenadeBlastDraws{};
    bool active{},showPlayer{true},walking{},paused{},resultSaved{},presentedAimLocked{};double seconds{},walkFrames{};
    std::array<float,16> viewProjection{};lp::Vec3 presentedPosition{},presentedAim{};double presentedYaw{};
    lp::Vec3 cameraEye{},cameraTarget{0,0,-1};lp::FreeCamera freeCamera;
    GLuint hudAtlas{},duelAtlas{},compactHudAtlas{},partnerHudAtlas{},downHud{},radarAtlas{},timerDigits{};
    std::array<int,2> hudLogical{},duelLogical{},compactHudLogical{},downLogical{},radarLogical{},timerCell{};
    int hudAtlasDraws{},neutralAimDraws{},redAimDraws{};
    int duelScoreDraws{},duelTimerDraws{},duelLocalPostDraws{},duelRivalPostDraws{};
    int duelComboDraws{},duelBonusDraws{};
    int add(const fs::path& root,const lp::Json& manifest,const std::string& modelName,
            const std::vector<std::string>& textureNames,const std::string& animationName={}){
        auto resource=std::make_unique<Resource>();std::vector<std::array<int,2>> dimensions;
        try{
            for(const auto& name:textureNames){const auto& entry=lp::assetByKey(manifest.at("textures"),name);
                resource->textures.push_back(loadTexture(root,entry));dimensions.push_back({entry.at("logicalWidth"),entry.at("logicalHeight")});}
            resource->mesh.load(root,lp::assetByKey(manifest.at("models"),modelName),256,256,false,dimensions);
            if(!animationName.empty())resource->mesh.animation=lp::readJson(root/lp::assetByKey(manifest.at("animations"),animationName).at("file").get<std::string>());
        }catch(...){resource->mesh.release();for(auto texture:resource->textures)glDeleteTextures(1,&texture);throw;}
        int index=static_cast<int>(resources.size());resources.push_back(std::move(resource));return index;
    }
    void load(const fs::path& root,const lp::Json& manifest,int number=1,bool training=false){
        release();
        try{
            missionNumber=number;lp::ArenaSource arena;
            if(number==37){arena=lp::loadArena(root,manifest);mission=arena.mission;}
            else {auto id=lp::missionId(number);auto key="mission.jar!/mis_"+std::to_string(id.chapter)+"_"+std::to_string(id.stage)+".mdt";mission=lp::Mission::decode(lp::readBinary(root/lp::assetByKey(manifest.at("assets"),key).at("file").get<std::string>()));
                for(size_t i=0;i<mission.events.size();i++)mission.events[i].text=lp::gameEventText(key,mission.events[i].number,i,mission.events[i].text);}
            collision=lp::CollisionWorld::decode(lp::readBinary(root/lp::assetByKey(manifest.at("assets"),"stage.jar!/stage"+std::to_string(mission.map+1)+"Area1.elv").at("file").get<std::string>()));
            game.reset(mission,collision);game.initializeMissionEntities(collision);if(number==37){game.enableDuel(collision,arena.rivalSpawn,arena.rivalYaw,arena.timeLimit,training);game.mission.music=training?0:lp::pointsDuelMusic;}
            else {game.initializeMissionVehicle();game.missionKey=lp::missionId(number).key();game.mission.music=100;}resultSaved=false;
            const auto& stage=lp::stageAssets(mission.map);std::vector<std::string> textures;
            for(auto texture:stage.textures)textures.push_back("stage.jar!/"+texture);
            field=add(root,manifest,"stage.jar!/"+std::string(stage.model),textures);
            lower=add(root,manifest,"los_objs.jar!/hm_player_lower2.mbac",{"los_objs.jar!/hm_player2.bmp"},"los_objs.jar!/hm_player.mtra");
            upper=add(root,manifest,"los_objs.jar!/hm_player_upper2.mbac",{"los_objs.jar!/hm_player2.bmp","los_objs.jar!/arms_01.bmp"},"los_objs.jar!/hm_player.mtra");
            for(int type=0;type<4;type++){auto model=std::string(lp::weaponDefinition(type).model);
                guns[type]=add(root,manifest,"arm.jar!/"+model+".mbac",{"los_objs.jar!/arms_01.bmp"},"los_objs.jar!/hm_player.mtra");
                backGuns[type]=add(root,manifest,"arm.jar!/"+model+"_back.mbac",{"los_objs.jar!/arms_01.bmp"},"los_objs.jar!/hm_player.mtra");}
            gun=guns[0];
            for(const auto& state:game.enemies)if(const auto& enemy=state.definition;!enemyResources.contains(enemy.type)){
                if(enemy.type==10||enemy.type==11||enemy.type==20)game.hitTracks.load(root,manifest,enemy.type);
                const auto& rig=lp::enemyRig(enemy.type);std::vector<std::string> names;for(auto name:rig.textures)names.push_back("los_objs.jar!/"+name);
                enemyResources[enemy.type]=add(root,manifest,"los_objs.jar!/"+std::string(rig.model)+".mbac",names,"los_objs.jar!/"+std::string(rig.animation)+".mtra");}
            if(enemyResources.contains(15))for(int type=0;type<4;type++)enemyGuns[type]=add(root,manifest,"arm.jar!/"+std::string(lp::weaponDefinition(type).model)+".mbac",{"los_objs.jar!/arms_01.bmp"},"los_objs.jar!/hm_nevect.mtra");
            for(const auto& vehicle:mission.vehicles)if(!vehicleResources.contains(vehicle.type)){
                const auto& rig=lp::enemyRig(vehicle.type==0?31:22);std::vector<std::string> names;for(auto name:rig.textures)names.push_back("los_objs.jar!/"+name);
                vehicleResources[vehicle.type]=add(root,manifest,"los_objs.jar!/"+std::string(rig.model)+".mbac",names,"los_objs.jar!/"+std::string(rig.animation)+".mtra");}
            post=add(root,manifest,"los_objs.jar!/data_post.mbac",{"los_objs.jar!/object.bmp"},"los_objs.jar!/data_post.mtra");
            // Exported MBAC vertices already use the same world scale as the
            // post chassis; do not apply the Star renderer's 64 multiplier again.
            beacon=add(root,manifest,"los_objs.jar!/thermal.mbac",{lp::effectAtlasKeys[1]});
            const auto& redEntry=lp::assetByKey(manifest.at("textures"),"red.jar!/damage_f01.bmp");
            const auto red=texturePacks.image(root,redEntry,4096);
            size_t center=(static_cast<size_t>(red.height/2)*red.width+red.width/2)*4;
            for(int channel=0;channel<3;channel++)postBeaconTint[channel]=red.pixels.at(center+channel)/255.f;
            postBeaconDraws=opposingBeaconDraws=0;postBeaconIndices.clear();
            if(mission.lens){
                snow=add(root,manifest,"effect2.jar!/yuki.mbac",{"effect2.jar!/effect_3.bmp"},"effect2.jar!/yuki.mtra");
                auto& mesh=resources[snow]->mesh;const auto& clip=mesh.animation.at("actions").at(0);
                if(!std::any_of(mesh.batches.begin(),mesh.batches.end(),[](const auto& batch){return batch.wind;})||
                   !std::any_of(mesh.batches.begin(),mesh.batches.end(),[](const auto& batch){return !batch.wind;}))
                    throw std::runtime_error("Snow asset did not separate the wind sheet and falling flakes");
                snowFrame=0;snowFps=clip.at("sourceFps");snowFrames.reserve(clip.at("matrices").size());
                for(size_t i=0;i<clip.at("matrices").size();++i)
                    snowFrames.push_back(mesh.skeleton->pose(&mesh.animation,lp::AnimationSample{0,double(i),false}));
                // The terminal bone is a sheet of repeated wind tiles, not
                // particles. Crop its atlas strip so repeat never samples
                // the small flake graphic next to it.
                GLint limit=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
                const auto& source=lp::assetByKey(manifest.at("textures"),"effect2.jar!/effect_3.bmp");
                const auto atlas=texturePacks.image(root,source,limit);
                const int logicalWidth=source.at("logicalWidth");
                const int left=2*atlas.width/logicalWidth;
                const int right=std::clamp(int(std::lround(237.*atlas.width/logicalWidth)),left+1,atlas.width);
                lp::TextureImage tile{right-left,atlas.height,std::vector<unsigned char>(size_t(right-left)*atlas.height*4)};
                for(int y=0;y<tile.height;++y)
                    std::copy_n(atlas.pixels.begin()+(size_t(y)*atlas.width+left)*4,tile.width*4,tile.pixels.begin()+size_t(y)*tile.width*4);
                resources[snow]->textures.push_back(uploadTexture(tile));
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
            }
            sprites.load(root,manifest);snowDraws=spriteDraws=hudAtlasDraws=anchorLineDraws=fogGeometryPasses=fogEffectPasses=suitMuzzleDraws=0;
            grenadeFlightDraws=grenadeBlastDraws=0;
            muzzleDraws=muzzleAtlasErrors=0;presentedMuzzlePosition.reset();
            energyChargeDraws=energyPulseDraws=energyReleaseDraws=energyChargeFrameMask=0;
            energyFlightDraws=plasmaFlightDraws=0;
            weaponMarkerDraws=grenadeMarkerDraws=0;
            heatDropDraws=heatCollectionDraws=0;
            hudLifeTrailDraws=hudHeatHighlightDraws=partnerHudFrames=0;
            enemyHitFlashDraws=0;
            const auto& atlas=lp::assetByKey(manifest.at("textures"),"conpane.jar!/conpane.gif");
            hudLogical={atlas.at("logicalWidth"),atlas.at("logicalHeight")};
            GLint maximum=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maximum);
            const auto hudImage=texturePacks.image(root,atlas,maximum);hudAtlas=uploadTexture(hudImage);
            auto digitImage=lp::timerDigitImage(hudImage,hudLogical);
            if(digitImage.width){timerCell={digitImage.width/10,digitImage.height};timerDigits=uploadTexture(digitImage);}
            const auto& compactArt=lp::assetByKey(manifest.at("textures"),"conpane.jar!/conpane3.jpg");
            compactHudLogical={compactArt.at("logicalWidth"),compactArt.at("logicalHeight")};compactHudAtlas=loadTexture(root,compactArt);
            const auto& radarArt=lp::assetByKey(manifest.at("textures"),"conpane.jar!/lp_01.gif");
            radarLogical={radarArt.at("logicalWidth"),radarArt.at("logicalHeight")};radarAtlas=loadTexture(root,radarArt);
            for(const auto& entry:manifest.at("textures")){
                if(entry.at("key")=="windows!/partner-hud")partnerHudAtlas=loadTexture(root,entry);
                if(entry.at("key")=="windows!/down-hud"){
                    downHud=loadTexture(root,entry);downLogical={entry.at("logicalWidth"),entry.at("logicalHeight")};
                }
            }
            if(game.duel.enabled||std::any_of(mission.triggers.begin(),mission.triggers.end(),[](const auto& trigger){return trigger.type==8&&trigger.parameters[0]>0;})){
                const auto& duelArt=lp::assetByKey(manifest.at("textures"),"conpane.jar!/lp_00.gif");
                duelLogical={duelArt.at("logicalWidth"),duelArt.at("logicalHeight")};duelAtlas=loadTexture(root,duelArt);
            }
            duelScoreDraws=duelTimerDraws=duelLocalPostDraws=duelRivalPostDraws=0;
            duelComboDraws=duelBonusDraws=0;
            active=true;seconds=walkFrames=0;
        }catch(...){release();throw;}
    }
    void tick(const lp::CampaignInput& input,const lp::CampaignInput& partnerInput={}){
        if(!active||paused)return;game.tick(collision,input,partnerInput);seconds=game.seconds;walking=game.walking;walkFrames=game.walkFrames;
    }
    void filter(bool linear){for(auto& resource:resources)for(auto texture:resource->textures){glBindTexture(GL_TEXTURE_2D,texture);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,linear?GL_LINEAR:GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,linear?GL_LINEAR:GL_NEAREST);}
        for(auto texture:sprites.textures){glBindTexture(GL_TEXTURE_2D,texture);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,linear?GL_LINEAR:GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,linear?GL_LINEAR:GL_NEAREST);}}
    static std::array<float,16> transform(lp::Vec3 position={},double yaw=0){
        float co=static_cast<float>(std::cos(yaw)),si=static_cast<float>(std::sin(yaw));
        return {co,0,si,0,0,1,0,0,-si,0,co,0,static_cast<float>(position.x),static_cast<float>(position.y),static_cast<float>(position.z),1};
    }
    void drawResource(int index,GLuint program,const std::array<float,16>& vp,const std::array<float,16>& transform,bool depthWrite=true,bool ignoreTexture=false){
        auto& resource=*resources.at(index);auto mvp=multiply(vp,transform);
        uniformMatrix4fv(getUniformLocation(program,"mvp"),1,GL_FALSE,mvp.data());bindVertexArray(resource.mesh.vao);
        for(const auto& batch:resource.mesh.batches){
            configureBlend(program,batch.blend);glDepthMask(depthWrite&&(batch.blend&6)==0?GL_TRUE:GL_FALSE);
            int slot=std::clamp(batch.texture,0,static_cast<int>(resource.textures.size())-1);
            uniform1i(getUniformLocation(program,"textured"),batch.textured&&!ignoreTexture?1:0);glBindTexture(GL_TEXTURE_2D,resource.textures[slot]);
            glDrawArrays(GL_TRIANGLES,batch.first,batch.count);
        }
        glDepthMask(depthWrite?GL_TRUE:GL_FALSE);configureBlend(program,0);
    }
    void advanceSnow(double frameSeconds){
        if(!snowFrames.empty())snowFrame=std::fmod(snowFrame+std::max(0.,frameSeconds)*snowFps,double(snowFrames.size()));
    }
    void draw(GLuint program,float aspect,double alpha,bool wireframe,float fieldOfView=56,bool npcTorsoAiming=true){
        aimedTorsoPosition.reset();
        presentedCpuPosePosition.reset();
        presentedMuzzlePosition.reset();
        if(!active)return;
        int viewed=std::clamp(localActor,0,game.actorCount()-1);lp::Campaign::ActorScope view(game,viewed);
        if(paused||game.phase!=lp::CampaignPhase::Playing)alpha=1;
        auto pos=lp::interpolate(player.previous,player.position,alpha);double yaw=player.previousYaw+alpha*(player.yaw-player.previousYaw);
        bool mounted=game.mountedVehicle>=0;
        auto placeVitalStride=[&](lp::Vec3& position,const lp::PlayerState* rider){
            if(!rider||!rider->walking||rider->health<=0||rider->player.velocityY>0)return false;
            if(auto floor=lp::sourceGround(collision,position,static_cast<int>(position.y)+100+game.mission.footOffset))
                return lp::placeVitalStrideForDisplay(position.y,*floor-game.mission.footOffset);
            return false;
        };
        if(mounted&&game.vehicles.at(game.mountedVehicle).health>0)placeVitalStride(pos,&game);
        auto placeSpawn=[&](lp::Vec3& position){
            if(game.ticks>12||game.duel.enabled||game.mountedVehicle>=0||game.health<=0||game.anchorTicks)return false;
            if(auto floor=lp::sourceGround(collision,position,static_cast<int>(position.y)+150))
                return lp::placeSpawnForDisplay(position.y,static_cast<int>(*floor)-game.mission.footOffset);
            if(auto floor=collision.ground(position,position.y+150))return lp::placeSpawnForDisplay(position.y,*floor-game.mission.footOffset);
            return false;
        };
        placeSpawn(pos);
        double cameraYaw=yaw+game.previousCameraYawOffset+alpha*std::remainder(game.cameraYawOffset-game.previousCameraYawOffset,2*3.141592653589793);
        presentedPosition=pos;presentedYaw=cameraYaw;
        double pitch=game.previousAimPitch+alpha*(game.aimPitch-game.previousAimPitch);
        // Match the native firing ray; artwork restoration does not alter aim,
        // acquisition, camera or simulation state.
        const auto aim=game.aimSolution(collision,pos,cameraYaw,pitch,mounted);cameraEye=aim.eye;cameraTarget=aim.viewTarget;
        auto eye=freeCamera.active?freeCamera.eye:cameraEye,target=freeCamera.active?freeCamera.target():cameraTarget;presentedAim=aim.point;presentedAimLocked=aim.locked;
        float nearClip=5,farClip=30000,f=1/std::tan(std::clamp(fieldOfView,30.f,120.f)*3.14159265f/360);
        std::array<float,16> projection{f/aspect,0,0,0,0,f,0,0,0,0,-(farClip+nearClip)/(farClip-nearClip),-1,0,0,-2*farClip*nearClip/(farClip-nearClip),0};
        auto vp=multiply(projection,lp::gameView(eye,target));viewProjection=vp;
        glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glPolygonMode(GL_FRONT_AND_BACK,wireframe?GL_LINE:GL_FILL);useProgram(program);uniform1i(getUniformLocation(program,"image"),0);
        configureSceneFog(program,game.mission,SceneFogPass::Geometry);
        ++fogGeometryPasses;
        drawResource(field,program,vp,transform());
        std::array<std::optional<lp::Vec3>,2> plasmaMuzzles;
        for(int id=0;id<game.actorCount();id++){lp::Campaign::ActorScope actor(game,id);
            auto actorPosition=lp::interpolate(player.previous,player.position,alpha);double actorYaw=lp::interpolateAngle(player.previousYaw,player.yaw,alpha);
            // The recovered height solver samples at 10 Hz. On shallow slopes
            // a down-step can briefly clear grounded between samples; keep the
            // gait and ease the rendered feet toward the nearby surface only.
            bool supportedStride=placeSpawn(actorPosition);
            if(!supportedStride&&game.health>0&&!game.anchorTicks&&game.mountedVehicle<0&&player.velocityY<=0){
                constexpr double strideReach=75.;
                auto floor=lp::sourceGround(collision,actorPosition,static_cast<int>(actorPosition.y+strideReach+game.mission.footOffset));
                if(!floor)if(auto fallback=collision.ground(actorPosition,actorPosition.y+strideReach+game.mission.footOffset))floor=static_cast<float>(*fallback);
                if(floor){double gap=actorPosition.y-(*floor-game.mission.footOffset);supportedStride=std::abs(gap)<strideReach;
                    if(supportedStride)actorPosition.y-=gap*std::clamp(2.-2.*std::abs(gap)/strideReach,0.,1.);}
            }
            auto pose=game.playerAnimation(alpha,supportedStride);
            if((id!=viewed||showPlayer||freeCamera.active)&&game.mountedVehicle<0&&(id!=viewed||!game.firstPerson||freeCamera.active)){
                double upperOffset=game.playerUpperYawOffset();auto object=transform(actorPosition,actorYaw),upperObject=transform(actorPosition,actorYaw+upperOffset);
                resources[lower]->mesh.animate(pose.lower,pose.upper);drawResource(lower,program,vp,object);
                resources[upper]->mesh.animate(pose.lower,pose.upper);drawResource(upper,program,vp,upperObject);
                if(game.weaponType>=0){int index=guns[game.weaponType];auto& mesh=resources[index]->mesh;mesh.animate(pose.lower,pose.upper);drawResource(index,program,vp,upperObject);
                    if(game.weaponType==3&&!mesh.vertices.empty()){
                        float front=std::min_element(mesh.vertices.begin(),mesh.vertices.end(),[](const auto& a,const auto& b){return a.z<b.z;})->z;
                        lp::Vec3 barrel{};int samples=0;
                        for(const auto& vertex:mesh.vertices)if(vertex.z<=front+3){barrel.x+=vertex.x;barrel.y+=vertex.y;barrel.z+=vertex.z;++samples;}
                        double angle=actorYaw+upperOffset,c=std::cos(angle),s=std::sin(angle);
                        plasmaMuzzles.at(id)=lp::Vec3{actorPosition.x+(c*barrel.x-s*barrel.z)/samples,actorPosition.y+barrel.y/samples,actorPosition.z+(s*barrel.x+c*barrel.z)/samples};
                    }}
                int back=game.inventory[game.activeSlot^1].type;if(back>=0){int index=backGuns[back];resources[index]->mesh.animate(pose.lower,pose.upper);drawResource(index,program,vp,upperObject);}
                if(game.usesCpuRivalPose()){++cpuPoseDraws;if(std::abs(upperOffset)>.01){++cpuSplitYawDraws;presentedCpuPosePosition=actorPosition;}}
                else if(pose.upper.action<20&&std::abs(upperOffset)>.01){++humanDirectionalDraws;
                    if(game.movingBackwards&&pose.lower.action>=10&&pose.lower.action<20)++humanBackwardDraws;}
                if(id!=viewed)++partnerDraws;
            }
        }
        for(const auto& enemy:game.enemies)if(enemy.definition.enabled&&!enemy.removed){
            int resource=enemyResources.at(enemy.definition.type);
            auto [action,enemyFrame]=enemy.animation(alpha);
            double yaw=enemy.definition.type==15?lp::interpolateAngle(enemy.previousDrawYaw,enemy.drawYaw,alpha):lp::interpolateAngle(enemy.previousYaw,enemy.yaw,alpha);
            lp::TorsoAim aim{};
            if(npcTorsoAiming&&enemy.definition.type==15&&!enemy.dead&&enemy.soldierAlert){
                const auto& target=game.actor(game.nearestLivingActor(enemy.position));
                if(target.health>0){auto from=lp::interpolate(enemy.previous,enemy.position,alpha),to=lp::interpolate(target.player.previous,target.player.position,alpha);
                    from.y+=150;to.y+=150;aim=lp::torsoAim(from,to,yaw);}
            }
            if(std::abs(aim.yaw)+std::abs(aim.pitch)>.15){++torsoAimDraws;aimedTorsoPosition=enemy.position;}
            resources.at(resource)->mesh.animate(action,enemyFrame,aim);
            auto enemyPosition=lp::interpolate(enemy.previous,enemy.position,alpha);
            if(enemy.definition.type==14&&!enemy.dead&&enemy.action!=505)
                enemyPosition=lp::keepTrilidAboveGround(collision,enemyPosition,enemy.worm.home.y);
            if(enemy.definition.type==10&&enemy.dead&&enemy.action==102){
                // The death clips animate the limbs but never lower the model
                // origin; a spider killed above terrain would stay suspended.
                if(auto ground=lp::sourceGround(collision,enemyPosition,static_cast<int>(enemyPosition.y)+40)){
                    const double deathSeconds=std::max(0.,(enemy.spider.serialFrame-1)/10.+(enemy.spider.visual.motion.substep+alpha)/30.);
                    enemyPosition.y=lp::fallingCorpseY(enemyPosition.y,*ground,deathSeconds);
                }
            }
            auto objectTransform=transform(enemyPosition,yaw);
            {const auto& spider=enemy.spider;double fraction=((spider.visual.motion.substep+2)%3+alpha)/3.;
                constexpr double radians=3.141592653589793/180;
                double pitch=enemy.definition.type==10?lp::interpolateAngle(spider.fromAngles.x*radians,spider.angles.x*radians,fraction):enemy.bodyAngles.x*radians;
                double roll=enemy.definition.type==10?lp::interpolateAngle(spider.fromAngles.z*radians,spider.angles.z*radians,fraction):enemy.bodyAngles.z*radians;
                if(enemy.definition.type==11&&enemy.action!=200){
                    auto slope=lp::chryatisSlope(enemyPosition,yaw,[&](lp::Vec3 sample)->std::optional<double>{
                        if(auto floor=lp::sourceGround(collision,sample,static_cast<int>(enemyPosition.y)+450))return *floor;
                        return collision.ground(sample,enemyPosition.y+450);
                    });pitch=slope[0];roll=slope[1];
                }
                if(enemy.definition.type==10&&(std::abs(pitch)>1e-6||std::abs(roll)>1e-6))++spiderTiltDraws;
                float cp=static_cast<float>(std::cos(pitch)),sp=static_cast<float>(std::sin(pitch)),cr=static_cast<float>(std::cos(roll)),sr=static_cast<float>(std::sin(roll));
                std::array<float,16> rx{1,0,0,0,0,cp,-sp,0,0,sp,cp,0,0,0,0,1},rz{cr,sr,0,0,-sr,cr,0,0,0,0,1,0,0,0,0,1};
                objectTransform=multiply(multiply(objectTransform,rx),rz);}
            if(enemy.definition.type==23){float roll=static_cast<float>(lp::interpolateAngle(enemy.previousRoll,enemy.roll,alpha)),c=std::cos(roll),s=std::sin(roll);
                std::array<float,16> rotation{c,s,0,0,-s,c,0,0,0,0,1,0,0,0,0,1};objectTransform=multiply(objectTransform,rotation);}
            bool frozen=enemy.dead&&((enemy.definition.type==15&&lp::soldierDeathSample(enemy.stateTime).frozen)||(enemy.definition.type==10&&enemy.spider.serialFrame>=22)||(enemy.definition.type==14&&enemy.worm.frozen)||(enemy.definition.type==20&&enemy.queen.frozen));
            drawResource(resource,program,vp,objectTransform,true,frozen);
            if(enemy.definition.type==22&&!enemy.dead&&enemy.action==909)++newSuitJumpDraws;
            if(enemy.definition.type==10&&enemy.dead){if(frozen)++spiderFreezeDraws;else ++spiderTexturedDeathDraws;}
            if(enemy.definition.type==20&&enemy.dead){if(frozen)++queenFreezeDraws;else ++queenTexturedDeathDraws;}
            if(enemy.definition.type==14&&enemy.dead){if(frozen)++wormFreezeDraws;else ++wormTexturedDeathDraws;}
            if(enemy.definition.type==15){
                if(enemy.dead){if(frozen)++soldierFreezeDraws;else ++soldierTexturedDeathDraws;}
                int type=std::clamp(enemy.definition.weapon,0,3),index=enemyGuns[type];resources[index]->mesh.animate(action,enemyFrame,aim);drawResource(index,program,vp,objectTransform,true,frozen);}}
        for(size_t i=0;i<game.vehicles.size();i++){const auto& vehicle=game.vehicles[i];if(!vehicle.enabled)continue;
            const lp::PlayerState* rider=vehicle.owner>=0?&game.actor(vehicle.owner):nullptr;
            auto position=lp::interpolate(vehicle.previous,vehicle.position,alpha);
            bool supported=vehicle.health>0&&placeVitalStride(position,rider);
            int resource=vehicleResources.at(vehicle.definition.type);auto [action,frame]=lp::vehicleAnimation(vehicle,rider,alpha,supported);
            resources[resource]->mesh.animate(lp::AnimationSample{action,frame,action<5});drawResource(resource,program,vp,transform(position,lp::interpolateAngle(vehicle.previousYaw,vehicle.yaw,alpha)));++vehicleDraws;}
        for(size_t i=0;i<game.mission.objects.size();i++){const auto& object=game.mission.objects[i];if(object.enabled&&object.type==1){
            const auto& state=game.posts[i];double direction=state.rising?1:state.returning?(state.returnTicks<state.returnStart?-1:state.returnTicks>=state.returnStart+3?1:0):0;
            double frame=std::clamp((state.raiseTicks+direction*alpha)/3.0,0.,24.);
            resources[post]->mesh.animate(lp::AnimationSample{0,frame,false});drawResource(post,program,vp,transform(object.position));}}
        configureSceneFog(program,game.mission,SceneFogPass::Effects);
        ++fogEffectPasses;
        glDepthMask(GL_FALSE);
        const auto tintLocation=getUniformLocation(program,"beaconTinted");
        for(size_t i=0;i<game.mission.objects.size();i++)if(auto sample=lp::postBeacon(game.mission,game.posts[i],i,game.duel.enabled,viewed)){
            if(sample->opposing){
                // The original opponent environment map is a uniform red
                // image. Colorize the additive beam without changing its mask.
                uniform1i(tintLocation,1);
                uniform3f(getUniformLocation(program,"beaconTint"),postBeaconTint[0],postBeaconTint[1],postBeaconTint[2]);
                ++opposingBeaconDraws;
            }
            drawResource(beacon,program,vp,transform(sample->position,sample->yaw),false);
            if(sample->opposing)uniform1i(tintLocation,0);
            ++postBeaconDraws;postBeaconIndices.insert(i);
        }
        auto footMuzzle=[&](const lp::PlayerState& owner){
            const auto root=lp::interpolate(owner.player.previous,owner.player.position,alpha);
            const auto aimYaw=lp::interpolateAngle(owner.player.previousYaw+owner.previousCameraYawOffset,owner.player.yaw+owner.cameraYawOffset,alpha);
            return lp::playerFootMuzzle(root,aimYaw);
        };
        auto charging=[](const lp::PlayerState& owner){
            return owner.health>0&&owner.mountedVehicle<0&&owner.weaponType==2&&owner.chargeTicks>0&&owner.firing;
        };
        for(int id=0;id<game.actorCount();id++){
            const auto& owner=game.actor(id);
            if(!charging(owner))continue;
            int frame=owner.energyChargePhase/3,value=lp::energyChargeValue(owner.chargeTicks);
            sprites.draw(program,vp,footMuzzle(owner),yaw,lp::energyMuzzleSprite(frame,value));
            ++spriteDraws;++energyChargeDraws;energyChargeFrameMask|=1<<frame;
            if(value==16||value==17)++energyPulseDraws;
        }
        // DrawEntryCommon only emits enemy-suit muzzle entries for type 22.
        // Keep each flash attached to its interpolated arm/root, with the
        // pre-counter draw sample rather than a drifting generic effect.
        for(const auto& enemy:game.enemies)if(enemy.definition.enabled&&!enemy.removed&&enemy.definition.type==22)
            for(int side=0;side<2;side++){const auto& arm=enemy.suit.arms[side];if(!arm.drawMuzzle)continue;
                auto point=lp::enemySuitMuzzle(lp::interpolate(enemy.previous,enemy.position,alpha),lp::interpolateAngle(enemy.previousYaw,enemy.yaw,alpha),side);
                sprites.draw(program,vp,point,yaw,lp::energyMuzzleSprite(arm.drawFrame,100));++spriteDraws;++suitMuzzleDraws;++effectDraws.at(static_cast<size_t>(lp::EffectKind::EnergyMuzzle));}
        for(const auto& effect:game.effects.active){
            double age=effect.previousAge+alpha*(effect.age-effect.previousAge);
            auto point=lp::interpolate(effect.previous,effect.position,alpha);auto spec=lp::effectSprite(effect.kind,age);
            if(effect.footActor>=0){
                const auto& owner=game.actor(effect.footActor);
                if(owner.mountedVehicle>=0||owner.weaponType<0||lp::muzzleEffect(owner.weaponType)!=effect.kind)continue;
                if(effect.kind==lp::EffectKind::EnergyMuzzle){
                    if(charging(owner))continue; // One active visual in the player's muzzle slot.
                    ++energyReleaseDraws;
                }
                point=effect.kind==lp::EffectKind::PlasmaMuzzle?plasmaMuzzles.at(effect.footActor).value_or(footMuzzle(owner)):footMuzzle(owner);
                if(effect.footActor==viewed&&effect.kind==lp::EffectKind::MachineMuzzle)presentedMuzzlePosition=point;
            }
            if(lp::isMuzzle(effect.kind)){++muzzleDraws;if(spec.atlas!=1)++muzzleAtlasErrors;}
            sprites.draw(program,vp,point,effect.kind==lp::EffectKind::HeatPickup?cameraYaw:yaw,spec);++spriteDraws;++effectDraws.at(static_cast<size_t>(effect.kind));
        }
        if(auto impact=game.enemyHitFlash()){
            sprites.draw(program,vp,*impact,cameraYaw,lp::effectSprite(lp::EffectKind::EnemyHitFlash,0));
            ++spriteDraws;++enemyHitFlashDraws;
        }
        for(const auto& projectile:game.projectiles){
            auto point=lp::interpolate(projectile.previous,projectile.position,alpha);
            if(projectile.grenade){
                // The fifth source explosion callback disables the sprite.
                if(projectile.flight.ticks>60)continue;
                auto visual=lp::grenadeVisual(point,lp::interpolate(game.player.previous,game.player.position,alpha),projectile.flight.ticks);
                ++(projectile.flight.ticks<=48?grenadeFlightDraws:grenadeBlastDraws);
                sprites.draw(program,vp,visual.position,yaw,visual.sprite);++spriteDraws;continue;
            }
            std::optional<lp::Vec3> muzzle;
            if(projectile.weapon==3&&projectile.owner>=0&&lp::weaponDefinition(3).lifetime-projectile.remaining<=.25){
                const auto& owner=game.actor(projectile.owner);
                if(owner.weaponType==3&&owner.mountedVehicle<0)muzzle=plasmaMuzzles.at(projectile.owner).value_or(footMuzzle(owner));
            }
            if(auto visual=lp::projectileVisual(projectile.weapon,projectile.charge,point,projectile.velocity,muzzle)){
                sprites.quads(program,vp,std::span{visual->quads}.first(visual->count),visual->sprite);
                spriteDraws+=visual->count;
                (projectile.weapon==2?energyFlightDraws:plasmaFlightDraws)+=visual->count;
            }
        }
        for(int id=0;id<game.actorCount();id++){const auto& actor=game.actor(id);
            if(actor.anchorTicks&&actor.anchorPhase!=lp::AnchorPhase::Windup&&actor.anchorPhase!=lp::AnchorPhase::Jumping&&actor.anchorPhase!=lp::AnchorPhase::Recovering){
                auto head=lp::interpolate(actor.previousAnchorHead,actor.anchorHead,alpha);int length=lp::sourceAnchorDistance(head,actor.anchorLaunch);
                sprites.anchor(program,vp,lp::anchorRibbon(actor.anchorLaunch,actor.anchorYaw,actor.anchorPitch,length));++anchorLineDraws;}}
        for(const auto& drop:game.actor(game.duel.enabled?0:viewed).heatDrops)if(!drop.collected&&!drop.expired){
            auto point=lp::interpolate(drop.previous,drop.position,((game.ticks%3)+alpha)/3.0);
            sprites.draw(program,vp,point,cameraYaw,lp::heatDropGlow);++spriteDraws;++heatDropDraws;
        }
        if(auto glow=lp::heatCollectionGlow(pos,cameraYaw,game.ticks,game.lastHeatPickupTick)){
            sprites.draw(program,vp,glow->position,cameraYaw,glow->sprite);++spriteDraws;++heatCollectionDraws;
        }
        const double markerClock=game.ticks>0?game.ticks-1+alpha:0;
        for(const auto& pickup:game.pickups)if(pickup.enabled){auto point=pickup.definition.position;point.y+=40;
            sprites.draw(program,vp,point,cameraYaw,lp::weaponPickupSprite(pickup.definition.type));
            auto marker=lp::weaponPickupMarker(point,markerClock);
            sprites.quads(program,vp,marker,lp::weaponMarkerSprite);
            spriteDraws+=1+lp::weaponMarkerQuadCount;
            ++(pickup.definition.type==4?grenadeMarkerDraws:weaponMarkerDraws);
        }
        if(showSnow&&!snowFrames.empty()){
            const auto frame=static_cast<size_t>(snowFrame);
            // Hold the sheet at the midpoint of its authored travel. The
            // texture keeps scrolling while the mesh no longer jumps or fades.
            resources[snow]->mesh.uploadSnowPose(snowFrames[frame],snowFrames[(frame+1)%snowFrames.size()],snowFrame-frame,
                                                 snowFrames[snowFrames.size()/2],lp::windSnowPhase(snowFrame));
            drawResource(snow,program,vp,lp::cameraAttached(eye,target),false);++snowDraws;
        }
        glDepthMask(GL_TRUE);configureBlend(program,0);
        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);glDisable(GL_DEPTH_TEST);
    }
    std::optional<ImVec2> screen(lp::Vec3 point,lp::Rect viewport)const{
        auto& m=viewProjection;double w=m[3]*point.x+m[7]*point.y+m[11]*point.z+m[15];if(w<5)return {};
        double x=(m[0]*point.x+m[4]*point.y+m[8]*point.z+m[12])/w;
        double y=(m[1]*point.x+m[5]*point.y+m[9]*point.z+m[13])/w;
        return ImVec2(viewport.x+static_cast<float>((x+1)*viewport.width*.5),viewport.y+static_cast<float>((1-y)*viewport.height*.5));
    }
    void hud(lp::Rect viewport,double /*alpha*/,const lp::Config& config,const std::string& guid,bool showPartnerGauges=true,bool fill=false){
        if(!active)return;int viewed=std::clamp(localActor,0,game.actorCount()-1);lp::Campaign::ActorScope view(game,viewed);auto draw=ImGui::GetBackgroundDrawList();
        float x=static_cast<float>(viewport.x),y=static_cast<float>(viewport.y),w=static_cast<float>(viewport.width),h=static_cast<float>(viewport.height);
        draw->PushClipRect(ImVec2(x,y),ImVec2(x+w,y+h),true);
        float font=ImGui::GetFontSize(),scale=std::clamp(std::min(w/854,h/480),.45f,1.75f);font*=scale;
        auto text=[&](float px,float py,const std::string& value,ImU32 color=IM_COL32_WHITE){
            draw->AddText(ImGui::GetFont(),font,ImVec2(x+px+1,y+py+1),IM_COL32(0,0,0,230),value.c_str(),nullptr,w-px-12);
            draw->AddText(ImGui::GetFont(),font,ImVec2(x+px,y+py),color,value.c_str(),nullptr,w-px-12);};
        auto binding=[&](std::uint32_t action){return actionBindingLabel(config,guid,action);};
        auto weaponLabel=[](int type){const char* names[]{lp::tr("Machine Gun"),lp::tr("Missile Launcher"),lp::tr("Energy Gun"),lp::tr("Plasma Gun"),lp::tr("Hand Grenade")};return type>=0&&type<5?names[type]:lp::tr("No weapon");};
        const lp::VehicleState* mounted=game.mountedVehicle>=0?&game.vehicles.at(game.mountedVehicle):nullptr;
        int displayedHealth=mounted?mounted->health:game.health,displayedHeat=mounted?mounted->heat:game.heat,maximumHealth=mounted?4000:lp::PlayerState::maximumHealth;
        bool portrait=config.orientation=="portrait";
        const lp::HudLayout layout(w,h,portrait,fill);const float panelScale=layout.scale;
        lp::HudStatus status{displayedHealth,maximumHealth,displayedHeat,game.weaponType,game.rounds,game.grenades,mounted!=nullptr};
        if(mounted)status.arms=mounted->missiles;
        else {const auto& holstered=game.inventory[game.activeSlot^1];status.secondaryWeapon=holstered.type;status.secondaryAmmunition=holstered.rounds;
            if(int nearby=game.nearbyPickup();nearby>=0){const auto& weapon=game.pickups[nearby].definition;
                status.groundWeapon=weapon.type;status.groundAmmunition=weapon.rounds;}}
        if(game.hudHitVehicle==game.mountedVehicle){
            status.previousHealth=game.hudLifeBeforeHit;
            status.damageFramesLeft=lp::hudFramesLeft(game.ticks,game.hudHitTick,12);
        }
        status.heatHighlighted=lp::hudFramesLeft(game.ticks,game.lastHeatPickupTick,5)>0;
        for(GLuint texture:{hudAtlas,duelAtlas,compactHudAtlas,partnerHudAtlas,downHud,radarAtlas,timerDigits})if(texture){
            glBindTexture(GL_TEXTURE_2D,texture);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,config.hudFilter=="linear"?GL_LINEAR:GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,config.hudFilter=="linear"?GL_LINEAR:GL_NEAREST);
        }
        auto drawAtlasQuad=[&](const lp::HudQuad& quad){
            const auto& s=quad.source;const auto& d=quad.destination;
            if(timerDigits&&quad.timerDigit){
                const int digit=(int(s.x)-72)/10;
                const float start=float(digit*timerCell[0]+1),width=float(10*timerCell[0]),height=float(timerCell[1]);
                draw->AddImage(static_cast<ImTextureID>(timerDigits),{x+d.x,y+d.y},{x+d.x+d.width,y+d.y+d.height},
                    {start/width,1/height},{(start+timerCell[0]-2)/width,(height-1)/height});
                ++hudAtlasDraws;return;
            }
            const auto logical=quad.atlas==3?std::array{90,35}:quad.atlas==2?compactHudLogical:quad.atlas==1?duelLogical:hudLogical;
            const auto texture=static_cast<ImTextureID>(quad.atlas==3?partnerHudAtlas:quad.atlas==2?compactHudAtlas:quad.atlas==1?duelAtlas:hudAtlas);
            const auto tint=IM_COL32(255,255,255,quad.opacity);
            if(quad.rotation){auto p=lp::hudQuadCorners(quad);
                draw->AddImageQuad(texture,ImVec2(x+p[0][0],y+p[0][1]),ImVec2(x+p[1][0],y+p[1][1]),ImVec2(x+p[2][0],y+p[2][1]),ImVec2(x+p[3][0],y+p[3][1]),
                    ImVec2(s.x/logical[0],s.y/logical[1]),ImVec2((s.x+s.width)/logical[0],s.y/logical[1]),ImVec2((s.x+s.width)/logical[0],(s.y+s.height)/logical[1]),ImVec2(s.x/logical[0],(s.y+s.height)/logical[1]),tint);}
            else draw->AddImage(texture,ImVec2(x+d.x,y+d.y),ImVec2(x+d.x+d.width,y+d.y+d.height),
                ImVec2(s.x/logical[0],s.y/logical[1]),ImVec2((s.x+s.width)/logical[0],(s.y+s.height)/logical[1]),tint);++hudAtlasDraws;};
        for(const auto& quad:lp::hudAtlasPlan(status,w,h,portrait,hudLogical[0],hudLogical[1],presentedYaw,compactHudLogical[0],compactHudLogical[1],fill)){
            drawAtlasQuad(quad);
            if(quad.source.x==174&&quad.source.y==127)++hudLifeTrailDraws;
            if(quad.source.y==182)++hudHeatHighlightDraws;
        }
        if(auto remaining=game.campaignSecondsLeft())
            for(const auto& quad:lp::timerHudAtlasPlan(*remaining,w,h,portrait,hudLogical,duelLogical,fill))drawAtlasQuad(quad);
        float infoY=35*panelScale+font;
        if(config.testing.debugMenu)text(12,game.coop?67*panelScale:infoY,(game.duel.enabled?std::string(game.duel.training?lp::tr("CPU TRAINING"):lp::tr("POINTS DUEL")):lp::uiFormat("MISSION %s",game.missionKey.c_str()))+(game.exploration?lp::tr(" EXPLORATION"):"")+" | "+(game.controlTypeB?lp::tr("Type B"):lp::tr("Type A"))+(game.firstPerson?lp::tr(" / First person"):"")+(game.manualAim?lp::tr(" / Manual aim"):"")+lp::tr(" | F1 settings"));
        if(game.duel.enabled){
            lp::DuelHudStatus duelStatus{game.duel.displayedPoints[viewed],game.duel.displayedPoints[1-viewed],std::max(0,game.duel.limitTicks-game.ticks)/30};
            if(game.phase==lp::CampaignPhase::Playing){
                duelStatus.comboCount=game.duel.combos[viewed];duelStatus.comboFrames=game.duel.comboFrames[viewed];
                duelStatus.bonus=game.duel.lastComboBonuses[viewed];
                duelStatus.bonusFramesLeft=lp::hudFramesLeft(game.ticks,game.duel.comboAwardTicks[viewed],40);
            }
            for(size_t i=0;i<game.mission.objects.size();i++)if(const auto& object=game.mission.objects[i];object.enabled&&object.type==1){
                int owner=lp::postOwner(object,game.posts[i]);
                if(owner==viewed)++duelStatus.localPosts;
                else if(owner==1-viewed)++duelStatus.rivalPosts;
            }
            for(const auto& quad:lp::duelHudAtlasPlan(duelStatus,w,h,portrait,hudLogical,duelLogical,config.orientation=="landscape-right",fill)){
                drawAtlasQuad(quad);
                if(quad.atlas&&quad.source.x==0&&quad.source.y==124)++duelScoreDraws;
                if(quad.atlas&&quad.source.x==146&&quad.source.y==231)++duelTimerDraws;
                if(quad.atlas&&quad.source.y==56)++(quad.source.x==241?duelLocalPostDraws:duelRivalPostDraws);
                if(quad.atlas&&quad.source.y==142)++(quad.source.x==141?duelComboDraws:duelBonusDraws);
            }
            if(game.health<=0||game.duel.respawnTicks[viewed]>0)text(w*.3f,h*.45f,lp::uiFormat("RESPAWN %d",(game.duel.respawnTicks[viewed]+29)/30),IM_COL32(255,180,90,255));}
        else if(game.coop){const auto& partner=game.actor(1-viewed);
            if(showPartnerGauges&&partnerHudAtlas){
                const auto* suit=partner.health>0&&partner.mountedVehicle>=0?&game.vehicles.at(partner.mountedVehicle):nullptr;
                lp::PartnerHudStatus gauges{suit?suit->health:partner.health,suit?4000:lp::PlayerState::maximumHealth,suit?suit->heat:partner.heat};
                if(partner.hudHitVehicle==(suit?partner.mountedVehicle:-1)){
                    gauges.previousHealth=partner.hudLifeBeforeHit;gauges.damageFramesLeft=lp::hudFramesLeft(game.ticks,partner.hudHitTick,12);}
                for(const auto& quad:lp::partnerHudPlan(gauges,w,h,portrait))drawAtlasQuad(quad);
                ++partnerHudFrames;
            }
            if(game.health<=0&&downHud){
                const float dw=downLogical[0]*panelScale,dh=downLogical[1]*panelScale;
                draw->AddImage(static_cast<ImTextureID>(downHud),{x+(w-dw)*.5f,y+(h-dh)*.5f},{x+(w+dw)*.5f,y+(h+dh)*.5f});
            }
            int waited=game.areaWaitTicks.empty()?0:*std::max_element(game.areaWaitTicks.begin(),game.areaWaitTicks.end());
            if(waited){text(layout.ox+8*panelScale,layout.oy+(showPartnerGauges?66:34)*panelScale,
                lp::uiFormat("Waiting for partner: %ds",(150-waited+29)/30),IM_COL32(255,220,120,255));}}
        if(config.testing.debugMenu){if(mounted){text(12,h-font*2,binding(lp::Attack)+": "+lp::tr("Right arm")+"   "+binding(lp::Grenade)+": "+lp::tr("Left arm"));
            text(12,h-font,binding(lp::Pickup)+": "+lp::tr("Exit suit"));}
        else {text(12,h-font*2,game.weaponType<0?std::string(lp::tr("No weapon"))+" - "+binding(lp::Pickup):std::string(weaponLabel(game.weaponType))+
            (game.weaponType>=2?lp::tr("  T-ENG powered"):"  "+std::to_string(game.magazine)+" / "+std::to_string(game.rounds)));
        text(12,h-font,game.reloadTicks>0?lp::tr("RELOADING..."):binding(lp::Attack)+": "+lp::tr("Fire")+"   F1: "+lp::tr("Options"));}}
        int totalPosts=static_cast<int>(std::count_if(game.mission.objects.begin(),game.mission.objects.end(),[](const auto& object){return object.type==1;}));
        if(config.testing.debugMenu){
            if(totalPosts)text(12,infoY+font*1.5f,lp::uiFormat("Data Posts %d / %d",game.activePosts(),totalPosts));
            if(game.postAction>=0)text(12,infoY+font*3,lp::tr("ACTIVATING DATA POST..."));
            else if(game.mountedVehicle<0&&game.nearbyPost()>=0)text(12,infoY+font*3,binding(lp::Pickup)+": "+lp::tr("Activate Data Post"));
            else if(game.mountedVehicle<0&&game.nearbyVehicle()>=0)text(12,infoY+font*3,binding(lp::Pickup)+": "+lp::tr("Enter Vital Suit"));
        }
        const lp::EnemyState* boss=nullptr;double nearestBoss=1e30;
        for(const auto& enemy:game.enemies)if(enemy.definition.enabled&&(!enemy.dead||(enemy.definition.type==20&&enemy.queen.showLife)||(enemy.definition.type==11&&enemy.stateTime<.5))&&!enemy.removed&&(enemy.definition.type==11||enemy.definition.type==20||enemy.definition.type==22)&&std::abs(enemy.position.y-player.position.y)<=3500){
            auto projected=screen(lp::enemyCenter(enemy.definition.type,enemy.position),viewport);if(!projected||projected->x<x||projected->x>x+w||projected->y<y||projected->y>y+h)continue;
            double distance=std::hypot(enemy.position.x-player.position.x,enemy.position.z-player.position.z);if(distance<nearestBoss){nearestBoss=distance;boss=&enemy;}}
        if(std::any_of(game.enemies.begin(),game.enemies.end(),[](const auto& enemy){return enemy.definition.type==20&&enemy.definition.enabled&&enemy.dead&&!enemy.removed;})){
            if(boss&&boss->definition.type==20)++queenDeadLifeDraws;else ++queenHiddenDeadLifeFrames;}
        if(boss)for(const auto& quad:lp::bossHudAtlasPlan(boss->health,boss->definition.life,w,h,portrait,fill))drawAtlasQuad(quad);
        const auto [radarX,radarY]=layout.radarCenter();
        const float dotRadius=1.5f*panelScale,radius=lp::radarContactRadius(panelScale,dotRadius);
        ImVec2 radar(x+radarX,y+radarY);
        draw->AddLine(ImVec2(radar.x-radius,radar.y),ImVec2(radar.x+radius,radar.y),IM_COL32(180,200,210,100));
        draw->AddLine(ImVec2(radar.x,radar.y-radius),ImVec2(radar.x,radar.y+radius),IM_COL32(180,200,210,100));
        auto contact=[&](lp::Vec3 point,ImU32 color){if(auto offset=lp::radarOffset(presentedPosition,presentedYaw,point))
            draw->AddCircleFilled(ImVec2(radar.x+static_cast<float>((*offset)[0])*radius,radar.y+static_cast<float>((*offset)[1])*radius),dotRadius,color);};
        for(const auto& enemy:game.enemies){
            const int marker=lp::radarEnemyMarker(enemy.definition.type);
            if(marker<0||!enemy.definition.enabled||enemy.dead||enemy.removed||std::abs(enemy.position.y-presentedPosition.y)>3500)continue;
            if(auto offset=lp::radarOffset(presentedPosition,presentedYaw,enemy.position)){
                const float half=3.5f*panelScale,range=lp::radarContactRadius(panelScale,half);
                const float cx=radar.x+float((*offset)[0])*range,cy=radar.y+float((*offset)[1])*range;
                draw->AddImage(static_cast<ImTextureID>(radarAtlas),{cx-half,cy-half},{cx+half,cy+half},
                    {float(marker)/radarLogical[0],220.f/radarLogical[1]},
                    {float(marker+7)/radarLogical[0],227.f/radarLogical[1]});
            }
        }
        if(game.coop)contact(game.actor(1-viewed).player.position,IM_COL32(70,180,255,255));
        for(size_t i=0;i<game.mission.objects.size();i++)if(game.mission.objects[i].enabled&&game.mission.objects[i].type==1)
            contact(game.mission.objects[i].position,game.posts[i].active?IM_COL32(60,240,100,255):IM_COL32(250,240,120,255));
        draw->AddTriangleFilled(ImVec2(radar.x,radar.y-3*panelScale),ImVec2(radar.x-2*panelScale,radar.y+2*panelScale),ImVec2(radar.x+2*panelScale,radar.y+2*panelScale),IM_COL32_WHITE);
        if(!game.exploration&&game.phase==lp::CampaignPhase::Playing){
            ImVec2 center(x+w/2,y+h/2);if(auto projected=screen(presentedAim,viewport))center=*projected;
            if(auto quad=lp::hudAimQuad(center.x-x,center.y-y,panelScale,presentedAimLocked,hudLogical[0],hudLogical[1])){drawAtlasQuad(*quad);++(presentedAimLocked?redAimDraws:neutralAimDraws);}
            int magazine=mounted?(mounted->missiles[0]>0?1:0):game.magazine;
            int clip=mounted?1:game.weaponType>=0?lp::weaponDefinition(game.weaponType).clip:0;
            if(auto quad=lp::hudMagazineQuad(center.x-x,center.y-y,panelScale,magazine,clip,hudLogical[0],hudLogical[1]))drawAtlasQuad(*quad);
            if(config.testing.debugMenu&&game.target>=0){auto target=lp::enemyCenter(game.enemies[game.target].definition.type,game.enemies[game.target].position);
                if(auto p=screen(target,viewport)){auto color=IM_COL32(255,70,40,255);draw->AddCircle(*p,16*scale,color,20,2.f);draw->AddLine(center,*p,IM_COL32(255,80,40,70));
                    std::string hp=std::to_string(game.enemies[game.target].health);draw->AddText(ImVec2(p->x+18*scale,p->y),color,hp.c_str());}}
        }
        if(config.testing.debugMenu&&game.phase==lp::CampaignPhase::Playing&&!paused){
        for(const auto& pickup:game.pickups)if(pickup.enabled){auto pos=pickup.definition.position;pos.y+=40;
            if(auto p=screen(pos,viewport)){
                if(std::hypot(pos.x-player.position.x,pos.z-player.position.z)<350)
                    draw->AddText(ImVec2(p->x+8,p->y),IM_COL32_WHITE,(binding(lp::Pickup)+": "+std::string(weaponLabel(pickup.definition.type))).c_str());}}
        }
        draw->PopClipRect();
    }
    void release(){
        active=false;freeCamera={};snowFrames.clear();sprites.release();retireUiTexture(hudAtlas);retireUiTexture(duelAtlas);retireUiTexture(compactHudAtlas);retireUiTexture(partnerHudAtlas);retireUiTexture(downHud);retireUiTexture(radarAtlas);retireUiTexture(timerDigits);for(auto& resource:resources){resource->mesh.release();for(auto texture:resource->textures)glDeleteTextures(1,&texture);}resources.clear();enemyResources.clear();vehicleResources.clear();
    }
};
