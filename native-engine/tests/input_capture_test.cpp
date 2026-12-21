#include "input_panel.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){try{
    InputPanel panel;lp::Config config;panel.capture=0;panel.wizard=true;panel.capturedKey="keyboard";
    SDL_Event event{};event.type=SDL_EVENT_GAMEPAD_REMOVED;check(!panel.event(event,config),"Wizard swallowed controller disconnect");event.type=SDL_EVENT_KEY_DOWN;event.key.scancode=SDL_SCANCODE_J;
    check(panel.event(event,config)&&config.input["keyboard"][0]==SDL_SCANCODE_J&&panel.capture==1&&panel.waitRelease,"Wizard first capture failed");
    panel.event(event,config);check(panel.capture==1,"Held key assigned multiple actions");
    event.type=SDL_EVENT_KEY_UP;panel.event(event,config);check(!panel.waitRelease,"Release did not unlock next capture");
    event.type=SDL_EVENT_KEY_DOWN;event.key.scancode=SDL_SCANCODE_L;panel.event(event,config);
    check(panel.capture==2&&config.input["keyboard"][1]==SDL_SCANCODE_L,"Wizard second capture failed");
    event.key.scancode=SDL_SCANCODE_ESCAPE;panel.event(event,config);check(panel.capture<0,"Escape did not cancel wizard");
    panel.capture=6;panel.controllerCapture=true;panel.capturedKey="controller-test";panel.waitRelease=false;
    event.type=SDL_EVENT_GAMEPAD_AXIS_MOTION;event.gaxis.which=7;event.gaxis.axis=SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;event.gaxis.value=20000;
    check(!panel.event(event,config,8)&&panel.capture==6,"Another controller changed the selected controller's mapping");
    panel.event(event,config,7);
    check(config.input["controller-test"][6]==33&&panel.capture<0,"Trigger capture failed");
    panel.capture=3;panel.wizard=panel.waitRelease=true;event.type=SDL_EVENT_GAMEPAD_REMOVED;event.gdevice.which=8;
    check(!panel.event(event,config,7)&&panel.capture==3,"Unrelated controller removal cancelled capture");
    event.gdevice.which=7;check(!panel.event(event,config,7)&&panel.capture<0&&!panel.waitRelease&&!panel.wizard,"Selected controller removal left capture stuck");
    panel.capture=2;panel.wizard=panel.waitRelease=true;event.type=SDL_EVENT_WINDOW_FOCUS_LOST;
    check(!panel.event(event,config,7)&&panel.capture<0&&!panel.waitRelease&&!panel.wizard,"Focus loss retained a partial capture");
    panel.cancel();panel.capture=0;panel.wizard=true;panel.controllerCapture=false;panel.capturedKey="keyboard";
    for(int action=0;action<19;action++){
        event={};event.type=SDL_EVENT_KEY_DOWN;event.key.scancode=static_cast<SDL_Scancode>(SDL_SCANCODE_A+action);
        panel.event(event,config);check(config.input["keyboard"][action]==SDL_SCANCODE_A+action,"Full keyboard wizard assigned the wrong action");
        if(action<18){panel.event(event,config);check(panel.capture==action+1,"Held wizard key skipped an action");event.type=SDL_EVENT_KEY_UP;panel.event(event,config);}
    }
    check(panel.capture<0&&!panel.wizard,"Full keyboard wizard did not finish");
    panel.capture=0;panel.wizard=true;panel.controllerCapture=true;panel.capturedKey="controller-full";
    for(int action=0;action<19;action++){
        event={};event.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;event.gbutton.which=7;event.gbutton.button=static_cast<Uint8>(action%SDL_GAMEPAD_BUTTON_COUNT);
        panel.event(event,config,7);check(config.input["controller-full"][action]==action%SDL_GAMEPAD_BUTTON_COUNT,"Full controller wizard assigned the wrong action");
        if(action<18){event.type=SDL_EVENT_GAMEPAD_BUTTON_UP;panel.event(event,config,7);}
    }
    check(panel.capture<0&&!panel.wizard,"Full controller wizard did not finish");
    std::cout<<"Capture release gating, focus/disconnect cancellation, selected-device isolation and trigger binding passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
