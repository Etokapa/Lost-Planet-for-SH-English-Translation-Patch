#include "local_seats.hpp"
#include <iostream>

static void require(bool condition,const char* error){if(!condition)throw std::runtime_error(error);}
static SDL_JoystickID pad(int& rumble){
    SDL_VirtualJoystickDesc desc{};SDL_INIT_INTERFACE(&desc);
    desc.type=SDL_JOYSTICK_TYPE_GAMEPAD;desc.name="Identical split test controllers";
    desc.naxes=SDL_GAMEPAD_AXIS_COUNT;desc.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;
    desc.axis_mask=(1u<<SDL_GAMEPAD_AXIS_COUNT)-1;desc.button_mask=(1u<<SDL_GAMEPAD_BUTTON_COUNT)-1;
    desc.userdata=&rumble;desc.Rumble=[](void* counter,Uint16 low,Uint16 high)->bool{
        if(low||high)++*static_cast<int*>(counter);return true;
    };
    return SDL_AttachVirtualJoystick(&desc);
}
int main(){try{
    for(bool portrait:{false,true})for(const auto& layout:{"auto","side-by-side","top-and-bottom"}){
        int w=portrait?481:855,h=portrait?855:481;
        const auto pair=lp::splitViews(w,h,portrait,layout);
        for(auto view:pair)require(view.width>0&&view.height>0&&view.x>=0&&view.y>=0&&view.x+view.width<=w&&view.y+view.height<=h,"Split viewport outside window");
        require(pair[0].width==pair[1].width&&pair[0].height==pair[1].height,"Unequal offscreen target dimensions");
        require(pair[0].x+pair[0].width<=pair[1].x||pair[1].y+pair[1].height<=pair[0].y,"Split viewports overlap");
        const auto full=lp::splitViews(w,h,portrait,layout,true);
        require(full[0].width*full[0].height+full[1].width*full[1].height==w*h,"Fill left unused output pixels");
        require(full[0].x+full[0].width==full[1].x||full[1].y+full[1].height==full[0].y,"Fill panes do not meet at the divider");
    }
    require(SDL_Init(SDL_INIT_GAMEPAD),"Could not initialize SDL gamepads");
    int r1=0,r2=0;auto one=pad(r1),two=pad(r2);
    require(one&&two&&one!=two&&lp::padGuid(one)==lp::padGuid(two),"Identical controller fixture unavailable");
    {
        lp::LocalSeats local;local.mode=lp::LocalSeats::Mode::Coop;
        auto button=[&](SDL_JoystickID id,bool down){SDL_Event e{};e.type=down?SDL_EVENT_GAMEPAD_BUTTON_DOWN:SDL_EVENT_GAMEPAD_BUTTON_UP;
            e.gbutton.which=id;e.gbutton.button=SDL_GAMEPAD_BUTTON_SOUTH;local.event(e);};
        auto key=[&](bool down){SDL_Event e{};e.type=down?SDL_EVENT_KEY_DOWN:SDL_EVENT_KEY_UP;e.key.scancode=SDL_SCANCODE_SPACE;local.event(e);};
        for(int keyboard:{0,1}){
            local.keyboard(keyboard);require(local.controller(1-keyboard,one)&&local.ready(),"Keyboard/controller seating failed");
            for(auto& seat:local.seats)seat.configure("landscape-left");
            key(true);key(false);
            require((local.seats[keyboard].input.consume().pressed&lp::Attack)&&!local.seats[1-keyboard].input.consume().pressed,"Keyboard rapid tap crossed seats");
            button(one,true);button(one,false);
            require(local.seats[1-keyboard].input.consume().pressed==(lp::Pickup|lp::Confirm)&&!local.seats[keyboard].input.consume().pressed,"Controller rapid tap crossed seats");
        }
        require(local.controller(0,one)&&!local.controller(1,one)&&local.controller(1,two),"Same device duplicated or second identical pad rejected");
        for(auto& seat:local.seats)seat.configure("portrait");
        button(two,true);
        require(!local.seats[0].input.consume().pressed&&local.seats[1].input.consume().pressed==(lp::Pickup|lp::Confirm),"Two identical controllers share input");
        auto& guest=local.seats[1];
        require(guest.haptics.play(guest.pad,HapticPulse::shot(),true,100,SDL_GetTicks())==GamepadHaptics::Result::Sent&&r1==0&&r2>0,"Vibration crossed controllers");
        SDL_Event removed{};removed.type=SDL_EVENT_GAMEPAD_REMOVED;removed.gdevice.which=two;local.event(removed);
        require(!local.ready()&&!guest.input.consume().held,"Disconnect left player controls active");
        SDL_Event added{};added.type=SDL_EVENT_GAMEPAD_ADDED;added.gdevice.which=two;local.event(added);
        require(!local.ready(),"Ambiguous identical device was automatically reassigned");
        local.claim=1;button(two,true);require(local.ready()&&guest.id==two&&!guest.input.consume().pressed,"Reclaim failed or leaked claim press into gameplay");
        button(one,true);SDL_Event blur{};blur.type=SDL_EVENT_WINDOW_FOCUS_LOST;local.event(blur);
        require(!local.seats[0].input.consume().held&&!guest.input.consume().held,"Focus loss left held controls active");
    }
    SDL_DetachVirtualJoystick(two);SDL_DetachVirtualJoystick(one);SDL_Quit();
    std::cout<<"Both keyboard positions, two identical controller IDs, tap routing, per-device rumble, reconnect and viewport geometry passed\n";return 0;
}catch(const std::exception& failure){std::cerr<<failure.what()<<'\n';SDL_Quit();return 1;}}
