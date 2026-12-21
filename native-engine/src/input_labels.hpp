#pragma once
#include "desktop_input.hpp"
#include "locale.hpp"
#include <algorithm>
inline std::string actionBindingLabel(const lp::Config& config,const std::string& guid,std::uint32_t action){
    int index=0;while(index<19&&action!=(1u<<index))++index;if(index==19)return lp::tr("Unbound");
    auto settings=DesktopInput::forController(config.input,guid);bool controller=settings.value("device",std::string("keyboard"))=="controller";
    auto bindings=controller?DesktopInput::defaultController():DesktopInput::defaultKeyboard();auto key=controller?"controller":"keyboard";
    if(settings.contains(key)&&settings[key].is_array())for(size_t i=0;i<std::min(bindings.size(),settings[key].size());i++)if(settings[key][i].is_number_integer())bindings[i]=settings[key][i].get<int>();
    int code=bindings[index];if(controller){
        const char* label=nullptr;switch(code){
        case SDL_GAMEPAD_BUTTON_SOUTH:label="Cross / A";break;case SDL_GAMEPAD_BUTTON_EAST:label="Circle / B";break;
        case SDL_GAMEPAD_BUTTON_WEST:label="Square / X";break;case SDL_GAMEPAD_BUTTON_NORTH:label="Triangle / Y";break;
        case SDL_GAMEPAD_BUTTON_BACK:label="Select / Back";break;case SDL_GAMEPAD_BUTTON_START:label="Start / Menu";break;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:label="L1 / LB";break;case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:label="R1 / RB";break;
        case 32:label="L2 / LT";break;case 33:label="R2 / RT";break;default:if(code>=0&&code<SDL_GAMEPAD_BUTTON_COUNT)label=SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(code));}
        if(!label)return lp::tr("Unbound");std::string result=label;
        if(action==lp::Attack&&std::find(bindings.begin(),bindings.end(),33)==bindings.end())result+=" / R2";return result;
    }
    const char* name=code>0&&code<SDL_SCANCODE_COUNT?SDL_GetScancodeName(static_cast<SDL_Scancode>(code)):nullptr;return name&&*name?name:lp::tr("Unbound");
}
