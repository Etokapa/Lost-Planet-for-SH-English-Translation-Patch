#include "desktop_input.hpp"
#include "input_labels.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){try{
    check(DesktopInput::menuKey(SDL_SCANCODE_LEFT)==1&&DesktopInput::menuKey(SDL_SCANCODE_RIGHT)==2&&
        DesktopInput::menuKey(SDL_SCANCODE_UP)==4&&DesktopInput::menuKey(SDL_SCANCODE_DOWN)==8&&
        DesktopInput::menuKey(SDL_SCANCODE_RETURN)==lp::Confirm&&DesktopInput::menuKey(SDL_SCANCODE_KP_ENTER)==lp::Confirm&&
        DesktopInput::menuKey(SDL_SCANCODE_ESCAPE)==lp::Back&&DesktopInput::menuKey(SDL_SCANCODE_SPACE)==0,
        "Menu recovery keys must be independent of gameplay device/remapping and leave other keys untouched");
    DesktopInput input;input.key(SDL_SCANCODE_SPACE,true);input.key(SDL_SCANCODE_SPACE,false);
    check(input.consume().pressed&lp::Attack,"Short attack tap lost");check(!(input.consume().held&lp::Attack),"Attack tap stuck");
    input.button(SDL_GAMEPAD_BUTTON_WEST,true);input.button(SDL_GAMEPAD_BUTTON_WEST,false);
    check(input.consume().pressed&lp::Reload,"Short controller reload tap lost");
    input.clear();input.button(SDL_GAMEPAD_BUTTON_SOUTH,true);
    check(input.consume().pressed==(lp::Pickup|lp::Confirm),"Cross did not interact and confirm without firing");
    input.trigger(30000);
    check(input.consume().pressed==lp::Attack,"Cross interfered with the R2 attack press");
    input.button(SDL_GAMEPAD_BUTTON_SOUTH,false);check(input.consume().held&lp::Attack,"Cross release cleared held R2");
    input.trigger(0);check(!(input.consume().held&lp::Attack),"R2 release stuck");
    input.key(SDL_SCANCODE_W,true);input.key(SDL_SCANCODE_UP,true);input.consume();input.key(SDL_SCANCODE_UP,false);
    auto frame=input.consume();check((frame.held&4)&&!(frame.pressed&4),"Movement alias generated a phantom press");
    input.clear();check(input.consume().held==0,"Focus loss retained held input");
    input.focus(false);input.key(SDL_SCANCODE_W,true);input.button(SDL_GAMEPAD_BUTTON_SOUTH,true);input.trigger(30000);
    check(input.consume().held==0&&input.consume().pressed==0,"Background transitions reactivated cleared controls");
    input.focus(true);check(input.consume().held==0,"Focus regain replayed background inputs");
    input.key(SDL_SCANCODE_W,true);input.key(SDL_SCANCODE_SPACE,true);auto simultaneous=input.consume();
    check((simultaneous.held&(4|lp::Attack))==(4|lp::Attack),"Simultaneous movement and attack were lost");input.clear();
    lp::Json settings={{"device","keyboard"},{"controlScheme","A"}};input.configure(settings);
    input.button(SDL_GAMEPAD_BUTTON_SOUTH,true);check(input.consume().held==0,"Unselected controller drove gameplay");
    input.key(SDL_SCANCODE_0,true);check(input.consume().pressed&lp::Attack,"Type A phone 0 attack missing");
    input.key(SDL_SCANCODE_0,false);input.key(SDL_SCANCODE_LSHIFT,true);input.key(SDL_SCANCODE_3,true);
    check(input.consume().pressed&lp::MoveCamera,"Shift-3 phone # missing");
    settings["controlScheme"]="B";input.configure(settings);input.key(SDL_SCANCODE_0,true);
    check((input.consume().pressed&lp::ToggleAim)!=0,"Type B phone 0 aim mapping missing");
    settings["device"]="controller";input.configure(settings);input.key(SDL_SCANCODE_SPACE,true);check(input.consume().held==0,"Unselected keyboard drove gameplay");
    input.trigger(30000,0);check(input.consume().pressed&lp::ChangeMode,"Default L2 mode mapping missing");
    input.trigger(0,0);input.trigger(30000,1);check(input.consume().pressed&lp::Attack,"Default R2 alias missing");
    input.button(SDL_GAMEPAD_BUTTON_EAST,true);check(input.consume().pressed==lp::Back,"Circle did not go back independently of pause");
    input.button(SDL_GAMEPAD_BUTTON_BACK,true);check(input.consume().pressed==0,"Create still sends a menu action");
    input.button(SDL_GAMEPAD_BUTTON_START,true);check(input.consume().pressed==lp::Pause,"Options did not pause independently of confirm");
    auto legacy=DesktopInput::defaultController();legacy[6]=SDL_GAMEPAD_BUTTON_SOUTH;legacy[8]=SDL_GAMEPAD_BUTTON_EAST;
    legacy[10]=SDL_GAMEPAD_BUTTON_START;legacy[15]=SDL_GAMEPAD_BUTTON_BACK;legacy[7]=SDL_GAMEPAD_BUTTON_NORTH;
    lp::Json saved={{"controller-testguid",legacy}};DesktopInput::migrateBindings(saved);
    auto expected=DesktopInput::defaultController();expected[7]=legacy[7];
    check(saved["controller-testguid"]==lp::Json(expected),"Legacy migration changed an unrelated remap or kept old defaults");
    auto custom=DesktopInput::defaultController();custom[7]=SDL_GAMEPAD_BUTTON_NORTH;settings["controller-testguid"]=custom;
    input.configure(DesktopInput::forController(settings,"testguid"));input.button(SDL_GAMEPAD_BUTTON_NORTH,true);
    check(input.consume().pressed&lp::Reload,"Per-controller mapping not selected");
    check(!DesktopInput::forController(settings,"anotherguid").contains("controller"),"Controller mapping leaked across devices");
    lp::Config config;config.input=settings;
    check(actionBindingLabel(config,"testguid",lp::Reload)=="Triangle / Y","HUD prompt ignored per-controller remapping");
    config.input["device"]="keyboard";auto keyboard=DesktopInput::defaultKeyboard();keyboard[8]=SDL_SCANCODE_Z;config.input["keyboard"]=keyboard;
    check(actionBindingLabel(config,"testguid",lp::Pickup)=="Z","HUD prompt ignored keyboard remapping");
    for(const std::string orientation:{"portrait","landscape-left","landscape-right"}){
        lp::Json settings{{"device","keyboard"},{"controlScheme","A"}};input.configure(DesktopInput::forController(settings,"",orientation));
        input.key(SDL_SCANCODE_W,true);check(input.consume().held==4,"Orientation rotated an action binding a second time");input.clear();
        input.key(SDL_SCANCODE_0,true);check(input.consume().pressed==(orientation=="portrait"?lp::Reload:lp::Attack),"Portrait/landscape physical phone 0 mapping mismatch");
        settings["device"]="controller";input.configure(DesktopInput::forController(settings,"",orientation));input.button(SDL_GAMEPAD_BUTTON_DPAD_UP,true);
        check(input.consume().held==4,"Controller movement was not screen-relative");
    }
    check(DesktopInput::phoneAction('4',true,"portrait")==16&&DesktopInput::phoneAction('2',true,"landscape-left")==16&&DesktopInput::phoneAction('8',true,"landscape-right")==16,"Type B orientation-specific turn buttons mismatch");
    check(DesktopInput::phoneName(6,false,"portrait")=="Confirm / 7 / 9"&&DesktopInput::phoneName(2,false,"landscape-left")=="D-Pad right (rotated)","Phone reference labels did not follow original rotation");
    settings={{"device","keyboard"},{"controlScheme","A"}};auto remapped=DesktopInput::defaultKeyboard();remapped[7]=SDL_SCANCODE_0;remapped[9]=SDL_SCANCODE_UP;settings["keyboard"]=remapped;
    input.configure(settings);input.key(SDL_SCANCODE_0,true);check(input.consume().pressed==lp::Reload,"Explicit number-key remapping also fired its fallback phone action");
    input.clear();input.key(SDL_SCANCODE_UP,true);check(input.consume().pressed==lp::Grenade,"Explicit arrow-key remapping also moved the player");
    std::cout<<"Keyboard/controller taps, Cross interaction, R2 fire, Circle back, Options pause, migration and focus reset passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
