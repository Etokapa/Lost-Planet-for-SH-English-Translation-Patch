#pragma once
#include <SDL3/SDL.h>
#include <imgui.h>
#include <stdexcept>

// Isolated SDL/ImGui fixture input; never moves the desktop pointer.
struct FixtureClick {
    int stage{};ImVec2 position{};
    void reset(){stage=0;}
    void feed()const{if(stage)ImGui::GetIO().AddMousePosEvent(position.x,position.y);}
    void queue(SDL_Window* window,int frame){
        if(stage>=3||frame<10||frame%5)return;
        if(!ImGui::IsItemVisible()){ImGui::SetScrollHereY(.5f);return;}
        auto low=ImGui::GetItemRectMin(),high=ImGui::GetItemRectMax();position={(low.x+high.x)*.5f,(low.y+high.y)*.5f};SDL_Event event{};
        if(stage==0){event.type=SDL_EVENT_MOUSE_MOTION;event.motion.windowID=SDL_GetWindowID(window);event.motion.x=position.x;event.motion.y=position.y;}
        else{event.type=stage==1?SDL_EVENT_MOUSE_BUTTON_DOWN:SDL_EVENT_MOUSE_BUTTON_UP;event.button.windowID=SDL_GetWindowID(window);event.button.button=SDL_BUTTON_LEFT;event.button.down=stage==1;event.button.x=position.x;event.button.y=position.y;}
        if(!SDL_PushEvent(&event))throw std::runtime_error("Cannot queue isolated widget click");++stage;
    }
};
