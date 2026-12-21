#include "skeleton.hpp"
#include <algorithm>
#include <cmath>
#include <functional>

namespace lp {
namespace {
Affine identity(){return {1,0,0,0,0,1,0,0,0,0,1,0};}
Affine product(const Affine& a,const Affine& b){
    Affine result{};for(int r=0;r<3;r++){
        for(int c=0;c<3;c++)for(int k=0;k<3;k++)result[r*4+c]+=a[r*4+k]*b[k*4+c];
        result[r*4+3]=a[r*4+3];for(int k=0;k<3;k++)result[r*4+3]+=a[r*4+k]*b[k*4+3];
    }return result;
}
struct Quaternion{double w{1},x{},y{},z{};};
Quaternion rotation(const Affine& m){
    Quaternion q;double trace=m[0]+m[5]+m[10];
    if(trace>0){double s=std::sqrt(trace+1)*2;q={s/4,(m[9]-m[6])/s,(m[2]-m[8])/s,(m[4]-m[1])/s};}
    else if(m[0]>m[5]&&m[0]>m[10]){double s=std::sqrt(std::max(0.0,1+m[0]-m[5]-m[10]))*2;q={(m[9]-m[6])/s,s/4,(m[1]+m[4])/s,(m[2]+m[8])/s};}
    else if(m[5]>m[10]){double s=std::sqrt(std::max(0.0,1+m[5]-m[0]-m[10]))*2;q={(m[2]-m[8])/s,(m[1]+m[4])/s,s/4,(m[6]+m[9])/s};}
    else {double s=std::sqrt(std::max(0.0,1+m[10]-m[0]-m[5]))*2;q={(m[4]-m[1])/s,(m[2]+m[8])/s,(m[6]+m[9])/s,s/4};}
    return q;
}
Affine blend(const Affine& a,const Affine& b,double alpha){
    Affine aa=a,bb=b;std::array<double,3> sa{},sb{};
    for(int c=0;c<3;c++){
        sa[c]=std::sqrt(a[c]*a[c]+a[4+c]*a[4+c]+a[8+c]*a[8+c]);
        sb[c]=std::sqrt(b[c]*b[c]+b[4+c]*b[4+c]+b[8+c]*b[8+c]);
        if(sa[c]<.000001||sb[c]<.000001){Affine result{};for(int i=0;i<12;i++)result[i]=a[i]+alpha*(b[i]-a[i]);return result;}
        for(int r=0;r<3;r++){aa[r*4+c]/=sa[c];bb[r*4+c]/=sb[c];}}
    auto q=rotation(aa),v=rotation(bb);double dot=q.w*v.w+q.x*v.x+q.y*v.y+q.z*v.z;
    if(dot<0){dot=-dot;v={-v.w,-v.x,-v.y,-v.z};}
    double left=1-alpha,right=alpha;
    if(dot<.9995){double angle=std::acos(std::clamp(dot,-1.0,1.0)),denominator=std::sin(angle);
        left=std::sin((1-alpha)*angle)/denominator;right=std::sin(alpha*angle)/denominator;}
    Quaternion t{left*q.w+right*v.w,left*q.x+right*v.x,left*q.y+right*v.y,left*q.z+right*v.z};
    double norm=std::sqrt(t.w*t.w+t.x*t.x+t.y*t.y+t.z*t.z);t={t.w/norm,t.x/norm,t.y/norm,t.z/norm};
    Affine result{1-2*(t.y*t.y+t.z*t.z),2*(t.x*t.y-t.z*t.w),2*(t.x*t.z+t.y*t.w),0,
        2*(t.x*t.y+t.z*t.w),1-2*(t.x*t.x+t.z*t.z),2*(t.y*t.z-t.x*t.w),0,
        2*(t.x*t.z-t.y*t.w),2*(t.y*t.z+t.x*t.w),1-2*(t.x*t.x+t.y*t.y),0};
    for(int c=0;c<3;c++){double scale=sa[c]+alpha*(sb[c]-sa[c]);for(int r=0;r<3;r++)result[r*4+c]*=scale;}
    for(int r=0;r<3;r++)result[r*4+3]=a[r*4+3]+alpha*(b[r*4+3]-a[r*4+3]);return result;
}
}
TorsoAim torsoAim(Vec3 origin,Vec3 target,double bodyYaw){
    double x=target.x-origin.x,y=target.y-origin.y,z=target.z-origin.z;
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||!std::isfinite(bodyYaw))return {};
    double range=std::hypot(x,z);if(range<1e-6)return {};
    constexpr double pi=3.141592653589793;
    return {std::clamp(std::remainder(std::atan2(x,-z)-bodyYaw,2*pi),-pi/2,pi/2),
            std::clamp(-std::atan2(y,range),-pi/3,pi/3)};
}
Skeleton::Skeleton(const Json& mesh){
    const auto& vertices=mesh.at("rawVertices");if(vertices.size()%3)throw std::runtime_error("Invalid skeletal vertex count");
    for(size_t i=0;i<vertices.size();i+=3)source_.push_back({vertices[i].get<double>(),vertices[i+1].get<double>(),vertices[i+2].get<double>()});
    size_t bound=0;for(const auto& entry:mesh.at("bones")){
        Bone bone;bone.parent=entry.at("parent");bone.length=entry.at("length");
        if(bone.length<0)throw std::runtime_error("Negative bone vertex count");
        for(int i=0;i<12;i++)bone.bind[i]=entry.at("matrix").at(i).get<double>()/(i%4==3?1.0:4096.0);
        bound+=bone.length;bones_.push_back(bone);
    }
    if(!bones_.empty()&&bound!=source_.size())throw std::runtime_error("Bone vertex coverage differs from mesh");
}
std::vector<Vec3> Skeleton::pose(const Json* animation,int action,double sourceFrame)const{
    return pose(animation,AnimationSample{action,sourceFrame});
}
std::vector<Vec3> Skeleton::pose(const Json* animation,AnimationSample base,const AnimationSample* upper,int upperRoot,TorsoAim aim)const{
    if(!std::isfinite(aim.yaw)||!std::isfinite(aim.pitch))throw std::runtime_error("Non-finite torso aim");
    bool aimed=aim.yaw!=0||aim.pitch!=0;
    if(aimed&&(upperRoot<0||static_cast<size_t>(upperRoot)>=bones_.size()))throw std::runtime_error("Torso aim root out of range");
    if(bones_.empty())return source_;
    struct Track {const Json* matrices{};double phase{};size_t frame{},next{};};
    auto track=[&](AnimationSample sample){Track result;if(animation){
        if(animation->at("bones").get<size_t>()!=bones_.size())throw std::runtime_error("Animation bone count mismatch");
        const auto& actions=animation->at("actions");if(sample.action<0||static_cast<size_t>(sample.action)>=actions.size())throw std::runtime_error("Animation action out of range");
        result.matrices=&actions.at(sample.action).at("matrices");if(result.matrices->empty())throw std::runtime_error("Empty animation");
        if(!std::isfinite(sample.frame))throw std::runtime_error("Non-finite animation frame");
        auto count=result.matrices->size();double at=sample.loop?std::fmod(std::max(0.0,sample.frame),static_cast<double>(count)):
            std::clamp(sample.frame,0.0,static_cast<double>(count-1));
        result.frame=static_cast<size_t>(at);result.next=sample.loop?(result.frame+1)%count:std::min(result.frame+1,count-1);result.phase=at-result.frame;
    }return result;};
    auto lowerTrack=track(base),upperTrack=upper?track(*upper):lowerTrack;
    if(upper&&(upperRoot<0||static_cast<size_t>(upperRoot)>=bones_.size()))throw std::runtime_error("Upper animation root out of range");
    std::vector<bool> upperBone(bones_.size());
    if(upper)for(size_t i=0;i<bones_.size();i++){
        int ancestor=static_cast<int>(i);size_t depth=0;
        while(ancestor>=0){
            if(static_cast<size_t>(ancestor)>=bones_.size()||++depth>bones_.size())throw std::runtime_error("Invalid bone hierarchy");
            if(ancestor==upperRoot){upperBone[i]=true;break;}ancestor=bones_[ancestor].parent;
        }
    }
    std::vector<Affine> local(bones_.size()),global(bones_.size());std::vector<int> state(bones_.size());
    for(size_t i=0;i<bones_.size();i++){
        const auto& sample=upperBone[i]?upperTrack:lowerTrack;
        auto motion=identity();if(sample.matrices){Affine a{},b{};for(int k=0;k<12;k++){a[k]=sample.matrices->at(sample.frame).at(i*12+k);b[k]=sample.matrices->at(sample.next).at(i*12+k);}motion=blend(a,b,sample.phase);}
        local[i]=product(bones_[i].bind,motion);
    }
    std::function<void(size_t)> build=[&](size_t i){
        if(i>=bones_.size()||state[i]==1)throw std::runtime_error("Invalid bone hierarchy");if(state[i]==2)return;state[i]=1;
        int parent=bones_[i].parent;if(parent<0)global[i]=local[i];else{build(static_cast<size_t>(parent));global[i]=product(global[parent],local[i]);}
        if(aimed&&static_cast<int>(i)==upperRoot){
            // Rotate the entire subtree about its animated joint, not the model
            // origin. Model-axis rotation avoids the authored joint's rotated bind axes.
            double cy=std::cos(aim.yaw),sy=std::sin(aim.yaw),cp=std::cos(aim.pitch),sp=std::sin(aim.pitch);
            Affine rotation{cy,sy*sp,sy*cp,0,0,cp,-sp,0,-sy,cy*sp,cy*cp,0};
            auto rotated=product(rotation,global[i]);
            for(int r=0;r<3;r++)rotated[r*4+3]=global[i][r*4+3];global[i]=rotated;
        }state[i]=2;
    };
    std::vector<Vec3> result;result.reserve(source_.size());size_t vertex=0;
    for(size_t i=0;i<bones_.size();i++){build(i);const auto& m=global[i];for(int n=0;n<bones_[i].length;n++){
        auto v=source_.at(vertex++);result.push_back({m[0]*v.x+m[1]*v.y+m[2]*v.z+m[3],m[4]*v.x+m[5]*v.y+m[6]*v.z+m[7],m[8]*v.x+m[9]*v.y+m[10]*v.z+m[11]});}}
    return result;
}
}
