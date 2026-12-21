#pragma once
#include "campaign_text.hpp"
#include "input_labels.hpp"
#include "reader_pages.hpp"
#include <set>

struct HelpPanel {
    lp::ReaderNavigation navigation;
    bool returnToSettings{};
    std::string cachedBody;std::vector<std::string> pages;float cachedWidth{},cachedHeight{};ImFont* cachedFont{};
    int renderedSections{};std::set<int> visited;std::array<int,4> pageCounts{};bool advancedPage{};
    std::string body(const lp::Json& texts,const lp::Config& config,const std::string& guid)const{
        switch(navigation.section){
        case 0:{
            std::string result=lp::uiFormat("Orientation: %s",config.orientation.c_str())+"\n"+
                lp::uiFormat("Control scheme: Type %s",config.input.value("controlScheme",std::string("A")).c_str())+"\n\n"+
                lp::tr("Actions are screen-relative. Toggle Aim cycles targets; hold Move Camera for manual aim. Escape or Options opens Pause. F1 or L3 + R3 opens desktop tools. F2 or L3 + D-Pad Up toggles offline Freecam; F3 or R3 + D-Pad Down hides or shows the gameplay HUD. Page Up / Page Down adjust FOV.");
            for(int i=0;i<19;i++)result+="\n\n"+std::string(DesktopInput::actionLabel(i))+"\n"+
                lp::uiFormat("Phone key: %s",DesktopInput::phoneName(i,config.input.value("controlScheme",std::string("A"))=="B",config.orientation).c_str())+"\n"+
                lp::uiFormat("Selected device: %s",actionBindingLabel(config,guid,1u<<i).c_str());
            return result;}
        case 1:return std::string(lp::tr("Read the mission goal and radar. Swap / Pick Up activates nearby Data Posts, collects weapons, enters/exits a suit, or swaps weapon slots. Energy weapons consume T-ENG; ordinary guns use ammunition."))+"\n\n"+
            lp::tr("Co-op: either living player can complete objectives. Press Swap / Pick Up once near a downed partner to revive them with full health and 300 T-ENG, without a cost. There is no bleed-out or automatic respawn. Both down fails the mission. Distant partners transfer after the five-second area wait.");
        case 2:return std::string(lp::tr("For one computer, Settings has Test Local Co-op and Test Local Versus. They launch independent Player1 and Player2 profiles with a loopback-only server. Host selects the mission or starts Points Duel after both connect."))+"\n\n"+
            lp::tr("For Internet play, both testers need the same build. Host enables UPnP and chooses Host; guest enters the host's external IP:27020 and chooses the matching Join mode. Allow lpsh-server.exe through Windows Firewall. If UPnP fails, forward TCP 27020 to the host's LAN address. Never forward management port 27021. CGNAT needs a public address or ISP/router change; no relay fallback is included.");
        default:{std::string result=lp::tr("Historical reference: old carrier/service instructions do not describe this native port's direct-IP networking. Native remapping is shown under Native controls.");
            result+='\n';for(const auto& line:lp::gameTextRecords("help.jar!/help.txt",texts.value("help.jar!/help.txt",std::string{})))result+="\n"+line;return result;}
        }
    }
    void draw(CampaignMenu& art,bool& open,const lp::Json& texts,const lp::Config& config,const std::string& guid,int width,int height,bool interactive){
        using Box=CampaignMenu::Box;bool portrait=config.orientation=="portrait";float w=portrait?240.f:427.f,h=portrait?427.f:240.f;
        art.scale=std::min(width/w,height/h);art.offsetX=(width-w*art.scale)*.5f;art.offsetY=(height-h*art.scale)*.5f;
        art.drawList=ImGui::GetBackgroundDrawList();art.allowInput=interactive;auto& nav=navigation;
        art.drawList->PushClipRect(art.point(0,0),art.point(w,h),true);
        art.drawList->AddRectFilled(art.point(0,0),art.point(w,h),IM_COL32(0,0,0,235));
        art.image(art.background,{0,0,w,h},{0,0,w,h},427,427);
        art.panel({8,7,w-16,33});art.text({16,10,w-32,15},lp::tr("HELP"),12,IM_COL32_WHITE,true);
        art.text({16,26,w-32,11},lp::tr("Up/Down: topic | Left/Right: page"),7,IM_COL32_WHITE,true);
        auto keys=std::exchange(nav.pending,0);if(!interactive)keys=0;
        if(!nav.input(keys,4,static_cast<int>(pages.size())))open=false;
        const char* names[]{lp::tr("Native controls"),lp::tr("Campaign"),lp::tr("Online"),lp::tr("Original phone manual")};
        float tab=(w-24)/4;for(int i=0;i<4;i++)if(art.button({12+i*tab,43,tab,24},names[i],nav.section==i)){nav.section=i;nav.page=0;}
        Box area{18,80,w-36,h-121};art.panel({8,70,w-16,h-101});
        std::string content=body(texts,config,guid);auto font=ImGui::GetFont();constexpr float fontSize=10.f,lineHeight=12.f;
        if(content!=cachedBody||area.w!=cachedWidth||area.h!=cachedHeight||font!=cachedFont){
            pages=lp::readerPages(content,std::max(1,static_cast<int>(area.h/lineHeight)),[&](std::string_view line){
                auto next=font->CalcWordWrapPositionA(fontSize/font->FontSize,line.data(),line.data()+line.size(),area.w);return next-line.data();});
            cachedBody=std::move(content);cachedWidth=area.w;cachedHeight=area.h;cachedFont=font;
        }
        nav.page=std::clamp(nav.page,0,static_cast<int>(pages.size())-1);
        pageCounts[nav.section]=static_cast<int>(pages.size());advancedPage|=nav.page>0;
        // Draw already wrapped lines at fixed, legible size; no auto-shrink.
        float y=area.y;size_t start=0;const auto& page=pages[nav.page];
        while(start<page.size()){auto end=page.find('\n',start);if(end==std::string::npos)end=page.size();
            art.text({area.x,y,area.w,lineHeight},page.substr(start,end-start),fontSize);y+=lineHeight;start=end+1;}
        if(art.button({8,h-26,60,20},lp::tr("Back")))open=false;
        if(art.button({w-137,h-26,28,20},"<",false,nav.page>0))--nav.page;
        art.text({w-108,h-24,63,18},lp::uiFormat("%d / %d",nav.page+1,static_cast<int>(pages.size())),9,IM_COL32_WHITE,true);
        if(art.button({w-40,h-26,28,20},">",false,nav.page+1<static_cast<int>(pages.size())))++nav.page;
        if(interactive&&art.hovered({8,70,w-16,h-101})){float wheel=ImGui::GetIO().MouseWheel;if(wheel!=0)nav.page=std::clamp(nav.page+(wheel<0?1:-1),0,static_cast<int>(pages.size())-1);}
        if(interactive){visited.insert(nav.section);++renderedSections;}art.drawList->PopClipRect();
    }
};
