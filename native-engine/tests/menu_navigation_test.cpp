#include "menu_navigation.hpp"
#include "camera.hpp"
#include "dialogue_presentation.hpp"
#include "reader_pages.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){try{
    {using Layout=lp::RadioDialogueLayout;
        for(const auto& orientation:{"portrait","landscape-left","landscape-right"}){
            const auto radio=Layout::forOrientation(orientation);bool portrait=std::string_view(orientation)=="portrait";
            check(radio.x>=0&&radio.x+Layout::width<=(portrait?240:427)&&radio.y>=0&&radio.y+80<=(portrait?427:240),"Radio panel leaves its original logical viewport");
            check(radio.faceX>=radio.x&&radio.faceX+Layout::faceSize<=radio.textLeft(true)&&radio.textWidth(true)>0,"Radio portrait overlaps its translated text");
            check(radio.textY>=radio.y&&radio.textY+Layout::lines*Layout::lineHeight<=radio.y+80&&radio.textWidth(false)>radio.textWidth(true),"Radio text cannot fit its five lines");
        }
        check(Layout::forOrientation("portrait").faceX==17&&Layout::forOrientation("landscape-left").textX==165&&
            Layout::forOrientation("landscape-right").textX==172,"Original radio anchors changed");}
    {lp::DialoguePresentation text;text.sync("A\xe6\x97\xa5\nB",1,5.);
        using Phase=lp::DialoguePresentation::Phase;
        check(text.phase(5.)==Phase::Alert&&text.takeAlert(5.)&&!text.takeAlert(5.15)&&
            text.takeAlert(5.31)&&!text.takeAlert(6.21),"Radio alert repeated at presentation rate or played after the intro");
        check(text.phase(6.2)==Phase::Opening&&text.foldHeight(6.2)==4&&text.foldHeight(6.5)==22,"Radio opening skipped an authored frame");
        check(text.visible(6.6)==0&&text.visible(6.71)==1&&text.visible(6.81)==4,"Dialogue reveal split UTF-8 or lost original 10-Hz pace");
        text.confirm(6.81);check(text.visible(6.81)==6&&text.phase(6.81)==Phase::Text,"First confirm must reveal, not dismiss dialogue");
        text.confirm(6.82);check(text.phase(6.82)==Phase::Closing&&text.foldHeight(6.82)==22&&text.foldHeight(7.12)==4&&
            !text.takeClosed(7.21)&&text.takeClosed(7.22)&&!text.takeClosed(7.23),"Second confirm must close and then acknowledge exactly once");
        text.sync("A\xe6\x97\xa5\nB",2,8.);check(text.page==0&&text.pages.empty()&&text.phase(8.)==Phase::Alert,"Repeated queued message retained its old reveal state");
        text.pages={"First","Second"};text.confirm(9.25);check(text.phase(9.25)==Phase::Text&&text.revealed,"Opening confirm did not skip to revealed text");
        text.confirm(9.25);check(text.page==1&&text.visible(9.25)==0&&!text.takeClosed(12.),"Long dialogue did not advance a page without dismissing");}
    {lp::ProfileTabSelection tabs;tabs.begin("Player2");
        check(tabs.force("Player2","Player2")&&!tabs.activate("Player1","Player2"),"Initial Player2 settings were overwritten by the default first tab");
        tabs.end("Player2");tabs.begin("Player2");check(tabs.activate("Player1","Player2"),"Ordinary profile tab click stopped switching profiles");
        tabs.end("Player1");tabs.begin("Player2");check(tabs.force("Player2","Player2")&&!tabs.activate("Player1","Player2"),"Reopening settings after a game-menu profile change restored its old tab's profile");
        tabs.end("Player2");tabs.begin("Player2");check(!tabs.force("Player2","Player2")&&!tabs.activate("Player2","Player2"),"Stable profile tab needlessly reloaded the same save/config");}
    using Page=lp::MenuNavigation::Page;using Action=lp::MenuAction;
    {lp::ResultNavigation results;using R=lp::ResultAction;
        results.pending=lp::Confirm;results.sync(lp::CampaignPhase::Success,1);check(results.take(true,true)==R::None&&results.row==0,"New result inherited a gameplay confirmation");
        results.analog(2);check(results.take(true,true)==R::None&&results.row==0,"Held stick changed initial result focus");
        results.analog(0);results.analog(2);results.take(true,true);check(results.row==1,"Fresh analog direction did not select Retry");
        results.pending=lp::Confirm;check(results.take(true,true)==R::Retry&&results.take(true,true)==R::None,"Retry press was lost or consumed twice");
        results.pending=2;results.take(true,true);results.pending=lp::Attack;check(results.take(true,true)==R::Next,"Attack/Inspect did not confirm Continue");
        results.pending=2;results.take(true,true);check(results.row==0,"Result focus did not wrap");
        results.pending=lp::Back;check(results.take(true,true)==R::Retry,"Original soft-key retry opened another panel");
        results.sync(lp::CampaignPhase::Failed,1);results.pending=1;results.take(true,false);check(results.row==1,"Failed mission offered a hidden Continue slot");
        results.pending=lp::Confirm;check(results.take(true,false)==R::Retry,"Failed mission retry was not confirmable");
        results.pending=2|lp::Confirm;check(results.take(false,true)==R::Confirm&&results.row==0,"Guest selected a host-only action");
        results.pending=lp::Back;check(results.take(false,true)==R::None,"Guest Back restarted the host's mission");
        results.sync(lp::CampaignPhase::Playing,1);results.pending=lp::Confirm;check(results.take(true,true)==R::None,"Gameplay executed a stale result command");}
    {lp::ResultNavigation results;using R=lp::ResultAction;
        results.sync(lp::CampaignPhase::Success,1);results.pending=lp::Confirm;
        check(results.takeCampaign()==R::None&&results.debrief&&results.takeCampaign()==R::None,"Score acknowledgement skipped the debrief");
        results.pending=lp::Confirm;check(results.takeCampaign()==R::Confirm,"Debrief could not be acknowledged");
        results.sync(lp::CampaignPhase::Failed,1);check(!results.debrief,"New result inherited the prior debrief");}
    {auto pages=lp::readerPages("abcdef\n\nxy\r\nz",2,[](std::string_view line){return std::min(size_t(3),line.size());});
        check(pages==std::vector<std::string>{"abc\ndef","\nxy","z"},"Reader lost paragraphs or page boundaries");
        auto unicode=lp::readerPages("\xe9\x9b\xaa\xe9\x9b\xaa",1,[](std::string_view){return 1;});
        check(unicode==std::vector<std::string>{"\xe9\x9b\xaa","\xe9\x9b\xaa"},"Reader split a Japanese codepoint");
        check(lp::readerPages("",0,[](std::string_view){return 0;}).size()==1,"Empty reader missing page");
        lp::ReaderNavigation reader;reader.input(2,4,2);check(reader.page==1,"Reader next page failed");reader.input(lp::Confirm,4,2);check(reader.page==1,"Reader page overflow");
        reader.input(8,4,2);check(reader.section==1&&reader.page==0,"Reader section did not reset page");reader.input(4,4,2);reader.input(4,4,2);
        check(reader.section==3&&!reader.input(lp::Back,4,2),"Reader category wrap/Back failed");}
    lp::MenuNavigation menu;lp::Config config;lp::Json progress={{"missions",lp::Json::object()}};int chapter=1,stage=1,mission=0;
    for(int ordinal=1;ordinal<=36;ordinal++)for(bool success:{false,true}){
        lp::MenuNavigation result;int area=8,level=6,selected=0;result.page=Page::Quit;result.row=1;result.title=4;
        auto id=lp::missionId(ordinal);result.finishMission(id,success,area,level);
        auto next=success?lp::advanceMission(id):lp::MissionAdvance{id,0};
        check(area==next.selection.chapter&&level==next.selection.stage&&result.row==0,"Live result navigation lost selection or inherited a stale row");
        auto expected=next.destination==2?Page::Title:next.destination==1?Page::Areas:Page::Missions;
        check(result.page==expected&&(expected!=Page::Title||result.title==0),"Live result navigation bypassed original briefing/area/title destination");
        lp::Json unlocked={{"missions",{{lp::MissionId{area,level}.key(),{{"unlocked",true}}}}}};
        if(expected==Page::Areas)result.input(lp::Confirm,area,level,selected,unlocked,config);
        if(expected!=Page::Title){check(result.input(lp::Confirm,area,level,selected,unlocked,config)==Action::None&&result.page==Page::Briefing,"Mission select skipped the briefing");
            check(result.input(lp::Confirm,area,level,selected,unlocked,config)==Action::Play&&selected==lp::missionOrdinal(next.selection),"Result navigation launched the wrong mission");}
    }
    {lp::MenuNavigation audio;int area=1,level=1,selected=0;
        check(audio.musicIndex()==6&&audio.musicIndex(true)==0&&audio.takeSound()==-1,"Title/utility music routing differs");
        audio.input(2,area,level,selected,progress,config);check(audio.takeSound()==-1,"Silent title arrows gained a sound");
        audio.title=0;audio.input(lp::Confirm,area,level,selected,progress,config);
        check(audio.musicIndex()==0&&audio.takeSound()==5&&audio.takeSound()==-1,"Confirm did not produce one menu cue");
        audio.input(2,area,level,selected,progress,config);check(audio.takeSound()==-1,"Area arrows gained a mission-selector sound");
        audio.input(lp::Confirm,area,level,selected,progress,config);audio.takeSound();
        audio.input(2,area,level,selected,progress,config);check(audio.takeSound()==5,"Mission arrows lost source SE 5");
        audio.input(lp::Confirm,area,level,selected,progress,config);check(audio.takeSound()==-1,"Locked mission confirmation emitted an accepted-action cue");
        audio.input(lp::Back,area,level,selected,progress,config);check(audio.takeSound()==3&&audio.musicIndex()==0,"Mission Back lost source SE 3");
        audio.input(lp::Back,area,level,selected,progress,config);check(audio.takeSound()==3&&audio.musicIndex()==6,"Returning to title did not restore title music");
        audio.input(lp::Back,area,level,selected,progress,config);check(audio.takeSound()==-1,"Ignored title Back emitted a cancellation");}
    auto press=[&](std::uint32_t input){return menu.input(input,chapter,stage,mission,progress,config);};
    press(lp::Back);check(menu.page==Page::Title,"Title Back unexpectedly exits the game");
    press(lp::Confirm);check(menu.page==Page::Areas,"Game Start did not select areas");
    press(1);check(chapter==8,"Area left wrap failed");press(2);check(chapter==1,"Area right wrap failed");
    press(lp::Confirm);check(menu.page==Page::Missions,"Area selection did not lead to missions");
    check(press(lp::Confirm)==Action::None&&menu.page==Page::Briefing,"Available mission did not show its briefing");
    check(press(lp::Confirm)==Action::Play&&mission==1,"Briefing did not start the mission");press(lp::Back);
    press(2);press(2);check(stage==3&&press(lp::Confirm)==Action::None,"Locked mission was allowed to start");
    config.testing.availability[2]=1;check(press(lp::Attack)==Action::None&&menu.page==Page::Briefing&&press(lp::Attack)==Action::Play&&mission==3,"Testing availability/Inspect confirmation ignored");press(lp::Back);
    press(lp::Back);check(menu.page==Page::Areas,"Mission Back did not return to area selection");press(lp::Back);
    press(2);press(lp::Confirm);check(menu.page==Page::Online,"Online Play did not open");
    for(auto action:{Action::Versus,Action::LocalVersus,Action::Coop,Action::LocalCoop,Action::Settings,Action::Training,Action::History}){check(press(lp::Confirm)==action,"Multiplayer menu item routes to wrong action");press(8);}
    check(menu.row==0,"Online selection wrap failed");press(lp::Back);press(2);press(lp::Confirm);check(menu.page==Page::Options,"Options menu did not open");
    check(press(1)==Action::SaveOptions&&config.musicVolume==90,"Music did not decrease/save");
    for(int i=0;i<20;i++)press(1);check(config.musicVolume==0,"Volume underflow");for(int i=0;i<20;i++)press(2);check(config.musicVolume==100,"Volume overflow");
    press(8);press(1);check(config.effectsVolume==90,"Effects selection failed");
    press(8);press(lp::Confirm);check(config.muteAudio,"Mute setting failed");press(8);
    for(int fps:{120,144,0,10,20,30,60}){press(2);check(config.fps==fps,"Presentation preset order failed");}
    press(8);press(lp::Confirm);check(!config.vsync,"VSync setting failed");press(8);press(lp::Confirm);check(config.input["device"]=="controller","Device setting failed");
    press(8);press(lp::Confirm);check(config.input["controlScheme"]=="B","Type B must use actual gameplay config key");
    press(8);press(lp::Confirm);check(menu.page==Page::Advanced,"Native Advanced route failed");press(2);check(config.fieldOfView==58,"Advanced FOV did not apply");
    press(lp::Back);check(menu.page==Page::Options&&menu.row==7,"Advanced Back did not restore the Options row");press(8);press(lp::Confirm);check(menu.page==Page::Title,"Options Back failed");
    lp::PauseNavigation pause;pause.pending=lp::Confirm;check(pause.take(false)==lp::PauseAction::None,"Online pause retried an active match");
    pause.pending=lp::Confirm;check(pause.take(true)==lp::PauseAction::Retry,"Offline retry missing");
    pause.pending=4|lp::Confirm;check(pause.take(true)==lp::PauseAction::None&&pause.ending.open,"Pause exit requires confirmation");
    pause.pending=lp::Confirm;check(pause.take(true)==lp::PauseAction::None&&!pause.ending.open,"Pause exit should default to Cancel");
    pause.pending=lp::Confirm;pause.take(true);pause.pending=1;pause.take(true);
    pause.pending=lp::Confirm;check(pause.take(true)==lp::PauseAction::Exit,"Confirmed pause exit failed");
    lp::ResultNavigation story;story.sync(lp::CampaignPhase::Success,1);
    story.pending=2|lp::Confirm;check(story.takeStory(true,false,false)==lp::ResultAction::Retry,"Success Retry not reachable");
    story.pending=2|lp::Confirm;check(story.takeStory(true,false,false)==lp::ResultAction::None&&story.ending.open,"Success End did not prompt");
    story.pending=lp::Confirm;check(story.takeStory(true,false,false)==lp::ResultAction::None&&!story.ending.open,"Success End should default to No");
    story.pending=lp::Confirm;story.takeStory(true,false,false);story.pending=1|lp::Confirm;
    check(story.takeStory(true,false,false)==lp::ResultAction::End,"Success End not confirmed");
    story.row=0;story.pending=lp::Confirm;check(story.takeStory(true,true,false)==lp::ResultAction::Debrief,"Co-op Next bypassed shared debrief");
    story.pending=lp::Confirm;check(story.takeStory(false,true,true)==lp::ResultAction::None&&story.debrief,"Guest controlled shared debrief");
    lp::FreeCamera camera;camera.start({},{0,0,-1});camera.move(.1,1,0,0,0,0,false);
    check(camera.active&&camera.eye.z==-120&&camera.target().z==-121,"Freecam does not fly independently along its view direction");
    press(2);check(press(lp::Confirm)==Action::Help,"Help route failed");
    press(2);check(press(lp::Confirm)==Action::None&&menu.page==Page::MissionReset&&menu.row==1,"Mission Reset must confirm and default to No");
    check(press(lp::Confirm)==Action::None&&menu.page==Page::Title,"Mission Reset canceled incorrectly");
    press(lp::Confirm);press(4);check(press(lp::Confirm)==Action::ResetMissions,"Mission Reset Yes action missing");press(lp::Back);
    press(2);press(lp::Confirm);check(menu.page==Page::Quit,"Exit did not ask confirmation");
    press(2);check(press(lp::Confirm)==Action::None&&menu.page==Page::Title,"No unexpectedly quits");press(lp::Confirm);check(press(lp::Confirm)==Action::Quit,"Yes did not quit");
    std::cout<<"Native artwork menu navigation, all areas, locks/overrides, online actions, options and safe exit passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
