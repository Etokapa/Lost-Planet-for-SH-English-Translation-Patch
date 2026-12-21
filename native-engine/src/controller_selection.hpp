#pragma once
#include "core.hpp"
#include <SDL3/SDL.h>
namespace lp {
inline SDL_JoystickID preferredGamepad(const Json& settings,SDL_JoystickID current=0){
    int count=0;auto ids=SDL_GetGamepads(&count);SDL_JoystickID selected=0,preferred=0;
    auto wanted=settings.value("preferredController",std::string{});
    for(int index=0;index<count;index++){
        if(!selected||ids[index]==current)selected=ids[index];
        char guid[33]{};SDL_GUIDToString(SDL_GetJoystickGUIDForID(ids[index]),guid,sizeof(guid));
        if(!wanted.empty()&&wanted==guid&&!preferred)preferred=ids[index];
    }
    SDL_free(ids);return preferred?preferred:selected;
}
}
