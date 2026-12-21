#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdint>

// The phone was on/off. The motor levels are desktop equivalents, whereas
// the damage priorities and first pulse durations follow GameMain/VibMgr.
struct HapticPulse {
    int priority;Uint16 low,high;Uint32 milliseconds;
    static constexpr HapticPulse shot(){return {0,5000,10000,80};}
    static constexpr HapticPulse blast(){return {0,30000,12000,180};}
    static constexpr HapticPulse hit(int reaction){
        if(reaction==34)return {2,52000,31000,1300}; // Death state 60: 13 source ticks.
        if(reaction==28||reaction==29)return {3,56000,42000,1000};
        if(reaction>=1020)return {1,37000,22000,240}; // Native vehicle feedback.
        return {1,40000,23000,1000};
    }
    static constexpr HapticPulse sample(){return {4,65535,65535,1200};}
};
class GamepadHaptics {
    Uint64 until_{};int priority_=-1,strength_{};bool sample_{};
public:
    enum class Result {Sent,Suppressed,Disabled,ZeroStrength,NoController,Unsupported,Failed};
    static bool supported(SDL_Gamepad* pad){
        return pad&&SDL_GamepadConnected(pad)&&SDL_GetBooleanProperty(SDL_GetGamepadProperties(pad),SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN,false);
    }
    Result play(SDL_Gamepad* pad,HapticPulse pulse,bool enabled,int percent,Uint64 now,bool sample=false){
        if(!pad||!SDL_GamepadConnected(pad))return Result::NoController;
        if(!enabled)return Result::Disabled;
        const int strength=std::clamp(percent,0,100);
        if(!strength)return Result::ZeroStrength;
        if(!supported(pad))return Result::Unsupported;
        if(!sample&&now<until_&&pulse.priority<=priority_)return Result::Suppressed;
        auto scale=[strength](Uint16 value){return static_cast<Uint16>(static_cast<unsigned>(value)*strength/100);};
        if(!SDL_RumbleGamepad(pad,scale(pulse.low),scale(pulse.high),pulse.milliseconds))return Result::Failed;
        until_=now+pulse.milliseconds;priority_=pulse.priority;strength_=strength;sample_=sample;
        return Result::Sent;
    }
    void stop(SDL_Gamepad* pad){
        if(until_&&pad&&SDL_GamepadConnected(pad))SDL_RumbleGamepad(pad,0,0,0);
        until_=0;priority_=-1;strength_=0;sample_=false;
    }
    void refresh(SDL_Gamepad* pad,bool enabled,int strength,bool gameplay,Uint64 now){
        if(!until_)return;
        if(now>=until_){until_=0;priority_=-1;sample_=false;return;} // SDL timed stop.
        if(!enabled||strength_!=std::clamp(strength,0,100)||(!gameplay&&!sample_)||!pad||!SDL_GamepadConnected(pad))stop(pad);
    }
};
