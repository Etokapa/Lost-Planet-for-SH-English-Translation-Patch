#pragma once
#include "desktop_input.hpp"
#include "gamepad_haptics.hpp"

namespace lp {
inline std::array<Rect,2> splitViews(int w,int h,bool portrait,const std::string& layout,bool fill=false){
    auto candidate=[&](bool columns){
        if(fill){
            // Cover every output pixel, using real camera aspect ratios.
            // Split the odd pixel into one pane instead of leaving a gap.
            if(columns)return std::array{Rect{0,0,w/2,h},Rect{w/2,0,w-w/2,h}};
            return std::array{Rect{0,h/2,w,h-h/2},Rect{0,0,w,h/2}};
        }
        const int side=std::max(1,((columns?w:h)-2)/2);
        auto first=letterbox(columns?side:w,columns?h:side,portrait),second=first;
        if(columns)second.x+=w-side;else first.y+=h-side;
        return std::array{first,second};
    };
    if(layout=="side-by-side")return candidate(true);
    if(layout=="top-and-bottom")return candidate(false);
    if(fill)return candidate(h>w);
    const double aspect=portrait?240./427.:427./240.;
    const double columnWidth=std::min((w-2)/2.,h*aspect),rowWidth=std::min(double(w),(h-2)/2.*aspect);
    return candidate(columnWidth>rowWidth+1e-6||(std::abs(columnWidth-rowWidth)<1e-6&&h>w));
}
inline std::string padGuid(SDL_JoystickID id){
    char name[33]{};SDL_GUIDToString(SDL_GetGamepadGUIDForID(id),name,sizeof(name));return name;
}
class LocalSeats {
public:
    enum class Mode{None,Coop,Duel};
    struct Seat {
        Config settings;
        DesktopInput input;
        GamepadHaptics haptics;
        SDL_Gamepad* pad{};
        SDL_JoystickID id{};
        std::string guid;
        bool keyboard{},assigned{};
        bool connected()const{return assigned&&(keyboard||(pad&&SDL_GamepadConnected(pad)));}
        std::string label()const{
            if(!assigned)return tr("Unassigned");
            if(keyboard)return tr("Keyboard");
            if(!connected())return tr("Controller disconnected");
            auto name=SDL_GetGamepadName(pad);
            return std::string(name?name:tr("Controller"))+" #"+std::to_string(id);
        }
        void release(){haptics.stop(pad);if(pad)SDL_CloseGamepad(pad);pad=nullptr;id=0;input.clear();}
        void configure(const std::string& orientation){
            auto mapping=DesktopInput::forController(settings.input,guid,orientation);
            mapping["device"]=keyboard?"keyboard":"controller";input.configure(mapping);
        }
        bool typeB()const{return settings.input.value("controlScheme",std::string("A"))=="B";}
        std::array<double,4> axes()const{
            if(!connected()||keyboard)return {};
            auto axis=[&](SDL_GamepadAxis which){
                double v=SDL_GetGamepadAxis(pad,which)/32767.0,d=std::clamp(settings.input.value("deadZone",.2),0.,.8);
                return std::copysign(std::clamp((std::abs(v)-d)/(1-d),0.,1.),v);
            };
            return {-axis(SDL_GAMEPAD_AXIS_LEFTY),axis(SDL_GAMEPAD_AXIS_LEFTX),axis(SDL_GAMEPAD_AXIS_RIGHTX),-axis(SDL_GAMEPAD_AXIS_RIGHTY)};
        }
    };
    std::array<Seat,2> seats;
    Mode mode{Mode::None};
    bool friendlyFire{};
    int claim{-1};
    LocalSeats()=default;
    LocalSeats(const LocalSeats&)=delete;
    ~LocalSeats(){leave();}
    bool engaged()const{return mode!=Mode::None;}
    bool ready()const{return seats[0].connected()&&seats[1].connected();}
    void clear(){for(auto& s:seats){s.input.clear();s.haptics.stop(s.pad);}}
    void leave(){mode=Mode::None;for(auto& s:seats){s.release();s.assigned=s.keyboard=false;s.guid.clear();}claim=-1;}
    void initialize(Config first,Config second){
        leave();seats[0].settings=std::move(first);seats[1].settings=std::move(second);
        keyboard(seats[1].settings.input.value("device",std::string{})=="keyboard"&&
                 seats[0].settings.input.value("device",std::string{})=="controller"?1:0);
        int count=0;auto ids=SDL_GetGamepads(&count);
        if(count==1)controller(seats[0].keyboard?1:0,ids[0]);SDL_free(ids);
    }
    void keyboard(int i){
        auto& s=seats[i];auto& other=seats[1-i];
        if(other.keyboard){other.release();other.assigned=other.keyboard=false;}
        s.release();s.assigned=s.keyboard=true;s.guid.clear();claim=-1;
    }
    bool controller(int i,SDL_JoystickID id){
        if(!id||seats[1-i].id==id)return false;
        auto* pad=SDL_OpenGamepad(id);if(!pad)return false;
        auto& s=seats[i];s.release();s.pad=pad;s.id=id;s.guid=padGuid(id);
        s.assigned=true;s.keyboard=false;claim=-1;return true;
    }
    bool event(const SDL_Event& e){
        switch(e.type){
        case SDL_EVENT_WINDOW_FOCUS_LOST:for(auto& s:seats){s.input.focus(false);s.haptics.stop(s.pad);}break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:for(auto& s:seats)s.input.focus(true);break;
        case SDL_EVENT_GAMEPAD_REMOVED:for(auto& s:seats)if(s.id==e.gdevice.which)s.release();break;
        case SDL_EVENT_GAMEPAD_ADDED:{
            const auto id=e.gdevice.which;const auto guid=padGuid(id);
            int missing=-1,count=0,devices=0,total=0;
            for(int i=0;i<2;i++)if(seats[i].assigned&&!seats[i].keyboard&&!seats[i].connected()&&seats[i].guid==guid){missing=i;++count;}
            auto ids=SDL_GetGamepads(&total);for(int i=0;i<total;i++)devices+=padGuid(ids[i])==guid;SDL_free(ids);
            if(!guid.empty()&&count==1&&devices==1&&claim<0)controller(missing,id);
            break;}
        case SDL_EVENT_KEY_DOWN:case SDL_EVENT_KEY_UP:
            if(!e.key.repeat)for(auto& s:seats)if(s.keyboard)s.input.key(e.key.scancode,e.type==SDL_EVENT_KEY_DOWN);return true;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:case SDL_EVENT_GAMEPAD_BUTTON_UP:
            if(claim>=0&&e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN){controller(claim,e.gbutton.which);return true;}
            for(auto& s:seats)if(s.id==e.gbutton.which)s.input.button(static_cast<SDL_GamepadButton>(e.gbutton.button),e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN);
            return true;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            if(e.gaxis.axis==SDL_GAMEPAD_AXIS_LEFT_TRIGGER||e.gaxis.axis==SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)
                for(auto& s:seats)if(s.id==e.gaxis.which)s.input.trigger(e.gaxis.value,e.gaxis.axis==SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
            return true;
        }
        return false;
    }
    static CampaignInput command(ButtonFrame frame,const std::array<double,4>& axes){
        auto held=frame.held|frame.pressed;
        auto motion=[&](int plus,int minus,double analog){return std::clamp(double(bool(held&plus))-double(bool(held&minus))+analog,-1.,1.);};
        return {motion(4,8,axes[0]),motion(2,1,axes[1]),motion(32,16,axes[2]),held,frame.pressed,axes[3]};
    }
};
}
