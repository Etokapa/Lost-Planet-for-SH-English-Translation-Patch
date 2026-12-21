#pragma once
#include "history_navigation.hpp"
#include "reader_pages.hpp"

struct HistoryPanel {
    lp::HistoryNavigation navigation;std::string cachedDetail;std::vector<std::string> pages;
    float cachedWidth{},cachedHeight{};ImFont* cachedFont{};
    bool renderedList{},renderedDetails{},renderedEmpty{},searched{},filteredMode{},pagedDetails{},pagedList{};
    bool event(const SDL_Event& event,bool focused){
        auto& nav=navigation;
        if(event.type==SDL_EVENT_TEXT_INPUT){if(nav.editing&&focused)nav.append(event.text.text);return true;}
        if(event.type!=SDL_EVENT_KEY_DOWN&&event.type!=SDL_EVENT_KEY_UP)return false;
        auto key=event.key.scancode;if(key==SDL_SCANCODE_F1)return false;
        if(event.type==SDL_EVENT_KEY_UP)return true;
        if(!focused)return true;
        if(nav.editing){
            if(key==SDL_SCANCODE_ESCAPE||key==SDL_SCANCODE_RETURN||key==SDL_SCANCODE_KP_ENTER)nav.editing=false;
            else if(key==SDL_SCANCODE_BACKSPACE){if(event.key.mod&SDL_KMOD_CTRL){nav.query.clear();nav.changedQuery();}else nav.erase();}
            return true;
        }
        if(event.key.repeat)return true;
        if(key==SDL_SCANCODE_SLASH){nav.editing=true;nav.details=false;nav.detailPage=0;return true;}
        if(key==SDL_SCANCODE_PAGEUP){nav.pageDelta=-1;return true;}if(key==SDL_SCANCODE_PAGEDOWN){nav.pageDelta=1;return true;}
        nav.pending|=DesktopInput::menuKey(key);return true;
    }
    void draw(CampaignMenu& art,bool& open,const lp::Json& document,const lp::Config& config,int width,int height,bool interactive){
        using Box=CampaignMenu::Box;auto& nav=navigation;const auto& records=document.at("records");
        bool portrait=config.orientation=="portrait";float w=portrait?240.f:427.f,h=portrait?427.f:240.f;
        art.scale=std::min(width/w,height/h);art.offsetX=(width-w*art.scale)*.5f;art.offsetY=(height-h*art.scale)*.5f;
        art.drawList=ImGui::GetBackgroundDrawList();art.allowInput=interactive;
        art.drawList->PushClipRect(art.point(0,0),art.point(w,h),true);art.image(art.background,{0,0,w,h},{0,0,w,h},427,427);
        art.panel({8,7,w-16,33});art.text({16,10,w-32,15},lp::tr("LOCAL MATCH HISTORY"),12,IM_COL32_WHITE,true);
        art.text({16,26,w-32,11},lp::tr("Local/client-authoritative; separate from single-player ranks"),7,IM_COL32_WHITE,true);
        Box area{18,101,w-36,h-144};int perPage=std::max(1,static_cast<int>(area.h/24));
        auto keys=std::exchange(nav.pending,0);if(!interactive){keys=0;nav.pageDelta=0;}
        if(!nav.input(keys,records,perPage,static_cast<int>(pages.size())))open=false;
        const char* names[]{lp::tr("All modes"),lp::tr("Co-op"),lp::tr("Versus"),lp::tr("Training")};float tab=(w-24)/4;
        for(int i=0;i<4;i++)if(art.button({12+i*tab,42,tab,20},names[i],nav.mode==i)){nav.setMode(i);nav.editing=false;}
        if(art.button({12,66,w-67,22},nav.editing?lp::uiFormat("Search: %s|",nav.query.c_str()):nav.query.empty()?lp::tr("Search (/): date, mission, mode, outcome"):lp::uiFormat("Search: %s",nav.query.c_str()),nav.editing)){
            nav.editing=true;nav.details=false;nav.detailPage=0;}
        if(art.button({w-52,66,40,22},lp::tr("Clear"),false,!nav.query.empty())){nav.query.clear();nav.changedQuery();}
        auto rows=nav.filtered(records);nav.selection=std::clamp(nav.selection,0,std::max(0,static_cast<int>(rows.size())-1));
        art.panel({8,92,w-16,h-126});int page=rows.empty()?0:nav.selection/perPage,pageCount=std::max(1,(static_cast<int>(rows.size())+perPage-1)/perPage);
        if(nav.details&&!rows.empty()){
            auto detail=lp::historyDetails(records[rows[nav.selection]]);auto font=ImGui::GetFont();constexpr float fontSize=10.f,lineHeight=12.f;
            if(detail!=cachedDetail||area.w!=cachedWidth||area.h!=cachedHeight||font!=cachedFont){
                pages=lp::readerPages(detail,std::max(1,static_cast<int>(area.h/lineHeight)),[&](std::string_view line){
                    return font->CalcWordWrapPositionA(fontSize/font->FontSize,line.data(),line.data()+line.size(),area.w)-line.data();});
                cachedDetail=std::move(detail);cachedWidth=area.w;cachedHeight=area.h;cachedFont=font;
            }
            nav.detailPage=std::clamp(nav.detailPage,0,static_cast<int>(pages.size())-1);page=nav.detailPage;pageCount=static_cast<int>(pages.size());
            const auto& content=pages[page];float y=area.y;size_t start=0;
            while(start<content.size()){auto end=content.find('\n',start);if(end==std::string::npos)end=content.size();
                art.text({area.x,y,area.w,lineHeight},content.substr(start,end-start),fontSize);y+=lineHeight;start=end+1;}
            renderedDetails=true;pagedDetails|=page>0;
        }else{
            if(rows.empty()){nav.details=false;art.text(area,records.empty()?lp::tr("No local matches recorded yet. Complete a Versus, Training or co-op match to add a result."):lp::tr("No matches for this filter. Change the mode or clear Search."),11);renderedEmpty=true;}
            for(int index=page*perPage;index<std::min((page+1)*perPage,static_cast<int>(rows.size()));index++){
                const auto& record=records[rows[index]];float y=area.y+24*(index-page*perPage);Box box{area.x,y,area.w,23};
                if(index==nav.selection||art.hovered(box)){art.drawList->AddRectFilled(art.point(box.x,box.y),art.point(box.x+box.w,box.y+box.h),IM_COL32(255,155,20,45));
                    art.drawList->AddLine(art.point(box.x,box.y+box.h),art.point(box.x+box.w,box.y+box.h),IM_COL32(245,60,20,255),art.scale);}
                art.text({box.x+2,y,box.w-4,11},record.at("utc"),9,IM_COL32(220,220,220,255));
                art.text({box.x+2,y+11,box.w-4,12},std::string(lp::historyModeName(record.at("mode")))+(record.value("playStyle",std::string{})=="split-screen"?std::string(" / ")+lp::tr("Split-screen"):"")+" | "+record.at("mission").get<std::string>()+" | "+lp::historyOutcomeName(record.at("outcome")),10);
                if(interactive&&art.hovered(box)&&ImGui::IsMouseClicked(0)){if(nav.selection==index){nav.details=true;nav.detailPage=0;}else nav.selection=index;}
            }
            renderedList=true;pagedList|=page>0;
        }
        art.text({18,h-33,w-36,7},nav.editing?lp::tr("Type to search; Enter/Escape finishes; Ctrl+Backspace clears"):nav.details?lp::tr("Left/Right: page | Back: result list"):lp::tr("Up/Down: result | Left/Right: mode | Confirm: details"),6,IM_COL32(220,220,220,255),true);
        if(art.button({8,h-26,60,20},lp::tr("Back"))){if(nav.editing)nav.editing=false;else if(nav.details){nav.details=false;nav.detailPage=0;}else open=false;}
        if(art.button({w-137,h-26,28,20},"<",false,page>0))nav.pageDelta=-1;
        art.text({w-108,h-24,63,18},lp::uiFormat("%d / %d",page+1,pageCount),9,IM_COL32_WHITE,true);
        if(art.button({w-40,h-26,28,20},">",false,page+1<pageCount))nav.pageDelta=1;
        if(interactive&&art.hovered(area)&&ImGui::GetIO().MouseWheel!=0)nav.pageDelta=ImGui::GetIO().MouseWheel<0?1:-1;
        if(interactive){searched|=!nav.query.empty();filteredMode|=nav.mode!=0;}art.drawList->PopClipRect();
    }
};
