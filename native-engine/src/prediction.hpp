#pragma once
#include "native_session.hpp"
namespace lp {
class GuestPrediction {
    std::deque<RemoteInput> pending_;std::uint64_t acknowledged_{};
public:
    void clear(){pending_.clear();acknowledged_=0;}
    void advance(Campaign& game,const CollisionWorld& world,std::uint64_t sequence,const CampaignInput& input,bool typeB){
        if(!sequence)return;if(pending_.size()>=240)throw std::runtime_error("Unacknowledged input exceeded eight seconds");
        pending_.push_back({sequence,input,typeB});game.actor(1).controlTypeB=typeB;game.predictMovement(world,input,1);
    }
    void reconcile(Campaign& game,const CollisionWorld& world,const SessionSnapshot& snapshot){
        if(snapshot.acknowledged<acknowledged_)throw std::runtime_error("Snapshot input acknowledgement went backwards");
        restoreCampaignState(game,snapshot.state);acknowledged_=snapshot.acknowledged;
        while(!pending_.empty()&&pending_.front().sequence<=acknowledged_)pending_.pop_front();
        for(const auto& input:pending_){game.actor(1).controlTypeB=input.typeB;game.predictMovement(world,input.input,1);}
    }
    size_t pending()const{return pending_.size();}
};
}
