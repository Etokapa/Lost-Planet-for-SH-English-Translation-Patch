#include "effects.hpp"
#include "camera.hpp"
#include "anchor_math.hpp"
#include "state_codec.hpp"
#include "post_beacon.hpp"
#include <cmath>
#include <iostream>

void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){try{
    {
        lp::Mission mission;mission.goal={0,0,-2100};mission.objects={{1,1,1,0,0,{0,10,0}},{4,1,1,0,0,{0,0,50}},
            {1,1,0,0,0,{900,20,0}},{1,1,1,0,2,{0,30,-1000}}};
        lp::PostState state;state.raiseTicks=71;
        check(!lp::postBeacon(mission,state,0,false,0),"Beacon turned on before the model was fully raised");
        state.raiseTicks=72;state.owner=1;state.returning=true;
        auto first=lp::postBeacon(mission,state,0,false,0);
        constexpr double rad=3.141592653589793/180;
        check(first&&first->position.y==260&&std::abs(first->yaw-(lp::sourceGameBearing({0,10,0},{900,20,0})+180)*rad)<1e-8&&!first->opposing,
            "Campaign beacon lost its height, disabled next post in chain, or shared team color");
        auto hostile=lp::postBeacon(mission,state,0,true,0),friendly=lp::postBeacon(mission,state,0,true,1);
        check(hostile&&hostile->opposing&&friendly&&!friendly->opposing,"Versus beacon ownership was not relative to the viewer");
        check(!lp::postBeacon(mission,state,1,true,0)&&!lp::postBeacon(mission,state,2,true,0),"Unrelated or disabled object got a beacon");
        state.owner=-1;
        auto last=lp::postBeacon(mission,state,3,true,0);
        check(last&&last->opposing&&std::abs(last->yaw-(lp::sourceGameBearing({0,30,-1000},mission.goal)+180)*rad)<1e-8,
            "Last beacon neglected the mission goal or authored army");
    }
    auto cable=lp::anchorRibbon({10,150,20},0,0,100);
    std::array<lp::Vec3,4> expected{{{7,147,20},{7,147,-80},{13,147,-80},{13,147,20}}};
    for(int i=0;i<4;i++)check(cable[i].x==expected[i].x&&cable[i].y==expected[i].y&&cable[i].z==expected[i].z,"Anchor ribbon local geometry changed");
    cable=lp::anchorRibbon({10,150,20},3.141592653589793/2,0,100);
    expected={{{10,147,17},{110,147,17},{110,147,23},{10,147,23}}};
    for(int i=0;i<4;i++)check(cable[i].x==expected[i].x&&cable[i].y==expected[i].y&&cable[i].z==expected[i].z,"Anchor ribbon rotation/handedness changed");
    for(int length:{0,1,1000})for(double yaw:{-2.,0.,1.})for(double pitch:{-1.,0.,1.}){
        cable=lp::anchorRibbon({},yaw,pitch,length);
        for(auto point:cable)check(std::isfinite(point.x)&&std::isfinite(point.y)&&std::isfinite(point.z),"Anchor ribbon produced nonfinite geometry");
        double width=std::hypot(cable[3].x-cable[0].x,cable[3].z-cable[0].z);
        check(std::abs(width-6)<1.5,"Anchor ribbon width depends on length/pitch");
    }
    for(int length:{-1,32768}){bool rejected=false;try{lp::anchorRibbon({},0,0,length);}catch(const std::exception&){rejected=true;}check(rejected,"Invalid cable length accepted");}
    for(double value:{std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity(),1e100}){
        bool rejected=false;try{lp::anchorRibbon({value,0,0},0,0,100);}catch(const std::exception&){rejected=true;}check(rejected,"Invalid cable origin accepted");}
    lp::CollisionWorld world;lp::CollisionTriangle floor;
    floor.vertices={lp::Vec3{-10000,0,-10000},lp::Vec3{10000,0,-10000},lp::Vec3{0,0,10000}};
    floor.minimum={-10000,0,-10000};floor.maximum={10000,0,10000};world.layers[0].push_back(floor);
    for(int type=0;type<lp::effectKindCount;type++)for(int frame=0;frame<8;frame++){
        auto spec=lp::effectSprite(static_cast<lp::EffectKind>(type),frame/10.0);
        check(spec.width>0&&spec.height>0&&spec.u>=0&&spec.v>=0&&spec.u+spec.width<=256&&spec.v+spec.height<=256,"Effect atlas rectangle exceeds logical image");
    }
    auto snow=lp::effectSprite(lp::EffectKind::SnowStep,0);
    check(snow.u==160&&snow.v==128&&snow.top==30&&snow.blend==lp::SpriteBlend::Half,"Footstep snow differs from recovered primitive");
    auto explosion=lp::effectSprite(lp::EffectKind::Explosion,.21);
    for(double age:{0.,.05,.09}){
        auto hit=lp::effectSprite(lp::EffectKind::EnemyHitFlash,age);
        check(hit.atlas==2&&hit.u==128&&hit.v==0&&hit.width==64&&hit.height==64&&hit.blend==lp::SpriteBlend::Add&&
              hit.left==-75&&hit.right==75&&hit.bottom==-75&&hit.top==75,"Shared hit flash used the Akrid animation instead of its fixed additive artwork");
    }
    {
        const lp::Vec3 origin{100,40,200};
        const auto& spec=lp::weaponMarkerSprite;
        check(spec.atlas==0&&spec.u==149&&spec.v==142&&spec.width==1&&spec.height==1&&spec.blend==lp::SpriteBlend::Half,"Pickup marker lost its half-blended original texel");
        const int edges[][4]{{-92,-10,27,38},{-92,-10,-38,-27},{-92,-83,-38,38},
                            {83,92,-38,38},{10,92,27,38},{10,92,-38,-27}};
        auto close=[](lp::Vec3 lhs,lp::Vec3 rhs){return std::hypot(lhs.x-rhs.x,lhs.y-rhs.y,lhs.z-rhs.z)<1e-6;};
        auto initial=lp::weaponPickupMarker(origin,0),rotated=lp::weaponPickupMarker(origin,90),wrapped=lp::weaponPickupMarker(origin,450);
        auto interpolated=lp::weaponPickupMarker(origin,90.5);
        check(!close(interpolated[0][0],rotated[0][0]),"Pickup rotation is not interpolated between native ticks");
        for(int i=0;i<6;i++){
            auto [left,right,bottom,top]=edges[i];
            double x[]{double(left),double(left),double(right),double(right)},y[]{double(top),double(bottom),double(bottom),double(top)};
            for(int j=0;j<4;j++){
                check(close(initial[i][j],{origin.x+x[j],origin.y+y[j],origin.z}),"Original marker strip placement changed");
                check(close(rotated[i][j],{origin.x,origin.y+y[j],origin.z+x[j]})&&close(rotated[i][j],wrapped[i][j]),
                      "Marker rotation rate, handedness or wrap changed");
            }
        }
    }
    {
        lp::Vec3 origin{20,40,-60},forward{0,0,-4000};
        for(int silent:{0,1})check(!lp::projectileVisual(silent,0,origin,forward),"Machine or missile invented an in-flight sprite");
        for(auto [ticks,radius]:{std::pair{0,10},{1,11},{48,26},{300,110}}){
            auto energy=lp::projectileVisual(2,ticks,origin,forward);
            check(energy&&energy->count==1&&energy->sprite.atlas==1&&energy->sprite.u==0&&energy->sprite.v==128&&energy->sprite.width==64&&energy->sprite.height==64&&
                 energy->quads[0][0].x==20-radius&&energy->quads[0][0].y==40+radius&&energy->quads[0][0].z==-60&&
                 energy->quads[0][2].x==20+radius&&energy->quads[0][2].y==40-radius,"Energy flight used the wrong cell, dimensions or charge scaling");
        }
        auto plasma=lp::projectileVisual(3,0,origin,forward);
        check(plasma&&plasma->count==2&&plasma->sprite.atlas==1&&plasma->sprite.u==140&&plasma->sprite.v==240&&plasma->sprite.width==8&&plasma->sprite.height==8&&
            plasma->quads[0][0].x==20&&plasma->quads[0][0].y==70&&plasma->quads[0][1].z==140&&plasma->quads[0][2].y==10&&
            plasma->quads[1][0].x==-10&&plasma->quads[1][2].x==50&&plasma->quads[1][2].z==140,"Plasma lost its crossed, rearward source quads");
        lp::Vec3 muzzle{120,200,-300};
        auto launch=lp::projectileVisual(3,0,origin,forward,muzzle);
        check(launch&&launch->quads[0][1].z==muzzle.z&&launch->quads[0][0].z<muzzle.z&&
            launch->quads[0][1].x==muzzle.x,"New Plasma beam does not begin at the barrel");
        for(auto direction:{lp::Vec3{4000,0,0},lp::Vec3{-1000,2000,-1000},lp::Vec3{0,-4000,0}}){
            auto rotated=lp::projectileVisual(3,0,origin,direction);
            for(const auto& quad:rotated->quads){auto a=quad[0],b=quad[1],c=quad[3];
                check(std::abs(std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)-200)<2&&std::abs(std::hypot(a.x-c.x,a.y-c.y,a.z-c.z)-60)<2,
                      "Projectile pitch/yaw distorted its source dimensions");
            }
        }
    }
    const lp::Vec3 grenade{10,20,-50},near{809,900,-50},edge{810,900,-50};
    auto flying=lp::grenadeVisual(grenade,near,48);
    check(flying.position.y==20&&flying.sprite.atlas==0&&flying.sprite.u==193&&flying.sprite.v==161&&flying.sprite.width==28&&flying.sprite.height==31,"Grenade flight lost original origin or pure atlas rectangle");
    for(int tick=49;tick<=60;tick++){
        auto close=lp::grenadeVisual(grenade,near,tick),far=lp::grenadeVisual(grenade,edge,tick);
        check(close.position.x==809&&close.position.y==900&&far.position.x==10&&far.position.y==20,"Grenade blast moved the wrong viewer/origin at the strict planar radius");
        auto s=close.sprite;check(s.atlas==2&&s.u==64*((tick-49)/3)&&s.v==0&&s.width==64&&s.height==64&&s.bottom==-250&&s.top==1150&&s.blend==lp::SpriteBlend::Add,"Grenade blast lost authored animation or raised quad");
    }
    auto middle=lp::effectSprite(lp::EffectKind::MiddleExplosion,.21),fire=lp::effectSprite(lp::EffectKind::FireFlash,0);
    check(middle.atlas==2&&middle.u==128&&middle.v==0&&middle.width==64&&middle.left==-300&&middle.right==300&&middle.bottom==-300&&middle.top==400,"Cyclops medium blast differs from original type 21");
    check(fire.atlas==2&&fire.u==0&&fire.v==128&&fire.width==128&&fire.height==64&&fire.left==-50&&fire.top==50,"Cyclops fire flash differs from original type 23");
    {lp::Effects transient;transient.spawn(lp::EffectKind::MiddleExplosion,{});transient.spawn(lp::EffectKind::FireFlash,{});
        for(int i=0;i<3;i++)transient.tick(world);check(transient.active.size()==2,"Fire flash lost its last interpolated substep");
        transient.tick(world);check(transient.active.size()==1&&transient.active[0].kind==lp::EffectKind::MiddleExplosion,"Fire flash outlived its source frame");
        for(int i=4;i<12;i++)transient.tick(world);check(transient.active.size()==1,"Medium explosion lost its last substep");
        transient.tick(world);check(transient.active.empty(),"Medium explosion exceeded four source frames");}
    auto burst=lp::effectSprite(lp::EffectKind::SnowBurst,.21);check(burst.atlas==2&&burst.u==128&&burst.v==64&&burst.left==-600&&burst.right==600&&burst.bottom==-250&&burst.top==1150,"Mantis snow burst does not use original type-20 geometry/atlas");
    auto machine=lp::effectSprite(lp::EffectKind::MachineMuzzle,.1);check(machine.atlas==1&&machine.u==160&&machine.v==128&&machine.width==32,"Machine muzzle does not use recovered original atlas frames");
    {lp::Effects flashes;
        flashes.flashFoot(lp::EffectKind::MachineMuzzle,{},0);
        flashes.flashFoot(lp::EffectKind::MissileMuzzle,{},1);
        flashes.spawn(lp::EffectKind::MachineMuzzle,{});
        flashes.tickMuzzles();
        flashes.flashFoot(lp::EffectKind::EnergyMuzzle,{10,20,30},0);
        check(flashes.active.size()==3&&flashes.active[0].kind==lp::EffectKind::EnergyMuzzle&&flashes.active[0].age==0&&
              flashes.active[1].footActor==1&&flashes.active[1].age>0&&flashes.active[2].footActor==-1,
              "Replacing a player's flash disturbed the other actor or a world-space emitter");
    }
    check(std::string_view(lp::effectAtlasKeys[1])=="effect.jar!/efｆect2.bmp","Live additive bank is not effect2");
    for(int weapon=0;weapon<4;weapon++)for(int frame=0;frame<4;frame++){
        auto flash=lp::effectSprite(lp::muzzleEffect(weapon),frame*.1);
        check(flash.atlas==1&&flash.blend==lp::SpriteBlend::Add,"Gun flash sampled pure/T-ENG atlas or used alpha blending");
    }
    check(lp::effectSprite(lp::EffectKind::MissileMuzzle,0).v==192&&lp::effectSprite(lp::EffectKind::EnergyMuzzle,.3).u==192,"Missile/energy muzzle atlas changed");
    for(auto [value,radius]:{std::pair{0,30},{1,31},{15,45},{16,86},{17,87},{18,48},{100,130}})
        for(int frame=0;frame<4;++frame){
            auto sprite=lp::energyMuzzleSprite(frame,value);
            check(sprite.atlas==1&&sprite.u==64*frame&&sprite.v==0&&sprite.blend==lp::SpriteBlend::Add&&
                sprite.left==-radius&&sprite.right==radius&&sprite.bottom==-radius&&sprite.top==radius,
                "Energy muzzle lost its charge size, critical pulse or additive atlas");
        }
    check(explosion.atlas==2&&explosion.u==128&&explosion.width==64&&explosion.v==0,"Explosion uses obsolete atlas layout");
    for(int frame=0;frame<4;frame++){
        auto charged=lp::effectSprite(lp::EffectKind::ChargedExplosion,frame*.1);
        check(charged.atlas==1&&charged.u==64*frame&&charged.v==0&&charged.width==64&&charged.height==64&&charged.left==-600&&charged.right==600&&charged.bottom==-600&&charged.top==800&&charged.blend==lp::SpriteBlend::Add,"Charged impact must use the first additive atlas, not the missile atlas");
        auto hit=lp::effectSprite(lp::EffectKind::AkridSplash,frame*.1),dissolve=lp::effectSprite(lp::EffectKind::AkridDissolve,frame*.1);
        check(hit.atlas==0&&hit.u==2+64*frame&&hit.v==2&&hit.width==60&&hit.left==-100&&hit.right==100&&hit.blend==lp::SpriteBlend::Half,"Original spider hit splash rectangle/blend changed");
        check(dissolve.atlas==1&&dissolve.u==2+64*((frame+1)%4)&&dissolve.v==66+64*((frame+1)/4)&&dissolve.width==60&&dissolve.top==100&&dissolve.blend==lp::SpriteBlend::HalfAdd,"Spider dissolve must use its original rectangle without darkening its black border");
    }
    {lp::Effects splashes;for(int i=0;i<32;i++)check(splashes.spawn(i%2?lp::EffectKind::AkridSplash:lp::EffectKind::AkridDissolve,{}),"Original shared splash pool too small");
        check(!splashes.spawn(lp::EffectKind::AkridSplash,{}),"Splash pool exceeded 32 entries");
        for(int i=0;i<11;i++)splashes.tick(world);check(splashes.active.size()==32,"Splash lost final source sample");
        splashes.tick(world);check(splashes.active.empty(),"Splash exceeded four source samples");}
    lp::Effects effects;effects.spawn(lp::EffectKind::SnowStep,{0,10,0});
    for(int i=0;i<30;i++)effects.tick(world);
    check(effects.active.size()==1&&effects.active[0].settled&&effects.active[0].position.y==0,"Snow step did not settle on original collision floor");
    for(int i=0;i<30;i++)effects.tick(world);check(effects.active.size()==1,"Footstep snow lost its twentieth source frame");
    for(int i=0;i<3;i++)effects.tick(world);check(effects.active.empty(),"Footstep snow failed to expire on source call 21");
    for(double yaw:{0.,45.9,-33.3,90.,179.9,-179.9}){
        lp::Effects steps;steps.spawn(lp::EffectKind::SnowStep,{0,1000,0},yaw*3.141592653589793/180);
        float degrees=static_cast<float>(yaw)+180;while(degrees>=180)degrees-=360;while(degrees< -180)degrees+=360;
        auto delta=lp::sourceYawOffset({0,0,15},static_cast<int>(degrees)*3.141592653589793/180);
        for(int call=1;call<=20;call++){
            for(int substep=0;substep<3;substep++)steps.tick(world);
            check(steps.active.size()==1,"Snow block expired before original restFrame became negative");
            const auto& block=steps.active.front();
            check(std::abs(block.position.x-call*delta.x)<1e-8&&std::abs(block.position.z-call*delta.z)<1e-8&&
                std::abs(block.position.y-(1000-5*call*(call-1)/2))<1e-8,"Snow source displacement/gravity endpoint differs");
            check(block.velocity.y==-50*call&&!block.settled,"Snow source velocity or grounded state differs");
        }
        steps.tick(world);steps.tick(world);check(steps.active.size()==1,"Snow block expired before final source boundary");
        steps.tick(world);check(steps.active.empty(),"Snow block survived source restFrame=-1");
    }
    {lp::Effects steps;steps.spawn(lp::EffectKind::SnowStep,{0,150,0});
        for(int tick=1;tick<=27;tick++){steps.tick(world);check(steps.active[0].settled==(tick==27),"Snow settled between source elevation queries");}
        auto settled=steps.active[0].position;
        for(int tick=0;tick<30;tick++)steps.tick(world);
        check(steps.active[0].position.x==settled.x&&steps.active[0].position.y==0&&steps.active[0].position.z==settled.z,"Settled source snow continued moving");}
    for(int offset:{1,2,3,25,26,27,58,59,60,61,62}){
        lp::Mission mission;mission.life=1000;mission.heat=100;lp::Campaign expected,resumed;expected.reset(mission,world);
        expected.effects.spawn(lp::EffectKind::SnowStep,{0,150,0},.8);
        for(int tick=0;tick<offset;tick++)expected.effects.tick(world);
        lp::decodeCampaignState(resumed,lp::encodeCampaignState(expected));
        for(int tick=offset;tick<63;tick++){
            expected.effects.tick(world);resumed.effects.tick(world);
            check(lp::campaignState(expected)==lp::campaignState(resumed),"Partial snow step diverged after checkpoint restore");
        }
    }
    {lp::Mission mission;mission.life=1000;mission.heat=100;mission.snow=true;mission.spawn.y=10000;
        lp::Campaign airborne,grounded;airborne.reset(mission,world);mission.spawn.y=0;grounded.reset(mission,world);
        // Mission initialization snaps to ground; explicitly seed a falling
        // actor here to exercise the in-flight emission guard, not spawning.
        airborne.player.position.y=airborne.player.previous.y=10000;airborne.player.grounded=false;
        for(int tick=0;tick<18;tick++){airborne.tick(world,{1});grounded.tick(world,{1});}
        check(!airborne.player.grounded&&airborne.effects.emitted[static_cast<int>(lp::EffectKind::SnowStep)]==0,"Airborne movement emitted grounded snow");
        check(grounded.effects.emitted[static_cast<int>(lp::EffectKind::SnowStep)]==1,"Grounded source walking marker stopped emitting snow");}
    for(int i=0;i<10;i++)check(effects.spawn(lp::EffectKind::SnowStep,{}),"Original footstep pool too small");
    check(!effects.spawn(lp::EffectKind::SnowStep,{}),"Footstep pool unbounded");
    for(int i=0;i<20;i++)check(effects.spawn(lp::EffectKind::SnowImpact,{}),"Original impact pool too small");
    check(!effects.spawn(lp::EffectKind::Explosion,{}),"Impact pool unbounded");
    check(!effects.spawn(lp::EffectKind::ChargedExplosion,{}),"Charged impact escaped the shared impact pool");
    for(int fps:{30,60,144,1000}){
        lp::Effects replay;replay.spawn(lp::EffectKind::SnowStep,{0,50,0});replay.spawn(lp::EffectKind::Explosion,{});lp::Clock clock;
        for(int frame=0;frame<fps*3;frame++)for(int tick=clock.advance(1.0/fps);tick>0;tick--)replay.tick(world);
        check(replay.active.empty(),"Effects lifetime depends on presentation FPS");
    }
    for(double yaw:{0.0,1.0,-2.0}){
        lp::Vec3 eye{100,200,300},target{eye.x+std::sin(yaw)*1000,eye.y,eye.z-std::cos(yaw)*1000};
        auto transform=lp::cameraAttached(eye,target),view=lp::gameView(eye,target);
        double x=transform[12]-eye.x,y=transform[13]-eye.y,z=transform[14]-eye.z;
        double depth=-(view[2]*x+view[6]*y+view[10]*z);
        check(std::abs(depth-254)<.001,"Snow lens did not stay 254 units in front of camera");
        check(std::abs(view[0]*x+view[4]*y+view[8]*z)<.001,"Snow lens offset from camera axis");
    }
    std::cout<<"Recovered atlas rectangles, snow physics/pools/lifetimes and camera lens tests passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
