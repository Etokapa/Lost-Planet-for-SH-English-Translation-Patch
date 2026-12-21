#pragma once
#include "campaign.hpp"
#include "progression.hpp"
namespace lp {
// An external profile selection must first synchronize the settings tab. ImGui
// applies SetSelected on its next tab-bar layout; the previously visible tab
// must not be treated as a fresh request to switch profiles in that frame.
struct ProfileTabSelection {
    std::string previous;bool syncing{};
    void begin(const std::string& active){syncing=previous!=active;}
    bool force(const std::string& tab,const std::string& active)const{return syncing&&tab==active;}
    bool activate(const std::string& tab,const std::string& active)const{return !syncing&&tab!=active;}
    void end(const std::string& active){previous=active;}
};
// Player-facing navigation is independent of ImGui's widget focus/navigation.
enum class MenuAction {None,Play,Settings,Quit,Player1,Player2,Training,History,Help,Versus,Coop,SaveOptions,LocalCoop,LocalVersus,ResetMissions,Multiplayer};
inline constexpr std::array multiplayerActions{MenuAction::Versus,MenuAction::LocalVersus,MenuAction::Coop,MenuAction::LocalCoop,MenuAction::Settings,MenuAction::Training,MenuAction::History};
enum class ResultAction {None,Confirm,Retry,Next,Debrief,End};
enum class PauseAction {None,Resume,Retry,Information,Options,Help,Exit};
struct ConfirmChoice {
    bool open{};int row{1};
    void begin(){open=true;row=1;}
    bool take(std::uint32_t key){
        if(key&Back){open=false;return false;}
        if(key&15)row=1-row;
        if(!(key&(Confirm|Attack)))return false;
        open=false;return row==0;
    }
};
struct PauseNavigation {
    bool opened{},info{};int row{};std::uint32_t pending{};ConfirmChoice ending;
    PauseAction take(bool retryAllowed){
        auto key=std::exchange(pending,0u);
        if(ending.open)return ending.take(key)?PauseAction::Exit:PauseAction::None;
        if(key&Back){if(info){info=false;return PauseAction::None;}return PauseAction::Resume;}
        if(info)return PauseAction::None;
        row=(row+((key&8)?1:0)-((key&4)?1:0)+5)%5;
        if(!(key&(Confirm|Attack)))return PauseAction::None;
        if(row==0&&!retryAllowed)return PauseAction::None;
        if(row==4){ending.begin();return PauseAction::None;}
        if(row==1){info=true;return PauseAction::None;}
        return std::array{PauseAction::Retry,PauseAction::Information,PauseAction::Options,PauseAction::Help,PauseAction::Exit}[row];
    }
};
struct ResultNavigation {
    std::uint32_t pending{},analogDirection{};int row{},mission{-1};CampaignPhase phase{CampaignPhase::Playing};bool analogReady{},debrief{};ConfirmChoice ending;
    static bool active(CampaignPhase value){return value==CampaignPhase::Success||value==CampaignPhase::Failed;}
    void sync(CampaignPhase value,int number){
        if(!active(value)||phase!=value||mission!=number){pending=analogDirection=0;row=0;analogReady=debrief=false;ending={};}
        phase=value;mission=number;
    }
    void analog(std::uint32_t direction){
        // A stick already held when gameplay ends must not move result focus.
        if(analogReady&&direction!=analogDirection)pending|=direction;
        analogDirection=direction;analogReady=true;
    }
    ResultAction take(bool hostControls,bool canNext){
        auto pressed=std::exchange(pending,0u);if(!active(phase))return ResultAction::None;int count=hostControls?(canNext?3:2):1;
        int direction=((pressed&(2|8))?1:0)-((pressed&(1|4))?1:0);
        row=((row+direction)%count+count)%count;
        if(pressed&(Confirm|Attack))return std::array{ResultAction::Confirm,ResultAction::Retry,ResultAction::Next}[row];
        if((pressed&Back)&&hostControls){row=1;return ResultAction::Retry;}
        return ResultAction::None;
    }
    ResultAction takeCampaign(){
        if(debrief)return take(true,false);
        if(std::exchange(pending,0u)&(Confirm|Attack)){debrief=true;row=0;}
        return ResultAction::None;
    }
    ResultAction takeCoop(bool host,bool sharedDebrief){
        debrief=sharedDebrief;
        if(!host){pending=0;return ResultAction::None;}
        if(debrief)return take(true,false);
        return (std::exchange(pending,0u)&(Confirm|Attack))?ResultAction::Debrief:ResultAction::None;
    }
    ResultAction storyChoice(int choice,bool team){
        row=choice;
        if(row==1)return ResultAction::Retry;
        if(row==2){ending.begin();return ResultAction::None;}
        if(debrief)return ResultAction::Confirm;
        if(team)return ResultAction::Debrief;
        debrief=true;return ResultAction::None;
    }
    ResultAction takeStory(bool host,bool team,bool sharedDebrief){
        if(team)debrief=sharedDebrief;
        auto key=std::exchange(pending,0u);
        if(!host)return ResultAction::None;
        if(ending.open)return ending.take(key)?ResultAction::End:ResultAction::None;
        if(key&Back){row=2;ending.begin();return ResultAction::None;}
        row=(row+((key&(2|8))?1:0)-((key&(1|4))?1:0)+3)%3;
        return key&(Confirm|Attack)?storyChoice(row,team):ResultAction::None;
    }
};
struct MenuNavigation {
    enum class Page {Title,Areas,Missions,Online,Options,Quit,Briefing,Advanced,LocalCoop,MissionReset,MissionResetDone};
    static constexpr int titleCount=6;
    Page page{Page::Title};int title{},row{};bool separateBriefing{true};
    bool legacyMultiplayer{true};
    int pendingSound{-1};
    int musicIndex(bool utilityScreen=false)const{return !utilityScreen&&(page==Page::Title||page==Page::Quit)?6:0;}
    int takeSound(){return std::exchange(pendingSound,-1);}
    static int wrap(int value,int count){return (value%count+count)%count;}
    void back(){if(page==Page::Advanced){page=Page::Options;row=7;return;}switch(page){case Page::Briefing:page=Page::Missions;break;case Page::Missions:page=Page::Areas;break;case Page::LocalCoop:page=Page::Online;return;default:page=Page::Title;break;}row=0;}
    void finishMission(MissionId id,bool completed,int& chapter,int& stage){
        auto selection=resultMenuSelection(id,completed);chapter=selection.chapter;stage=selection.stage;
        int destination=resultMenuDestination(id,completed);
        page=destination==2?Page::Title:destination==1?Page::Areas:Page::Missions;
        row=0;if(page==Page::Title)title=0;
    }
    MenuAction input(std::uint32_t pressed,int& chapter,int& stage,int& mission,const Json& progress,Config& config){
        auto before=page;int previousStage=stage;
        auto action=drive(pressed,chapter,stage,mission,progress,config);
        // Helpetc area/mission selectors: SE 5 on valid confirmation,
        // SE 3 on Back. Mission arrows also use SE 5; area arrows are silent.
        if((pressed&Back)&&before!=page)pendingSound=3;
        else if((pressed&(Confirm|Attack))&&(before!=page||action!=MenuAction::None))pendingSound=5;
        else if((before==Page::Missions&&stage!=previousStage)||action==MenuAction::SaveOptions)pendingSound=5;
        return action;
    }
private:
    MenuAction drive(std::uint32_t pressed,int& chapter,int& stage,int& mission,const Json& progress,Config& config){
        if(pressed&Back){back();return MenuAction::None;}
        int direction=(pressed&2?1:0)-(pressed&1?1:0),vertical=(pressed&8?1:0)-(pressed&4?1:0);
        bool confirm=(pressed&(Confirm|Attack))!=0;
        switch(page){
        case Page::Title:
            title=wrap(title+direction+vertical,titleCount);
            if(confirm){row=0;switch(title){case 0:page=Page::Areas;break;case 1:if(!legacyMultiplayer)return MenuAction::Multiplayer;page=Page::Online;break;case 2:page=Page::Options;break;case 3:return MenuAction::Help;case 4:page=Page::MissionReset;row=1;break;case 5:page=Page::Quit;break;}}break;
        case Page::Areas:
            chapter=wrap(chapter-1+direction+vertical,8)+1;stage=std::clamp(stage,1,chapterMissionCounts[chapter-1]);
            if(confirm)page=Page::Missions;break;
        case Page::Missions:
            stage=wrap(stage-1+direction+vertical,chapterMissionCounts[chapter-1])+1;
            if(confirm&&missionAvailable(progress,config.testing,{chapter,stage})){
                if(separateBriefing)page=Page::Briefing;
                else{mission=missionOrdinal({chapter,stage});return MenuAction::Play;}
            }break;
        case Page::Briefing:
            if(confirm&&missionAvailable(progress,config.testing,{chapter,stage})){mission=missionOrdinal({chapter,stage});return MenuAction::Play;}break;
        case Page::Online:
            row=wrap(row+vertical+direction,static_cast<int>(multiplayerActions.size()));
            if(confirm)return multiplayerActions[row];break;
        case Page::LocalCoop:break;
        case Page::Quit:
            row=wrap(row+vertical+direction,2);if(confirm){if(!row)return MenuAction::Quit;back();}break;
        case Page::MissionReset:
            row=wrap(row+vertical+direction,2);if(confirm){if(!row)return MenuAction::ResetMissions;back();}break;
        case Page::MissionResetDone:
            if(confirm)back();break;
        case Page::Options:{
            row=wrap(row+vertical,9);bool change=direction!=0||confirm;
            if(change){switch(row){
            case 0:config.musicVolume=std::clamp(config.musicVolume+(direction?direction:1)*10,0,100);break;
            case 1:config.effectsVolume=std::clamp(config.effectsVolume+(direction?direction:1)*10,0,100);break;
            case 2:config.muteAudio=!config.muteAudio;break;
            case 3:{auto it=std::find(presentationRates.begin(),presentationRates.end(),config.fps);int index=it==presentationRates.end()?0:static_cast<int>(it-presentationRates.begin());config.fps=presentationRates[wrap(index+(direction?direction:1),int(presentationRates.size()))];break;}
            case 4:config.vsync=!config.vsync;break;
            case 5:config.input["device"]=config.input.value("device",std::string("keyboard"))=="keyboard"?"controller":"keyboard";break;
            case 6:config.input["controlScheme"]=config.input.value("controlScheme",std::string("A"))=="A"?"B":"A";break;
            case 7:if(confirm){page=Page::Advanced;row=0;}return MenuAction::None;
            case 8:back();break;
            }return MenuAction::SaveOptions;}}break;
        case Page::Advanced:{
            row=wrap(row+vertical,10);if(!direction&&!confirm)break;int step=direction?direction:1;
            switch(row){
            case 0:config.fieldOfView=std::clamp(config.fieldOfView+step*2,30.f,120.f);break;
            case 1:config.renderScale=wrap(config.renderScale-1+step,4)+1;break;
            case 2:{constexpr std::array samples{0,2,4,8};int slot=config.msaa==8?3:config.msaa==4?2:config.msaa==2?1:0;config.msaa=samples[wrap(slot+step,4)];break;}
            case 3:config.sharpenStrength=std::clamp(config.sharpenStrength+step*10,0,100);break;
            case 4:config.textureFilter=config.textureFilter=="nearest"?"bilinear":"nearest";break;
            case 5:config.hudFilter=config.hudFilter=="nearest"?"linear":"nearest";break;
            case 6:config.input["vibration"]=!config.input.value("vibration",true);break;
            case 7:config.input["vibrationStrength"]=std::clamp(config.input.value("vibrationStrength",100)+step*10,0,100);break;
            case 8:{constexpr const char* orientations[]{"landscape-left","landscape-right","portrait"};int slot=config.orientation=="portrait"?2:config.orientation=="landscape-right"?1:0;config.orientation=orientations[wrap(slot+step,3)];break;}
            case 9:back();return MenuAction::None;
            }return MenuAction::SaveOptions;}
        }return MenuAction::None;
    }
};
}
