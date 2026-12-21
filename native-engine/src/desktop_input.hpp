#pragma once
#include "campaign.hpp"
#include "locale.hpp"
#include <SDL3/SDL.h>
#include <set>

// Preserve physical transitions, including aliases and taps shorter than a game tick.
class DesktopInput {
    std::set<SDL_Scancode> keys_;
    std::set<SDL_GamepadButton> buttons_;
    std::array<bool,2> triggers_{};
    lp::Json settings_;std::array<int,19> keyboard_{},controller_{};
    bool configured_{},keyboardEnabled_{true},controllerEnabled_{true},typeB_{},focused_{true};
    std::string orientation_{"landscape-left"};
    lp::InputQueue queue_;
    void update(){std::uint32_t mask=0;
        if(keyboardEnabled_&&keys_.contains(SDL_SCANCODE_ESCAPE))mask|=lp::Pause;
        if(controllerEnabled_&&buttons_.contains(SDL_GAMEPAD_BUTTON_START))mask|=lp::Pause;
        if(!configured_){if(triggers_[1])mask|=lp::Attack;for(auto key:keys_)mask|=keyboardAction(key);for(auto button:buttons_)mask|=controllerAction(button);}
        else {
            for(int action=0;action<19;action++){
                if(keyboardEnabled_&&keyboard_[action]>0&&keys_.contains(static_cast<SDL_Scancode>(keyboard_[action])))mask|=1u<<action;
                int binding=controller_[action];
                if(controllerEnabled_&&((binding>=0&&binding<SDL_GAMEPAD_BUTTON_COUNT&&buttons_.contains(static_cast<SDL_GamepadButton>(binding)))||(binding==32&&triggers_[0])||(binding==33&&triggers_[1])))mask|=1u<<action;
            }
            // Keep directional arrows and Confirm usable without stealing remapped keys.
            if(keyboardEnabled_){for(auto key:keys_){
                // Explicit assignments override fallback arrows/phone aliases.
                // Otherwise binding 0 to Reload also fired Type-A Attack.
                if(std::find(keyboard_.begin(),keyboard_.end(),static_cast<int>(key))!=keyboard_.end())continue;
                if(key==SDL_SCANCODE_LEFT)mask|=1;if(key==SDL_SCANCODE_RIGHT)mask|=2;
                if(key==SDL_SCANCODE_UP)mask|=4;if(key==SDL_SCANCODE_DOWN)mask|=8;
                if(key==SDL_SCANCODE_KP_ENTER)mask|=lp::Confirm;
                bool shifted=keys_.contains(SDL_SCANCODE_LSHIFT)||keys_.contains(SDL_SCANCODE_RSHIFT);
                if(shifted&&key==SDL_SCANCODE_3)mask|=phoneAction('#',typeB_,orientation_);
                else if(shifted&&key==SDL_SCANCODE_8)mask|=phoneAction('*',typeB_,orientation_);
                else if(key>=SDL_SCANCODE_1&&key<=SDL_SCANCODE_9)mask|=phoneAction(static_cast<char>('1'+key-SDL_SCANCODE_1),typeB_,orientation_);
                if(key==SDL_SCANCODE_0||key==SDL_SCANCODE_KP_0)mask|=phoneAction('0',typeB_,orientation_);
                if(key==SDL_SCANCODE_KP_MULTIPLY)mask|=phoneAction('*',typeB_,orientation_);
                if(key==SDL_SCANCODE_NONUSHASH)mask|=phoneAction('#',typeB_,orientation_);
                if(key>=SDL_SCANCODE_KP_1&&key<=SDL_SCANCODE_KP_9)mask|=phoneAction(static_cast<char>('1'+key-SDL_SCANCODE_KP_1),typeB_,orientation_);
            }}
            // Retain the R2 fallback for user maps that have not assigned it.
            bool triggerAssigned=false;for(int code:controller_)triggerAssigned|=code==33;
            if(controllerEnabled_&&!triggerAssigned&&triggers_[1])mask|=lp::Attack;
        }queue_.submit(mask);
    }
public:
    // Recovery/navigation keys remain available in menus even when gameplay is
    // controller-only, or that controller has disconnected. Never feed these
    // twice through both the native menu and the gameplay transition queue.
    static std::uint32_t menuKey(SDL_Scancode key){switch(key){
        case SDL_SCANCODE_LEFT:return 1;case SDL_SCANCODE_RIGHT:return 2;
        case SDL_SCANCODE_UP:return 4;case SDL_SCANCODE_DOWN:return 8;
        case SDL_SCANCODE_RETURN:case SDL_SCANCODE_KP_ENTER:return lp::Confirm;
        case SDL_SCANCODE_ESCAPE:return lp::Back;default:return 0;}}
    static lp::Json forController(const lp::Json& input,const std::string& guid,const std::string& orientation={}){auto result=input;if(!orientation.empty())result["orientation"]=orientation;
        auto key="controller-"+guid;if(!guid.empty()&&input.contains(key))result["controller"]=input[key];return result;}
    static constexpr const char* actionNames[]{"Move left","Move right","Move forward","Move back","Camera left","Camera right","Attack / Inspect","Reload","Swap / Pick Up","Grenade","Confirm","Anchor","Quick Turn","Aim up","Aim down","Back / Menu","Change Mode","Toggle Aim","Move Camera"};
    static const char* actionLabel(int index){
        const char* labels[]{lp::tr("Move left"),lp::tr("Move right"),lp::tr("Move forward"),lp::tr("Move back"),lp::tr("Camera left"),lp::tr("Camera right"),lp::tr("Attack / Inspect"),lp::tr("Reload"),lp::tr("Swap / Pick Up"),lp::tr("Grenade"),lp::tr("Confirm"),lp::tr("Anchor"),lp::tr("Quick Turn"),lp::tr("Aim up"),lp::tr("Aim down"),lp::tr("Back / Menu"),lp::tr("Change Mode"),lp::tr("Toggle Aim"),lp::tr("Move Camera")};
        return index>=0&&index<19?labels[index]:lp::tr("Unbound");
    }
    static std::uint32_t phoneAction(char phone,bool typeB,const std::string& orientation="landscape-left"){
        // Physical digit aliases recovered from AppGB.ChengeKey and the
        // existing preservation control tables. Action bindings remain
        // screen-relative; rotating the phone table must not rotate them twice.
        constexpr std::array<std::uint32_t,12> leftA{lp::Attack,0,0,0,0,lp::Grenade,lp::ChangeMode,lp::QuickTurn,lp::Reload,lp::ToggleAim,lp::MoveCamera,lp::Anchor};
        constexpr std::array<std::uint32_t,12> leftB{lp::ToggleAim,0,16,0,lp::ChangeMode,lp::QuickTurn,lp::MoveCamera,lp::Reload,32,lp::Anchor,lp::Attack,lp::Grenade};
        constexpr std::array<std::uint32_t,12> portraitA{lp::Reload,lp::MoveCamera,lp::ToggleAim,lp::MoveCamera,lp::ChangeMode,lp::Grenade,lp::ChangeMode,lp::Attack,lp::QuickTurn,lp::Attack,lp::Anchor,lp::Anchor};
        constexpr std::array<std::uint32_t,12> portraitB{lp::Reload,lp::MoveCamera,lp::ChangeMode,lp::Anchor,16,lp::QuickTurn,32,lp::Attack,lp::ToggleAim,lp::Attack,lp::Grenade,0};
        constexpr std::array<std::uint32_t,12> rightA{lp::Attack,0,0,0,lp::ChangeMode,lp::Grenade,0,lp::ToggleAim,lp::Reload,lp::QuickTurn,lp::Anchor,lp::MoveCamera};
        constexpr std::array<std::uint32_t,12> rightB{lp::ToggleAim,0,32,0,lp::MoveCamera,lp::QuickTurn,lp::ChangeMode,lp::Anchor,16,lp::Reload,lp::Grenade,lp::Attack};
        int index=phone>='0'&&phone<='9'?phone-'0':phone=='#'?10:phone=='*'?11:-1;if(index<0)return 0;
        const auto& table=orientation=="portrait"?(typeB?portraitB:portraitA):orientation=="landscape-right"?(typeB?rightB:rightA):(typeB?leftB:leftA);return table[index];
    }
    static std::string phoneName(int action,bool typeB,const std::string& orientation="landscape-left"){
        if(action<0||action>=19)return {};
        if(action<4){const char* portrait[]{lp::tr("D-Pad left"),lp::tr("D-Pad right"),lp::tr("D-Pad up"),lp::tr("D-Pad down")};const char* left[]{lp::tr("D-Pad up (rotated)"),lp::tr("D-Pad down (rotated)"),lp::tr("D-Pad right (rotated)"),lp::tr("D-Pad left (rotated)")};const char* right[]{lp::tr("D-Pad down (rotated)"),lp::tr("D-Pad up (rotated)"),lp::tr("D-Pad left (rotated)"),lp::tr("D-Pad right (rotated)")};return (orientation=="portrait"?portrait:orientation=="landscape-right"?right:left)[action];}
        std::string result=action==6||action==10?lp::tr("Confirm"):action==8?lp::tr("R Soft Key"):action==15?lp::tr("L Soft Key"):"";
        for(char phone:std::string("0123456789#*"))if(phoneAction(phone,typeB,orientation)==(1u<<action)){if(!result.empty())result+=" / ";result+=phone;}return result;
    }
    static std::array<int,19> defaultKeyboard(){return {SDL_SCANCODE_A,SDL_SCANCODE_D,SDL_SCANCODE_W,SDL_SCANCODE_S,SDL_SCANCODE_Q,SDL_SCANCODE_E,SDL_SCANCODE_SPACE,SDL_SCANCODE_R,SDL_SCANCODE_F,SDL_SCANCODE_G,SDL_SCANCODE_RETURN,SDL_SCANCODE_V,SDL_SCANCODE_T,SDL_SCANCODE_I,SDL_SCANCODE_K,SDL_SCANCODE_ESCAPE,SDL_SCANCODE_C,SDL_SCANCODE_Z,SDL_SCANCODE_X};}
    static std::array<int,19> defaultController(){return {SDL_GAMEPAD_BUTTON_DPAD_LEFT,SDL_GAMEPAD_BUTTON_DPAD_RIGHT,SDL_GAMEPAD_BUTTON_DPAD_UP,SDL_GAMEPAD_BUTTON_DPAD_DOWN,-1,-1,33,SDL_GAMEPAD_BUTTON_WEST,SDL_GAMEPAD_BUTTON_SOUTH,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,SDL_GAMEPAD_BUTTON_SOUTH,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,SDL_GAMEPAD_BUTTON_NORTH,-1,-1,SDL_GAMEPAD_BUTTON_EAST,32,-1,-1};}
    static void migrateBindings(lp::Json& input){
        if(input.value("controllerLayout",0)>=1)return;
        const auto defaults=defaultController();
        for(auto& [key,bindings]:input.items())if((key=="controller"||key.starts_with("controller-"))&&bindings.is_array()){
            auto migrate=[&](size_t action,int legacy){if(action<bindings.size()&&bindings[action]==legacy)bindings[action]=defaults[action];};
            migrate(6,SDL_GAMEPAD_BUTTON_SOUTH);migrate(8,SDL_GAMEPAD_BUTTON_EAST);
            migrate(10,SDL_GAMEPAD_BUTTON_START);migrate(15,SDL_GAMEPAD_BUTTON_BACK);
            for(auto& binding:bindings)if(binding==SDL_GAMEPAD_BUTTON_START)binding=-1;
        }
        input["controllerLayout"]=1;
    }
    void configure(const lp::Json& settings){if(configured_&&settings==settings_)return;clear();settings_=settings;configured_=true;
        auto device=settings.value("device",std::string("keyboard"));keyboardEnabled_=device=="keyboard";controllerEnabled_=device=="controller";
        typeB_=settings.value("controlScheme",std::string("A"))=="B";orientation_=settings.value("orientation",std::string("landscape-left"));keyboard_=defaultKeyboard();controller_=defaultController();
        for(auto key:{"keyboard","controller"})if(settings.contains(key)&&settings[key].is_array()){
            auto& bindings=std::string(key)=="keyboard"?keyboard_:controller_;
            for(size_t i=0;i<std::min(bindings.size(),settings[key].size());i++)if(settings[key][i].is_number_integer()){
                int value=settings[key][i].get<int>();bool pad=std::string(key)=="controller";int limit=pad?34:SDL_SCANCODE_COUNT;
                if(value>=-1&&value<limit&&(!pad||value!=SDL_GAMEPAD_BUTTON_START))bindings[i]=value;}
        }
    }
    static std::uint32_t keyboardAction(SDL_Scancode key){
        switch(key){
        case SDL_SCANCODE_A:case SDL_SCANCODE_LEFT:return 1;
        case SDL_SCANCODE_D:case SDL_SCANCODE_RIGHT:return 2;
        case SDL_SCANCODE_W:case SDL_SCANCODE_UP:return 4;
        case SDL_SCANCODE_S:case SDL_SCANCODE_DOWN:return 8;
        case SDL_SCANCODE_Q:return 16;case SDL_SCANCODE_E:return 32;
        case SDL_SCANCODE_SPACE:return lp::Attack;case SDL_SCANCODE_R:return lp::Reload;
        case SDL_SCANCODE_F:return lp::Pickup;case SDL_SCANCODE_G:return lp::Grenade;
        case SDL_SCANCODE_V:return lp::Anchor;case SDL_SCANCODE_T:return lp::QuickTurn;
        case SDL_SCANCODE_I:return lp::AimUp;case SDL_SCANCODE_K:return lp::AimDown;
        case SDL_SCANCODE_RETURN:case SDL_SCANCODE_KP_ENTER:return lp::Confirm;
        default:return 0;}
    }
    static std::uint32_t controllerAction(SDL_GamepadButton button){
        switch(button){
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:return 1;case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:return 2;
        case SDL_GAMEPAD_BUTTON_DPAD_UP:return 4;case SDL_GAMEPAD_BUTTON_DPAD_DOWN:return 8;
        case SDL_GAMEPAD_BUTTON_SOUTH:return lp::Pickup|lp::Confirm;case SDL_GAMEPAD_BUTTON_WEST:return lp::Reload;
        case SDL_GAMEPAD_BUTTON_EAST:return lp::Back;case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:return lp::Grenade;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:return lp::Anchor;case SDL_GAMEPAD_BUTTON_NORTH:return lp::QuickTurn;
        case SDL_GAMEPAD_BUTTON_START:return lp::Pause;default:return 0;}
    }
    void key(SDL_Scancode key,bool down){if(down&&focused_)keys_.insert(key);else keys_.erase(key);update();}
    void button(SDL_GamepadButton button,bool down){if(down&&focused_)buttons_.insert(button);else buttons_.erase(button);update();}
    void trigger(Sint16 value,int side=1){if(side<0||side>1)return;triggers_[side]=focused_&&value>(triggers_[side]?8000:11000);update();}
    void focus(bool focused){focused_=focused;if(!focused)clear();}
    lp::ButtonFrame consume(){return queue_.consume();}
    void clear(){keys_.clear();buttons_.clear();triggers_={};queue_.clear();}
};
