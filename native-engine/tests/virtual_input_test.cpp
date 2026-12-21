#include "input_panel.hpp"
#include "controller_selection.hpp"
#include "menu_navigation.hpp"
#include "gamepad_haptics.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(std::string(message)+": "+SDL_GetError());}
struct Pad {
    SDL_JoystickID id{};SDL_Gamepad* gamepad{};
    unsigned calls{};Uint16 low{},high{};bool acceptRumble=true;
    explicit Pad(Uint16 product,bool canRumble=true){SDL_VirtualJoystickDesc desc;SDL_INIT_INTERFACE(&desc);desc.type=SDL_JOYSTICK_TYPE_GAMEPAD;desc.vendor_id=0x1209;desc.product_id=product;desc.name="Lost Planet isolated acceptance pad";
        desc.naxes=SDL_GAMEPAD_AXIS_COUNT;desc.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;desc.axis_mask=(1u<<SDL_GAMEPAD_AXIS_COUNT)-1;desc.button_mask=(1u<<SDL_GAMEPAD_BUTTON_COUNT)-1;desc.userdata=this;
        if(canRumble)desc.Rumble=[](void* owner,Uint16 low,Uint16 high){auto pad=static_cast<Pad*>(owner);++pad->calls;pad->low=low;pad->high=high;return pad->acceptRumble;};
        id=SDL_AttachVirtualJoystick(&desc);check(id!=0&&SDL_IsGamepad(id),"Virtual gamepad attachment/mapping failed");gamepad=SDL_OpenGamepad(id);check(gamepad!=nullptr,"Virtual gamepad open failed");
        for(auto axis:{SDL_GAMEPAD_AXIS_LEFT_TRIGGER,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER})check(SDL_SetJoystickVirtualAxis(joystick(),axis,SDL_JOYSTICK_AXIS_MIN),"Trigger initialization failed");}
    SDL_Joystick* joystick()const{return SDL_GetGamepadJoystick(gamepad);}
    std::string guid()const{char text[33]{};SDL_GUIDToString(SDL_GetJoystickGUID(joystick()),text,sizeof(text));return text;}
    void button(SDL_GamepadButton button,bool down){check(SDL_SetJoystickVirtualButton(joystick(),button,down),"Virtual button transition failed");}
    void detach(){if(id){check(SDL_DetachVirtualJoystick(id),"Virtual gamepad detach failed");id=0;}}
    ~Pad(){if(gamepad)SDL_CloseGamepad(gamepad);if(id)SDL_DetachVirtualJoystick(id);}
};
int main(){try{
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");check(SDL_Init(SDL_INIT_GAMEPAD),"SDL gamepad initialization failed");
    {
        Pad selected(1),other(2);auto id=selected.id;lp::Config config;config.input={{"device","controller"}};DesktopInput input;InputPanel panel;
        config.input["preferredController"]=selected.guid();check(lp::preferredGamepad(config.input,other.id)==selected.id,"Configured controller was ignored at startup");
        input.configure(DesktopInput::forController(config.input,selected.guid()));
        auto pump=[&](){SDL_UpdateJoysticks();SDL_PumpEvents();SDL_Event event;while(SDL_PollEvent(&event)){
            if(event.type==SDL_EVENT_WINDOW_FOCUS_LOST)input.focus(false);
            if(event.type==SDL_EVENT_WINDOW_FOCUS_GAINED)input.focus(true);
            if(event.type==SDL_EVENT_GAMEPAD_REMOVED&&event.gdevice.which==id)input.clear();
            if(panel.event(event,config,id)){input.clear();continue;}
            if((event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN||event.type==SDL_EVENT_GAMEPAD_BUTTON_UP)&&event.gbutton.which==id)input.button(static_cast<SDL_GamepadButton>(event.gbutton.button),event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN);
            if(event.type==SDL_EVENT_GAMEPAD_AXIS_MOTION&&event.gaxis.which==id){if(event.gaxis.axis==SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)input.trigger(event.gaxis.value,1);if(event.gaxis.axis==SDL_GAMEPAD_AXIS_LEFT_TRIGGER)input.trigger(event.gaxis.value,0);}
        }};
        pump();input.clear();selected.button(SDL_GAMEPAD_BUTTON_BACK,true);pump();selected.button(SDL_GAMEPAD_BUTTON_BACK,false);pump();
        check(input.consume().pressed==0,"SDL Create unexpectedly sent a game action");
        selected.button(SDL_GAMEPAD_BUTTON_START,true);pump();selected.button(SDL_GAMEPAD_BUTTON_START,false);pump();
        auto options=input.consume();check(options.pressed==lp::Pause&&input.consume().held==0,"SDL Options did not send a standalone Pause tap");
        other.button(SDL_GAMEPAD_BUTTON_SOUTH,true);pump();check(input.consume().held==0,"Unselected SDL gamepad drove input");
        check(SDL_SetJoystickVirtualAxis(selected.joystick(),SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,SDL_JOYSTICK_AXIS_MAX),"R2 transition failed");pump();check(input.consume().pressed&lp::Attack,"Real SDL R2 axis failed Attack");
        check(SDL_SetJoystickVirtualAxis(selected.joystick(),SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,SDL_JOYSTICK_AXIS_MIN),"R2 release failed");pump();input.consume();
        panel.capture=7;panel.controllerCapture=true;panel.capturedKey="controller-"+selected.guid();
        other.button(SDL_GAMEPAD_BUTTON_NORTH,true);pump();check(panel.capture==7,"Unselected SDL pad captured another profile's binding");
        selected.button(SDL_GAMEPAD_BUTTON_NORTH,true);pump();check(panel.capture<0&&config.input["controller-"+selected.guid()][7]==SDL_GAMEPAD_BUTTON_NORTH,"Actual SDL button was not captured");
        selected.button(SDL_GAMEPAD_BUTTON_NORTH,false);pump();input.configure(DesktopInput::forController(config.input,selected.guid()));
        selected.button(SDL_GAMEPAD_BUTTON_NORTH,true);pump();selected.button(SDL_GAMEPAD_BUTTON_NORTH,false);pump();check(input.consume().pressed&lp::Reload,"Captured SDL button did not drive remapped gameplay action");
        selected.button(SDL_GAMEPAD_BUTTON_DPAD_UP,true);pump();input.consume();SDL_Event focus{};focus.type=SDL_EVENT_WINDOW_FOCUS_LOST;check(SDL_PushEvent(&focus),"Focus event enqueue failed");pump();check(input.consume().held==0,"SDL focus loss kept movement held");
        selected.button(SDL_GAMEPAD_BUTTON_SOUTH,true);pump();check(input.consume().held==0,"Background SDL controller press reactivated input after focus loss");
        focus.type=SDL_EVENT_WINDOW_FOCUS_GAINED;check(SDL_PushEvent(&focus),"Focus regain enqueue failed");pump();check(input.consume().held==0,"Focus regain replayed a background button");
        selected.button(SDL_GAMEPAD_BUTTON_SOUTH,false);pump();selected.button(SDL_GAMEPAD_BUTTON_SOUTH,true);pump();check(input.consume().pressed==(lp::Pickup|lp::Confirm),"Cross did not recover after focus regained");
        selected.button(SDL_GAMEPAD_BUTTON_SOUTH,false);selected.button(SDL_GAMEPAD_BUTTON_DPAD_UP,false);pump();input.clear();
        {lp::ResultNavigation result;result.sync(lp::CampaignPhase::Success,1);
            // Use the same mapped SDL transitions as live gameplay, not direct
            // phone-key injection or an ImGui navigation backend.
            selected.button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT,true);pump();selected.button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT,false);pump();
            result.pending=input.consume().pressed;result.take(true,true);check(result.row==1,"Mapped SDL pad did not focus result Retry");
            selected.button(SDL_GAMEPAD_BUTTON_SOUTH,true);pump();selected.button(SDL_GAMEPAD_BUTTON_SOUTH,false);pump();
            result.pending=input.consume().pressed;check(result.take(true,true)==lp::ResultAction::Retry,"Mapped SDL Cross did not confirm Retry");
            selected.button(SDL_GAMEPAD_BUTTON_EAST,true);pump();selected.button(SDL_GAMEPAD_BUTTON_EAST,false);pump();
            result.pending=input.consume().pressed;check(result.take(true,true)==lp::ResultAction::Retry,"Mapped SDL Circle did not invoke result retry");}
        GamepadHaptics haptics;using Result=GamepadHaptics::Result;auto sample=HapticPulse::sample();
        check(haptics.play(nullptr,sample,true,100,1,true)==Result::NoController,"Missing controller was reported as vibrating");
        {Pad unsupported(3,false);check(haptics.play(unsupported.gamepad,sample,true,100,1,true)==Result::Unsupported,"No-rumble controller was reported as vibrating");}
        check(haptics.play(selected.gamepad,sample,false,100,1,true)==Result::Disabled&&
            haptics.play(selected.gamepad,sample,true,0,1,true)==Result::ZeroStrength,"Test pulse ignored vibration settings");
        check(haptics.play(selected.gamepad,HapticPulse::hit(24),true,50,1)==Result::Sent&&selected.calls>0&&selected.low==20000&&selected.high==11500,"Light damage did not reach selected SDL device at 50%");
        check(haptics.play(selected.gamepad,HapticPulse::shot(),true,50,10)==Result::Suppressed&&
            haptics.play(selected.gamepad,HapticPulse::hit(28),true,50,15)==Result::Sent&&selected.low==28000&&selected.high==21000&&other.calls==0,"Damage priority or selected-device isolation failed");
        haptics.refresh(selected.gamepad,false,50,true,16);
        check(selected.low==0&&selected.high==0,"Disabling vibration did not stop an active pulse");
        selected.acceptRumble=false;
        check(haptics.play(selected.gamepad,sample,true,25,20,true)==Result::Failed,"Backend refusal was falsely reported as success");
        selected.acceptRumble=true;
        check(haptics.play(selected.gamepad,sample,true,75,21,true)==Result::Sent&&selected.low==49151&&selected.high==49151,"Test pulse ignored strength or selected device");
        haptics.stop(selected.gamepad);check(selected.low==0&&selected.high==0,"Explicit focus/device stop did not stop vibration");
        check(haptics.play(selected.gamepad,HapticPulse::hit(34),true,100,22)==Result::Sent&&
            haptics.play(selected.gamepad,HapticPulse::hit(24),true,100,1300)==Result::Suppressed,"Death pulse was interrupted by lower-priority damage");
        panel.capture=2;panel.controllerCapture=true;panel.wizard=panel.waitRelease=true;selected.detach();pump();
        check(panel.capture<0&&!panel.waitRelease&&input.consume().held==0,"Actual SDL disconnect left capture or movement stuck");
        haptics.refresh(selected.gamepad,true,100,true,1301);
        check(haptics.play(selected.gamepad,sample,true,100,22,true)==Result::NoController,"Disconnected controller reported vibration success");
        Pad replacement(1);check(replacement.id!=id&&replacement.guid()==selected.guid(),"Reconnected virtual device changed persistent GUID");
        check(replacement.calls==0&&haptics.play(replacement.gamepad,HapticPulse::shot(),true,100,1302)==Result::Sent,"Disconnected pulse leaked into the replacement controller");
        haptics.stop(replacement.gamepad);
        input.configure(DesktopInput::forController(config.input,replacement.guid()));check(config.input.contains("controller-"+replacement.guid()),"Reconnection lost per-device profile");
    }
    SDL_Quit();std::cout<<"Real SDL virtual-device Select/R2/remapping, selected-device isolation, focus/disconnect/reconnect and rumble callbacks passed; NOT physical Bluetooth/USB acceptance\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';SDL_Quit();return 1;}}
