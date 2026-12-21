#pragma once
#include "core.hpp"
#include <cmath>

namespace lp {
struct AimRequest {int enemy{},point{};Vec3 position{};};
struct AimSlot {bool enabled{},rounded{};int enemy{},point{};Vec3 position{};float distance{};};
struct AutoAimState {
    std::array<AimSlot,10> slots{};int current{-1},lastTick{-1};bool cyclePending{};
    const AimSlot* locked()const{return current>=0&&current<10&&slots[current].enabled?&slots[current]:nullptr;}
    static float sourceDistance(Vec3 a,Vec3 b){
        float x=static_cast<float>(b.x)-static_cast<float>(a.x),z=static_cast<float>(b.z)-static_cast<float>(a.z),square=x*x+z*z;
        if(std::isnan(square))throw std::runtime_error("Invalid auto-aim distance");
        int value=square>=2147483648.f?std::numeric_limits<int>::max():static_cast<int>(square);
        return static_cast<float>(std::sqrt(static_cast<double>(value)));
    }
    void refresh(const std::vector<AimRequest>& candidates,Vec3 camera){
        if(current< -1||current>=10)throw std::runtime_error("Invalid auto-aim slot");
        std::vector<AimSlot> requests;bool currentRequested=false;
        for(const auto& candidate:candidates){
            if(requests.size()>=20)break;
            auto position=Vec3{static_cast<float>(candidate.position.x),static_cast<float>(candidate.position.y),static_cast<float>(candidate.position.z)};
            auto distance=sourceDistance(position,camera);
            if(current>=0&&slots[current].enemy==candidate.enemy&&slots[current].point==candidate.point){
                auto& slot=slots[current];slot.distance=distance;position.y=static_cast<float>(static_cast<float>(position.y)+200.f);slot.position=position;currentRequested=true;
            }else requests.push_back({true,false,candidate.enemy,candidate.point,position,distance});
        }
        int limit=std::min(static_cast<int>(requests.size()),current>=0&&currentRequested?9:10);
        // Original selection sort is not stable: a swap may reverse later ties.
        for(size_t i=0;i+1<requests.size();i++){size_t nearest=i;float distance=requests[i].distance;
            for(size_t j=i+1;j<requests.size();j++)if(requests[j].distance<distance){nearest=j;distance=requests[j].distance;}
            if(nearest>i)std::swap(requests[i],requests[nearest]);}
        for(int i=0;i<10;i++)if(slots[i].enabled){
            if(i==current){if(!currentRequested){slots[i]={};current=-1;}}
            else{bool found=false;for(int j=0;j<limit;j++)if(slots[i].enemy==requests[j].enemy&&slots[i].point==requests[j].point){
                requests[j].enabled=false;slots[i].position=requests[j].position;slots[i].distance=requests[j].distance;found=true;break;}
                if(!found)slots[i]={};}
        }
        for(int j=0;j<limit;j++)if(requests[j].enabled)for(auto& slot:slots)if(!slot.enabled){slot=requests[j];slot.rounded=false;break;}
    }
    void select(bool cycle,bool resetRounded=true){
        if(current<0||cycle){
            if(current>=0&&cycle)slots[current].rounded=true;
            int closest=-1,unrounded=-1;float distance=std::numeric_limits<float>::max(),freshDistance=distance;
            for(int i=0;i<10;i++)if(slots[i].enabled){
                if(slots[i].distance<distance){distance=slots[i].distance;closest=i;}
                if(!slots[i].rounded&&slots[i].distance<freshDistance){freshDistance=slots[i].distance;unrounded=i;}}
            if(unrounded>=0){if(current>=0)slots[current].position={};current=unrounded;} // SAimAutoElem.Dispose only zeros position.
            else if(closest>=0){if(resetRounded)for(auto& slot:slots)if(slot.enabled)slot.rounded=false;current=closest;}
        }
    }
    void update(const std::vector<AimRequest>& candidates,Vec3 camera,bool cycle,bool resetRounded=true){refresh(candidates,camera);select(cycle,resetRounded);}
};
}
