#include "skeleton.hpp"
#include <cmath>
#include <iostream>
#include <limits>

void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
lp::Affine matrix(double x=0,double y=0,double z=0){return {1,0,0,x,0,1,0,y,0,0,1,z};}
void same(lp::Vec3 a,lp::Vec3 b,const char* message){check(std::abs(a.x-b.x)+std::abs(a.y-b.y)+std::abs(a.z-b.z)<1e-8,message);}
int main(){try{
    lp::Json mesh={{"rawVertices",std::vector<double>(15)}, {"bones",lp::Json::array()}};
    const int parents[]{-1,0,1,1,2};
    const lp::Affine binds[]{matrix(),matrix(0,10),matrix(0,5),matrix(0,-10),matrix(5)};
    for(int i=0;i<5;i++){
        auto bind=binds[i];for(int k=0;k<12;k++)if(k%4!=3)bind[k]*=4096;
        mesh["bones"].push_back({{"parent",parents[i]},{"length",1},{"matrix",bind}});
    }
    lp::Json animation={{"bones",5},{"actions",lp::Json::array()}};
    for(int action=0;action<2;action++){
        lp::Json frames=lp::Json::array();
        for(int frame=0;frame<2;frame++){
            std::vector<double> values;for(int bone=0;bone<5;bone++){
                auto m=matrix();
                if(action==0){if(bone==0)m[3]=4;if(bone==1)m[7]=1;if(bone==3)m[11]=3+frame*2;}
                else {if(bone==0)m[3]=100;if(bone==1)m[7]=100;if(bone==2)m[3]=10+frame*2;
                    if(bone==3)m[11]=100;if(bone==4)m[11]=7+frame*2;}
                values.insert(values.end(),m.begin(),m.end());
            }frames.push_back(values);
        }animation["actions"].push_back({{"matrices",frames}});
    }
    lp::Skeleton skeleton(mesh);lp::AnimationSample base{0,.5},upper{1,.5,false};
    auto plain=skeleton.pose(&animation,base),mixed=skeleton.pose(&animation,base,&upper);
    same(mixed[0],plain[0],"Upper action replaced world root");same(mixed[1],plain[1],"Upper action detached pelvis");
    same(mixed[3],plain[3],"Reload froze/overrode leg animation");
    same(mixed[2],{15,16,0},"Upper root did not inherit walking pelvis");
    same(mixed[4],{20,16,8},"Hand/weapon subtree did not inherit upper action");
    auto identical=skeleton.pose(&animation,base,&base);
    for(size_t i=0;i<plain.size();i++)same(identical[i],plain[i],"Unsplit animation changed");
    constexpr double pi=3.141592653589793;
    auto aimed=skeleton.pose(&animation,base,nullptr,2,{pi/2,0});
    for(int bone:{0,1,2,3})same(aimed[bone],plain[bone],"Torso aim moved pelvis, pivot or legs");
    same(aimed[4],{4,16,-5},"Torso yaw did not rotate hand/weapon around joint");
    auto pitched=skeleton.pose(&animation,base,&upper,2,{0,-pi/2});
    same(pitched[4],{20,24,0},"Upper action and aiming did not compose at animated pivot");
    same(pitched[3],plain[3],"Aiming changed independent locomotion");
    auto right=lp::torsoAim({},{100,0,0},0),up=lp::torsoAim({},{0,100,-100},0);
    check(std::abs(right.yaw-pi/2)<1e-8&&std::abs(up.pitch+pi/4)<1e-8,"Model/world aim signs disagree");
    check(std::abs(lp::torsoAim({},{100,0,0},pi/2).yaw)<1e-8,"Aim ignored body rotation");
    same({lp::torsoAim({},{},0).yaw,lp::torsoAim({},{},0).pitch,0},{},"Coincident aim was not neutral");
    check(std::abs(lp::torsoAim({},{0,10000,-1},0).pitch)<=pi/3,"Torso pitch exceeded anatomical limit");
    bool badAim=false;try{skeleton.pose(&animation,base,nullptr,2,{std::numeric_limits<double>::quiet_NaN(),0});}catch(const std::exception&){badAim=true;}
    check(badAim,"Non-finite torso aim accepted");
    upper.frame=100;auto end=skeleton.pose(&animation,base,&upper);
    same(end[2],{16,16,0},"One-shot action wrapped instead of holding last frame");
    base.frame=2;auto loop=skeleton.pose(&animation,base);
    same(loop[3],{4,1,3},"Locomotion stopped looping");
    bool rejected=false;try{skeleton.pose(&animation,base,&upper,5);}catch(const std::exception&){rejected=true;}
    check(rejected,"Invalid upper root accepted");
    rejected=false;base.frame=std::numeric_limits<double>::quiet_NaN();
    try{skeleton.pose(&animation,base);}catch(const std::exception&){rejected=true;}check(rejected,"NaN sample accepted");
    std::cout<<"Layered animation, torso aiming, pelvis continuity, weapon subtree and one-shot/loop tests passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
