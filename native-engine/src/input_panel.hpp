#pragma once
#include "locale.hpp"
#include "desktop_input.hpp"
#include <imgui.h>

struct InputPanel {
    int capture{-1};bool wizard{},controllerCapture{},waitRelease{};int releaseCode{-1};std::string controllerKey{"controller"},capturedKey;
    void cancel(){capture=-1;wizard=waitRelease=false;releaseCode=-1;capturedKey.clear();}
    bool event(const SDL_Event& event,lp::Config& config,SDL_JoystickID selected=0){
        if(capture<0)return false;
        if(event.type==SDL_EVENT_WINDOW_FOCUS_LOST||(controllerCapture&&selected&&event.type==SDL_EVENT_GAMEPAD_REMOVED&&event.gdevice.which==selected)){cancel();return false;}
        if(event.type!=SDL_EVENT_KEY_DOWN&&event.type!=SDL_EVENT_KEY_UP&&event.type!=SDL_EVENT_GAMEPAD_BUTTON_DOWN&&event.type!=SDL_EVENT_GAMEPAD_BUTTON_UP&&event.type!=SDL_EVENT_GAMEPAD_AXIS_MOTION)return false;
        if(controllerCapture){
            bool button=event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN||event.type==SDL_EVENT_GAMEPAD_BUTTON_UP;
            bool axis=event.type==SDL_EVENT_GAMEPAD_AXIS_MOTION;
            if((button||axis)&&(!selected||(button?event.gbutton.which:event.gaxis.which)!=selected))return false;
        }
        if(event.type==SDL_EVENT_KEY_DOWN&&event.key.scancode==SDL_SCANCODE_ESCAPE){cancel();return true;}
        if(waitRelease){
            if((!controllerCapture&&event.type==SDL_EVENT_KEY_UP&&event.key.scancode==releaseCode)||
               (controllerCapture&&event.type==SDL_EVENT_GAMEPAD_BUTTON_UP&&event.gbutton.button==releaseCode)||
               (controllerCapture&&event.type==SDL_EVENT_GAMEPAD_AXIS_MOTION&&event.gaxis.value<8000&&
                releaseCode==(event.gaxis.axis==SDL_GAMEPAD_AXIS_LEFT_TRIGGER?32:event.gaxis.axis==SDL_GAMEPAD_AXIS_RIGHT_TRIGGER?33:-2)))waitRelease=false;
            return true;
        }
        int code=-1;
        if(!controllerCapture&&event.type==SDL_EVENT_KEY_DOWN&&!event.key.repeat)code=event.key.scancode;
        if(controllerCapture&&event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN&&event.gbutton.button!=SDL_GAMEPAD_BUTTON_START)code=event.gbutton.button;
        if(controllerCapture&&event.type==SDL_EVENT_GAMEPAD_AXIS_MOTION&&event.gaxis.value>16000){
            if(event.gaxis.axis==SDL_GAMEPAD_AXIS_LEFT_TRIGGER)code=32;if(event.gaxis.axis==SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)code=33;}
        if(code>=0){const auto& key=capturedKey;
            if(!config.input.contains(key))config.input[key]=controllerCapture?DesktopInput::defaultController():DesktopInput::defaultKeyboard();
            config.input[key][capture]=code;
            if(wizard&&capture<18){++capture;waitRelease=true;releaseCode=code;}else{capture=-1;wizard=false;}
        }
        return true;
    }
    template<class DrawHaptics> void draw(lp::Config& config,const std::string& guid,DrawHaptics drawHaptics){
        if(!ImGui::CollapsingHeader(lp::tr("Input")))return;
        controllerKey=guid.empty()?"controller":"controller-"+guid;
        int device=config.input.value("device",std::string("keyboard"))=="controller"?1:0;
        const char* devices[]{lp::tr("Keyboard"),lp::tr("Controller")};if(ImGui::Combo(lp::tr("Input device"),&device,devices,2)){config.input["device"]=device?"controller":"keyboard";cancel();}
        int scheme=config.input.value("controlScheme",std::string("A"))=="B"?1:0;const char* schemes[]{lp::tr("Type A"),lp::tr("Type B")};
        if(ImGui::Combo(lp::tr("Game control scheme"),&scheme,schemes,2))config.input["controlScheme"]=scheme?"B":"A";
        ImGui::Text(lp::tr("Orientation: %s"),config.orientation.c_str());
        ImGui::TextWrapped(lp::tr("Movement is screen-relative. The native game accepts actions directly; Type A/B changes the phone-key mapping below, not the orientation of your stick."));
        float deadZone=config.input.value("deadZone",.2f);if(ImGui::SliderFloat(lp::tr("Stick dead zone"),&deadZone,0,.8f,"%.2f"))config.input["deadZone"]=deadZone;
        bool vibration=config.input.value("vibration",true);if(ImGui::Checkbox(lp::tr("Vibration"),&vibration))config.input["vibration"]=vibration;
        int strength=config.input.value("vibrationStrength",100);if(ImGui::SliderInt(lp::tr("Vibration strength"),&strength,0,100))config.input["vibrationStrength"]=strength;
        drawHaptics(vibration,strength);
        if(ImGui::Button(lp::tr("Assign controls one by one"))){capture=0;wizard=true;waitRelease=false;controllerCapture=device==1;capturedKey=device?controllerKey:"keyboard";}
        ImGui::SameLine();if(ImGui::Button(lp::tr("Reset selected device"))){config.input.erase(device?controllerKey:"keyboard");cancel();}
        if(capture>=0){ImGui::TextWrapped(lp::tr("%s: %s%s. Escape cancels."),controllerCapture?lp::tr("Press a controller button"):lp::tr("Press a keyboard key"),DesktopInput::actionLabel(capture),waitRelease?lp::tr(" (release previous control first)"):"");
            if(ImGui::Button(lp::tr("Skip / unbind"))){const auto& key=capturedKey;
                if(!config.input.contains(key))config.input[key]=controllerCapture?DesktopInput::defaultController():DesktopInput::defaultKeyboard();config.input[key][capture]=-1;
                if(wizard&&capture<18)++capture;else capture=-1;waitRelease=false;}}
        auto bindings=device?DesktopInput::defaultController():DesktopInput::defaultKeyboard();std::string key=device?controllerKey:"keyboard";
        if(config.input.contains(key)&&config.input[key].is_array())for(size_t i=0;i<std::min(bindings.size(),config.input[key].size());i++)if(config.input[key][i].is_number_integer())bindings[i]=config.input[key][i].get<int>();
        if(ImGui::BeginTable("Action bindings",3,ImGuiTableFlags_Borders|ImGuiTableFlags_ScrollY,ImVec2(0,260))){
            ImGui::TableSetupColumn(lp::tr("Action"));ImGui::TableSetupColumn(lp::tr("Phone key"));ImGui::TableSetupColumn(device?lp::tr("Controller"):lp::tr("Keyboard"));ImGui::TableHeadersRow();
            for(int i=0;i<19;i++){ImGui::PushID(i);ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::TextWrapped(lp::tr("%s"),DesktopInput::actionLabel(i));ImGui::TableNextColumn();ImGui::TextUnformatted(DesktopInput::phoneName(i,scheme==1,config.orientation).c_str());ImGui::TableNextColumn();
                int code=bindings[i];std::string label=lp::tr("Unbound");
                if(device){if(code==32)label="L2 / LT";else if(code==33)label="R2 / RT";else if(code>=0&&code<SDL_GAMEPAD_BUTTON_COUNT){auto name=SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(code));if(name)label=name;}}
                else if(code>0&&code<SDL_SCANCODE_COUNT)label=SDL_GetScancodeName(static_cast<SDL_Scancode>(code));
                if(ImGui::Button(label.c_str(),ImVec2(-1,0))){capture=i;wizard=waitRelease=false;controllerCapture=device==1;capturedKey=key;}
                bool conflict=false;for(int other=0;other<19;other++)if(other!=i&&code>=0&&bindings[other]==code)conflict=true;
                if(conflict)ImGui::TextColored(ImVec4(1,.6f,0,1),"%s",lp::tr("Shared binding"));ImGui::PopID();}ImGui::EndTable();
        }
        ImGui::TextWrapped(lp::tr("Default controller: R2 Attack; Cross Interact / Confirm; Circle Back; Options Pause; L2 Change Mode; L1 Anchor; R1 Grenade; Triangle Quick Turn; Square Reload. Camera: right stick."));
        if(ImGui::TreeNode(lp::tr("All phone number keys"))){for(char phone:std::string("0123456789#*")){
            auto action=DesktopInput::phoneAction(phone,scheme==1,config.orientation);int index=0;while(index<19&&action!=(1u<<index))++index;
            ImGui::Text(lp::tr("%c: %s"),phone,index<19?DesktopInput::actionLabel(index):lp::tr("Unused by this control scheme"));}ImGui::TreePop();}
        if(ImGui::Button(lp::tr("Save input settings")))saveRequested=true;
    }
    bool saveRequested{};
};
