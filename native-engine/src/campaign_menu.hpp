#pragma once
#include "locale.hpp"
#include "campaign_text.hpp"
#include "menu_navigation.hpp"
#include "dialogue_presentation.hpp"
#include "reader_pages.hpp"

// Original artwork and independent navigation; ImGui is only a batched drawing
// backend here, not windows, buttons, combo boxes or widget focus/navigation.
struct CampaignMenu {
    using Action=lp::MenuAction;using Page=lp::MenuNavigation::Page;
    struct Box{float x,y,w,h;};
    lp::MenuNavigation navigation;GLuint logo{},demasteredTitle{},frame{},background{},avatar{},missions{},labels{},scoreArt{};
    int staticFrame=-1;std::array<int,6> staticTiles{};
    int multiplayerSelectedDraws{};
    int titleSlideFrom{},titleSlideTo{},titleSlideDirection{};
    double titleSlideStarted{-1};
    double duelResultStarted{-1};
    std::array<GLuint,8> previews{};int stage{1};float briefingAvailable{};int imageDraws{};
    std::uint32_t pending{};float scale{1},offsetX{},offsetY{};ImDrawList* drawList{};bool allowInput{true};
    lp::DialoguePresentation message;
    ImFont* radioFont{};
    ImFont* dialogueFont()const{return radioFont?radioFont:ImGui::GetFont();}
    bool radioConfirmPending{};
    lp::ResultNavigation results;
    float messageLayoutWidth{};
    void syncMessage(const lp::Campaign& game){
        if(game.phase!=lp::CampaignPhase::Dialogue||game.dialogue.empty()){message={};radioConfirmPending=false;return;}
        message.sync(game.dialogue.front(),game.dialogue.size(),ImGui::GetTime());
    }
    void layoutMessage(float width){
        if(!message.pages.empty()&&messageLayoutWidth==width)return;
        messageLayoutWidth=width;
        auto font=dialogueFont();message.pages=lp::readerPages(message.identity,lp::RadioDialogueLayout::lines,[&](std::string_view line){
            return font->CalcWordWrapPositionA(12/font->FontSize,line.data(),line.data()+line.size(),width)-line.data();});
        message.page=std::min(message.page,message.pages.size()-1);
    }
    void load(const fs::path& root,const lp::Json& manifest){
        auto texture=[&](const char* key){return loadTexture(root,lp::assetByKey(manifest.at("textures"),key));};
        logo=texture("conpane.jar!/lp_00.gif");frame=texture("conpane.jar!/lp_01.gif");background=texture("conpane.jar!/lp_04.jpg");
        for(const auto& item:manifest.at("textures"))if(item.value("key","")=="windows!/demastered-title"){demasteredTitle=loadTexture(root,item);break;}
        avatar=texture("conpane.jar!/avatar.jpg");missions=texture("conpane.jar!/mission.gif");labels=texture("conpane.jar!/lp_02.gif");
        scoreArt=texture("conpane.jar!/conpane.gif");
        for(int i=0;i<8;i++)previews[i]=loadTexture(root,lp::assetByKey(manifest.at("textures"),"select.jar!/f0"+std::to_string(i+1)+".jpg"));
    }
    void release(){for(auto* value:{&logo,&demasteredTitle,&frame,&background,&avatar,&missions,&labels,&scoreArt})retireUiTexture(*value);for(auto& texture:previews)retireUiTexture(texture);}
    void filter(bool linear){auto apply=[&](GLuint texture){glBindTexture(GL_TEXTURE_2D,texture);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,linear?GL_LINEAR:GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,linear?GL_LINEAR:GL_NEAREST);};
        for(auto value:{logo,demasteredTitle,frame,background,avatar,missions,labels,scoreArt})if(value)apply(value);for(auto value:previews)apply(value);}
    ImVec2 point(float x,float y)const{return {offsetX+x*scale,offsetY+y*scale};}
    void image(GLuint texture,Box box,Box source,float textureW,float textureH,ImU32 tint=IM_COL32_WHITE){
        drawList->AddImage(static_cast<ImTextureID>(texture),point(box.x,box.y),point(box.x+box.w,box.y+box.h),
            ImVec2(source.x/textureW,source.y/textureH),ImVec2((source.x+source.w)/textureW,(source.y+source.h)/textureH),tint);++imageDraws;
    }
    void mapBackdrop(float w,float h){
        if(w>h){
            // lp_04 contains the square map followed by separate frame strips,
            // not a continuous wide map. Keep the strip seam outside the text.
            const float edge=56;
            image(background,{0,0,edge,h},{240,0,56,240},427,427);
            image(background,{edge,0,w-2*edge,h},{0,0,240,240},427,427);
            image(background,{w-edge,0,edge,h},{371,0,56,240},427,427);
        }else image(background,{0,0,w,h},{0,0,w,h},427,427);
    }
    void panel(Box box){
        // Tile every strip at the same logical scale, without a stretched
        // backing quad showing through the text area's tighter grid.
        const float cap=box.h<32?5.f:16.f;
        auto strip=[&](float y,float v,float height,float sampleHeight){
            image(frame,{box.x,box.y+y,8,height},{0,v,8,sampleHeight},272,272);
            for(float x=8;x<box.w-8;x+=16){float width=std::min(16.f,box.w-8-x);
                image(frame,{box.x+x,box.y+y,width,height},{8,v,width,sampleHeight},272,272);}
            image(frame,{box.x+box.w-8,box.y+y,8,height},{211,v,8,sampleHeight},272,272);
        };
        strip(0,0,cap,16);
        for(float y=cap;y<box.h-cap;y+=16){float n=std::min(16.f,box.h-cap-y);strip(y,16,n,n);}
        strip(box.h-cap,32,cap,16);
    }
    bool hovered(Box box)const{auto mouse=ImGui::GetIO().MousePos;return mouse.x>=offsetX+box.x*scale&&mouse.x<offsetX+(box.x+box.w)*scale&&mouse.y>=offsetY+box.y*scale&&mouse.y<offsetY+(box.y+box.h)*scale;}
    // Real UTF-8 glyph advances, word wrapping and a final GPU clip prevent
    // translated strings from spilling into borders or neighboring artwork.
    void text(Box box,const std::string& value,float size=11,ImU32 color=IM_COL32_WHITE,bool center=false){
        auto font=dialogueFont();float pixels=size*scale;
        while(pixels>6*scale&&font->CalcTextSizeA(pixels,FLT_MAX,box.w*scale,value.c_str()).y>box.h*scale)pixels-=.25f*scale;
        auto extent=font->CalcTextSizeA(pixels,FLT_MAX,box.w*scale,value.c_str());auto position=point(box.x,box.y);
        if(center)position.x+=std::max(0.f,(box.w*scale-extent.x)*.5f);
        ImVec4 clip(offsetX+box.x*scale,offsetY+box.y*scale,offsetX+(box.x+box.w)*scale,offsetY+(box.y+box.h)*scale);
        drawList->AddText(font,pixels,position,color,value.c_str(),nullptr,box.w*scale,&clip);
    }
    void storyBlock(float w,float h,std::string body,const std::string& heading={},const std::string& goal={}){
        auto start=body.find_first_not_of(" \t\r\n"),end=body.find_last_not_of(" \t\r\n");
        body=start==std::string::npos?std::string{}:body.substr(start,end-start+1);
        auto font=dialogueFont();const float wrap=std::min(196.f,w-24)*scale;
        float pixels=12*scale;ImVec2 titleSize,bodySize,goalSize;float height;
        auto measure=[&](const std::string& value){return value.empty()?ImVec2{}:font->CalcTextSizeA(pixels,FLT_MAX,wrap,value.c_str());};
        for(;;){
            titleSize=measure(heading);bodySize=measure(body);goalSize=measure(goal);
            height=titleSize.y+bodySize.y+goalSize.y+(heading.empty()?0:8*scale)+(goal.empty()?0:10*scale);
            if(height<=(h-64)*scale||pixels<=7*scale)break;
            pixels-=.25f*scale;
        }
        const float bodyWidth=std::max(bodySize.x,goalSize.x),mid=point(w/2,0).x;
        float y=point(0,h/2).y-height/2;
        auto line=[&](const std::string& value,float x){if(!value.empty())drawList->AddText(font,pixels,{x,y},IM_COL32_WHITE,value.c_str(),nullptr,wrap);};
        line(heading,mid-titleSize.x/2);y+=titleSize.y+(heading.empty()?0:8*scale);
        line(body,mid-bodyWidth/2);y+=bodySize.y+(goal.empty()?0:10*scale);
        line(goal,mid-bodyWidth/2);
    }
    bool framedButton(Box box,const std::string& label,bool selected=false){
        panel(box);if(selected||hovered(box))drawList->AddRectFilled(point(box.x+2,box.y+2),point(box.x+box.w-2,box.y+box.h-2),IM_COL32(255,151,30,40));
        text({box.x+4,box.y+(box.h-13)/2,box.w-8,15},label,12,IM_COL32_WHITE,true);
        return allowInput&&hovered(box)&&ImGui::IsMouseClicked(0);
    }
    bool confirmDialog(float w,float h,lp::ConfirmChoice& choice,const std::string& prompt,const char* accept,const char* cancel){
        Box box{(w-218)/2,(h-110)/2,218,110};panel(box);
        text({box.x+10,box.y+15,198,40},prompt,12,IM_COL32_WHITE,true);
        const bool yes=framedButton({box.x+10,box.y+72,95,23},accept,choice.row==0);
        const bool no=framedButton({box.x+113,box.y+72,95,23},cancel,choice.row==1);
        if(yes||no){choice.row=no?1:0;return choice.take(lp::Confirm);}
        return false;
    }
    struct PanelChoice{int row{-1},delta{};bool back{};};
    PanelChoice desktopPage(const lp::Config& config,int width,int height,const std::string& heading,
                            const std::vector<std::string>& rows,int& cursor,std::string_view hint,std::uint32_t input){
        const bool portrait=config.orientation=="portrait";
        const float w=portrait?240.f:427.f,h=portrait?427.f:240.f;
        scale=std::min(width/w,height/h);offsetX=(width-w*scale)*.5f;offsetY=(height-h*scale)*.5f;
        drawList=ImGui::GetBackgroundDrawList();allowInput=true;
        drawList->AddRectFilled({0,0},{float(width),float(height)},IM_COL32_BLACK);
        drawList->PushClipRect(point(0,0),point(w,h),true);mapBackdrop(w,h);
        const float x=portrait?10.f:65.f,ww=w-2*x;
        panel({x,10,ww,h-39});text({x+8,16,ww-16,22},heading,14,IM_COL32_WHITE,true);
        const int visible=std::max(1,int((h-93)/17));
        if(!rows.empty())cursor=lp::MenuNavigation::wrap(cursor+bool(input&8)-bool(input&4),static_cast<int>(rows.size()));
        const int first=std::clamp(cursor-visible+1,0,std::max(0,int(rows.size())-visible));
        PanelChoice choice;
        const int delta=bool(input&2)-bool(input&1);
        if(!rows.empty()&&(delta||input&(lp::Confirm|lp::Attack)))choice={cursor,delta,false};
        for(int i=first;i<int(rows.size())&&i<first+visible;i++){
            Box hit{x+9,43+17.f*(i-first),ww-18,16};
            if(button(hit,rows[i],i==cursor)){cursor=i;choice={i,0,false};}
        }
        text({x+10,h-63,ww-20,31},std::string(hint),10);
        if((input&lp::Back)||framedButton({w-53,h-26,49,22},lp::tr("Back")))choice={-1,0,true};
        drawList->PopClipRect();return choice;
    }
    void outlined(float x,float y,const std::string& value,float size,ImU32 color=IM_COL32_WHITE){
        auto origin=point(x,y);origin.x=std::round(origin.x);origin.y=std::round(origin.y);
        // Fill the stroke at framebuffer-pixel intervals. Eight logical-pixel
        // offsets become overlaid, visibly separate glyphs at large scales.
        int radius=std::clamp(static_cast<int>(std::lround(scale*.55f)),1,4);
        for(int dy=-radius;dy<=radius;++dy)for(int dx=-radius;dx<=radius;++dx)
            if(dx*dx+dy*dy<=radius*radius+1)
                drawList->AddText(dialogueFont(),size*scale,{origin.x+dx,origin.y+dy},IM_COL32_BLACK,value.c_str());
        drawList->AddText(dialogueFont(),size*scale,origin,color,value.c_str());
    }
    void selectorMessage(float center,const std::string& content){
        const float x=center-109.5f,y=154;
        image(frame,{x,y,219,32},{0,0,219,32},272,272);
        image(frame,{x,y+32,219,16},{0,16,219,16},272,272);
        image(frame,{x,y+48,219,32},{0,16,219,32},272,272);
        image(avatar,{x+4,y+8,64,64},{0,0,64,64},128,128);
        text({x+70,y+7,144,69},content,12);
    }
    bool button(Box box,const std::string& label,bool selected=false,bool enabled=true){
        bool over=hovered(box);if(selected||over){drawList->AddRectFilled(point(box.x,box.y),point(box.x+box.w,box.y+box.h),IM_COL32(255,155,20,45));
            drawList->AddLine(point(box.x,box.y+box.h),point(box.x+box.w,box.y+box.h),IM_COL32(245,60,20,255),scale);}
        text({box.x+3,box.y+1,box.w-6,box.h-2},label,11,enabled?IM_COL32_WHITE:IM_COL32(135,135,135,255));
        return allowInput&&enabled&&over&&ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    }
    lp::PauseAction pauseOverlay(lp::PauseNavigation& pause,const lp::Campaign& game,const lp::Json& texts,
                                 const lp::Config& config,int mission,int width,int height,bool online){
        bool portrait=config.orientation=="portrait";float w=portrait?240.f:427.f,h=portrait?427.f:240.f;
        scale=std::min(width/w,height/h);offsetX=(width-w*scale)*.5f;offsetY=(height-h*scale)*.5f;
        drawList=ImGui::GetBackgroundDrawList();allowInput=true;
        drawList->PushClipRect(point(0,0),point(w,h),true);
        auto action=pause.take(!online);
        if(pause.ending.open){
            if(confirmDialog(w,h,pause.ending,online?lp::tr("Leave the online match and return to the title?"):lp::tr("End this mission and return to the title?"),
                             lp::tr("Return to Title"),lp::tr("Cancel")))action=lp::PauseAction::Exit;
        }else if(pause.info){
            Box box{(w-218)/2,(h-110)/2,218,110};panel(box);
                auto content=game.duel.enabled?lp::tr("Gather more points than your rival."):lp::uiFormat("Goal: %s",lp::missionBriefing(texts,lp::missionId(mission)).goal.c_str());
                text({box.x+12,box.y+14,194,58},content,12);
                if(button({box.x+112,box.y+72,96,23},lp::tr("Back")))pause.info=false;
        }else{
            const float x=(w-128)/2,y=h/2-49;
            constexpr int rows[]{106,120,15,30,135};
            for(int i=0;i<5;++i){
                Box box{x,y+i*17,118,14};bool enabled=i!=0||!online;
                if(pause.row==i)image(logo,{x-16,box.y,15,14},{240,14.f*(int(ImGui::GetTime()*10)%4),15,14},256,256);
                image(labels,box,{pause.row==i?128.f:0.f,static_cast<float>(rows[i]),118,14},246,256,enabled?IM_COL32_WHITE:IM_COL32(145,145,145,255));
                if(enabled&&hovered(box)&&ImGui::IsMouseClicked(0)){pause.row=i;pause.pending=lp::Confirm;action=pause.take(!online);}
            }
            Box resume{w-83,h-23,79,18};
            drawList->AddRectFilled(point(resume.x,resume.y),point(resume.x+resume.w,resume.y+resume.h),IM_COL32(15,17,20,220));
            if(button(resume,lp::tr("Resume")))action=lp::PauseAction::Resume;
        }
        drawList->PopClipRect();return action;
    }
    using OverlayAction=lp::ResultAction;
    void duelResultArt(const lp::Campaign& game,int viewer,float w,float h,bool portrait,double elapsed){
        // Helpetc.DrawReslut uses a centered 240x240 composition in landscape.
        const float x=(w-240)*.5f,y=portrait?69.f:0.f;
        mapBackdrop(w,h);
        image(frame,{x+95,y,50,15},{0,186,50,15},272,272);
        const int count=std::clamp(static_cast<int>(elapsed*10),0,20);
        for(int row=0;row<2;row++){
            const float top=y+44+94*row;
            for(int strip=0;strip<4;strip++)
                image(frame,{x+10,top+16*strip,219,16},{0,strip==0?0.f:strip==3?32.f:16.f,219,16},272,272);
            image(labels,{x+14,y+49+94*row,63,14},{0,165.f+15*row,63,14},246,256);
            const int actor=row?1-viewer:viewer,total=std::max(0,game.duel.points[actor]);
            int points=static_cast<int>(static_cast<long long>(total)*count/20);
            const float scoreY=y+74+93*row;
            int digit=0;
            do{
                image(logo,{x+135-9.f*digit,scoreY,9,9},{141.f+10*(points%10),124.f+9*row,10,9},256,256);
                points/=10;++digit;
            }while(points);
            image(logo,{x+154,scoreY+1,50,9},{142,164,50,9},256,256);
            if(count==20){
                const float markY=y+87+94*row;
                if(game.duel.winner<0)image(labels,{x+98,markY,46,15},{82,180,46,15},246,256);
                else if(game.duel.winner==actor)image(labels,{x+106,markY,30,15},{128,165,30,15},246,256);
                else image(labels,{x+100,markY,41,15},{128,180,41,15},246,256);
            }
        }
    }
    OverlayAction overlay(const lp::Campaign& game,const lp::Json& texts,const lp::Config& config,int mission,int localActor,bool hostControls,int width,int height,bool interactive=true,bool classicResults=false,bool splitScreen=false){
        bool portrait=config.orientation=="portrait";float w=portrait?240.f:427.f,h=portrait?427.f:240.f;
        scale=std::min(width/w,height/h);offsetX=(width-w*scale)*.5f;offsetY=(height-h*scale)*.5f;drawList=ImGui::GetBackgroundDrawList();allowInput=interactive;
        drawList->PushClipRect(point(0,0),point(w,h),true);OverlayAction action=OverlayAction::None;
        bool canNext=!game.duel.enabled&&game.phase==lp::CampaignPhase::Success&&mission<36;
        const bool team=game.coop&&!game.duel.enabled;
        if(lp::ResultNavigation::active(game.phase)){
            if(!allowInput)results.pending=0;
            action=classicResults&&game.phase==lp::CampaignPhase::Success?results.takeStory(hostControls,team,game.coopDebrief):
                team?results.takeCoop(hostControls,game.coopDebrief):classicResults?results.takeCampaign():results.take(hostControls,canNext);
        }
        if(game.phase==lp::CampaignPhase::Dialogue){
            syncMessage(game);
            const auto radio=lp::RadioDialogueLayout::forOrientation(config.orientation);
            constexpr float radioWidth=lp::RadioDialogueLayout::width;
            const float x=static_cast<float>(radio.x),y=static_cast<float>(radio.y);
            const double now=ImGui::GetTime();
            using RadioPhase=lp::DialoguePresentation::Phase;
            const auto phase=message.phase(now);
            if(phase==RadioPhase::Alert){
                image(logo,{(w-55.f)*.5f,(h-18.f)*.5f,55,18},{0,231,55,18},256,256,IM_COL32(255,255,255,message.alpha(now)));
                drawList->PopClipRect();return action;
            }
            if(phase==RadioPhase::Opening||phase==RadioPhase::Closing){
                const float half=static_cast<float>(message.foldHeight(now)),mid=static_cast<float>(radio.foldY);
                image(frame,{x,mid-half,radioWidth,half},{0,0,radioWidth,half},272,272);
                image(frame,{x,mid,radioWidth,half},{0,48-half,radioWidth,half},272,272);
                drawList->PopClipRect();return action;
            }
            // The original radio panel uses three authored strips, not the
            // tiled mission-select border. Portrait's final strip overlaps by
            // two pixels; the landscape rotation places it directly below.
            image(frame,{x,y,radioWidth,32},{0,0,radioWidth,32},272,272);
            image(frame,{x,y+32,radioWidth,16},{0,16,radioWidth,16},272,272);
            image(frame,{x,y+(portrait?46.f:48.f),radioWidth,32},{0,16,radioWidth,32},272,272);
            int face=game.dialogueFaces.empty()?-1:game.dialogueFaces.front();
            if(face>=0)image(avatar,{static_cast<float>(radio.faceX),static_cast<float>(radio.faceY),64,64},{64.f*(face%2),64.f*(face/2),64,64},128,128);
            const float textX=static_cast<float>(radio.textLeft(face>=0)),textY=static_cast<float>(radio.textY);
            const float textWidth=static_cast<float>(radio.textWidth(face>=0));
            layoutMessage(textWidth);
            auto shown=message.current().substr(0,message.visible(ImGui::GetTime()));
            // Wrap the complete page once, then reveal it. Prefix-dependent
            // wrapping/shrinking makes already displayed words jump around.
            auto topLeft=point(textX,textY),bottomRight=point(textX+textWidth,textY+lp::RadioDialogueLayout::lines*lp::RadioDialogueLayout::lineHeight);
            ImVec4 clip(topLeft.x,topLeft.y,bottomRight.x,bottomRight.y);size_t start=0;int row=0;
            while(start<shown.size()){auto end=shown.find('\n',start);if(end==std::string::npos)end=shown.size();
                drawList->AddText(dialogueFont(),12*scale,point(textX,textY+lp::RadioDialogueLayout::lineHeight*static_cast<float>(row++)),IM_COL32_WHITE,shown.data()+start,shown.data()+end,0,&clip);start=end+1;}
            Box confirm{x+radioWidth-48,y+82,48,22};
            if(framedButton(confirm,lp::tr("OK"),message.visible(now)==message.current().size()))message.confirm(now);
        }else if(game.duel.enabled){
            const double now=ImGui::GetTime();
            if(duelResultStarted<0)duelResultStarted=now;
            duelResultArt(game,std::clamp(localActor,0,1),w,h,portrait,now-duelResultStarted);
            const float x=(w-240)*.5f,y=portrait?306.f:h-25.f;
            if(framedButton({x+10,y,splitScreen?112.f:82.f,22},splitScreen?lp::tr("Back to Local Play"):lp::tr("OK"),results.row==0)){
                results.row=0;action=OverlayAction::Confirm;
            }
            if(hostControls&&framedButton({x+137,y,92,22},lp::tr("Rematch"),results.row==1)){
                results.row=1;action=OverlayAction::Retry;
            }
        }else if(classicResults){
            const bool success=game.phase==lp::CampaignPhase::Success;
            const float center=w/2,top=portrait?146.f:62.f;
            if(!results.debrief){
                if(!success)drawList->AddRectFilled(point(0,0),point(w,h),IM_COL32(0,0,0,72));
                for(float x=0;x<w;x+=6)drawList->AddRectFilled(point(x,0),point(x+1,h),IM_COL32(235,235,235,success?42:portrait?128:50));
                for(float y=0;y<h;y+=6)drawList->AddRectFilled(point(0,y),point(w,y+1),IM_COL32(235,235,235,success?42:portrait?50:128));
                const float artY=success?0.f:15.f;
                for(float x=0;x<w;x+=52){float n=std::min(52.f,w-x);image(scoreArt,{x,top-5,n,15},{0,artY,n,15},240,238);}
                image(scoreArt,{center-68.5f,top-5,137,15},{53,artY,137,15},240,238);
                auto score=lp::missionResult(game);constexpr const char* ranks[]{"-","C","B","A","S"};
                std::array labels{lp::tr("Time:"),team?lp::tr("Team kills:"):lp::tr("Enemies:"),team?lp::tr("Team damage:"):lp::tr("Damage:"),team?lp::tr("Team score:"):lp::tr("Score:"),team?lp::tr("Team rank:"):lp::tr("Rating:")};
                const auto teamDamage=static_cast<long long>(game.damageTaken)+(team?game.actor(1).damageTaken:0);
                std::array values{std::to_string(int(game.seconds)),std::to_string(game.kills),std::to_string(teamDamage),std::to_string(score.score)+"/100",std::string(ranks[score.rank])+" Rank"};
                for(int i=0;i<(success?5:3);i++){auto color=i==3?IM_COL32(0,174,239,255):i==4?IM_COL32(255,70,60,255):IM_COL32_WHITE;
                    outlined(center-64,top+20+14*i,labels[i],12,color);
                    outlined(center+32-dialogueFont()->CalcTextSizeA(12,FLT_MAX,0,values[i].c_str()).x,top+20+14*i,values[i],12,color);}
                float promptY=top+106;
                if(team){auto personal=lp::uiFormat("Your kills: %d  |  Partner: %d",game.actor(localActor).personalKills,game.actor(1-localActor).personalKills);
                    outlined(center-dialogueFont()->CalcTextSizeA(11,FLT_MAX,0,personal.c_str()).x/2,promptY-12,personal,11);promptY+=9;}
                Box prompt{center-72.5f,promptY,145,13};
                if(!success&&(!team||hostControls)){image(frame,prompt,{0,174,145,13},272,272);
                    if(allowInput&&hovered(prompt)&&ImGui::IsMouseClicked(0)){if(team)action=OverlayAction::Debrief;else {results.pending=lp::Confirm;results.takeCampaign();}}}
                else if(!success)outlined(center-46,promptY,lp::tr("Waiting for host"),11);
            }else{
                mapBackdrop(w,h);
                storyBlock(w,h,lp::resultNarrative(texts,lp::missionId(mission),success));
                if(!success&&(!team||hostControls)){
                    if(framedButton({w-53,2,50,24},lp::tr("Next"),results.row==0))action=OverlayAction::Confirm;
                    if(framedButton({w-53,h-26,50,24},lp::tr("Retry"),results.row==1))action=OverlayAction::Retry;
                }else if(!success)outlined(center-46,h-21,lp::tr("Waiting for host"),11);
            }
            if(success){
                if(hostControls){
                    const std::array labels{lp::tr("Next"),lp::tr("Retry"),lp::tr("End")};
                    const auto enabled=allowInput;
                    allowInput=enabled&&!results.ending.open;
                    for(int i=0;i<3;++i)
                        if(framedButton({center-94+i*64,h-29,60,24},labels[i],i==results.row))action=results.storyChoice(i,team);
                    allowInput=enabled;
                    if(results.ending.open&&confirmDialog(w,h,results.ending,lp::tr("Return to Area Select?"),lp::tr("Yes"),lp::tr("No")))
                        action=OverlayAction::End;
                }else outlined(center-46,h-21,lp::tr("Waiting for host"),11);
            }
        }else{
            drawList->AddRectFilled(point(0,0),point(w,h),IM_COL32(0,0,0,155));Box box{10,16,w-20,h-36};panel(box);
            const char* title=game.phase==lp::CampaignPhase::Success?lp::tr("MISSION COMPLETE"):lp::tr("MISSION FAILED");
            text({20,25,w-40,25},title,16,IM_COL32(255,220,70,255),true);
            std::string summary,narrative;
            {auto result=lp::missionResult(game);constexpr const char* ranks[]{"-","C","B","A","S"};
                summary=lp::uiFormat("Score: %d / 100    Rank: %s",result.score,ranks[result.rank])+"\n"+
                    lp::uiFormat("Mission time: %.1f seconds",game.seconds)+"\n"+lp::uiFormat("Enemies defeated: %d",game.kills)+"\n"+
                    lp::uiFormat("Data Posts activated: %d",game.activePosts());
                narrative=lp::resultNarrative(texts,lp::missionId(mission),game.phase==lp::CampaignPhase::Success);}
            text(portrait?Box{22,65,w-44,100}:Box{22,65,180,95},summary,12);
            if(!narrative.empty())text(portrait?Box{22,178,w-44,h-248}:Box{218,65,w-242,h-127},narrative,11);
            float bw=(w-52)/3,y=h-49;
            if(button({20,y,bw,23},lp::tr("OK"),results.row==0)){results.row=0;action=OverlayAction::Confirm;}
            if(button({26+bw,y,bw,23},lp::tr("Retry mission"),results.row==1,hostControls)){results.row=1;action=OverlayAction::Retry;}
            if(canNext&&button({32+2*bw,y,bw,23},lp::tr("Continue"),results.row==2,hostControls)){results.row=2;action=OverlayAction::Next;}
        }
        drawList->PopClipRect();return action;
    }
    Action draw(const lp::Json& texts,const lp::Json& progress,lp::Config& config,const std::string& /*profile*/,int& chapter,int& mission,int width,int height,bool interactive=true,const std::string& localStatus={},const std::array<int,6>* hostRanks=nullptr,bool localVersus=false){
        allowInput=interactive;if(!interactive)pending=0;
        bool portrait=config.orientation=="portrait";float w=portrait?240.f:427.f,h=portrait?427.f:240.f;
        scale=std::min(width/w,height/h);offsetX=(width-w*scale)*.5f;offsetY=(height-h*scale)*.5f;imageDraws=0;
        drawList=ImGui::GetBackgroundDrawList();drawList->AddRectFilled(ImVec2(0,0),ImVec2(static_cast<float>(width),static_cast<float>(height)),IM_COL32_BLACK);
        drawList->PushClipRect(point(0,0),point(w,h),true);
        const auto previousPage=navigation.page;
        const int previousTitle=navigation.title;
        auto action=navigation.input(std::exchange(pending,0),chapter,stage,mission,progress,config);
        auto activate=[&](std::uint32_t keys){auto next=navigation.input(keys,chapter,stage,mission,progress,config);if(next!=Action::None)action=next;};
        auto page=navigation.page;
        const bool titleDialog=page==Page::Quit||page==Page::MissionReset||page==Page::MissionResetDone;
        if(page==Page::Areas||page==Page::Missions||page==Page::Briefing)mapBackdrop(w,h);
        else if(page!=Page::Title&&!titleDialog)image(background,{0,0,w,h},{0,0,w,h},427,427);
        float left=portrait?10.f:14.f,leftW=portrait?220.f:196.f;
        Box detail=portrait?Box{10,284,220,116}:Box{222,36,191,180};briefingAvailable=detail.h*scale;
        auto description=[&](const std::string& content,bool face=true){panel(detail);float indent=face&&portrait?64.f:0.f;
            if(face)image(avatar,{detail.x+5,detail.y+8,56,56},{0,0,64,64},128,128);
            auto box=Box{detail.x+8+indent,detail.y+8,detail.w-16-indent,detail.h-16};
            if(face&&!portrait){box.y+=64;box.h-=64;}text(box,content,12);};
        if(page==Page::Title||titleDialog){
            // SceneMG.selectModeDraw: centered 240x240 title composition.
            float titleX=(w-240)/2,titleY=(h-240)/2;
            const auto titleArt=demasteredTitle?demasteredTitle:logo;
            image(titleArt,{titleX,titleY+12,240,120},{0,0,240,120},256,256);
            image(titleArt,{titleX+121,titleY+100,demasteredTitle?107.f:105.f,13},{0,187,demasteredTitle?107.f:105.f,13},256,256);
            image(logo,{titleX+75,h-9,90,7},{56,247,90,7},256,256);
            if(titleDialog){
                titleSlideStarted=-1;
                Box box{(w-219)/2,(h-160)/2,219,160};panel(box);
                std::string prompt=page==Page::Quit?lp::menuDescription(texts,"RC_FILES.jar!/ID_APP_END_DIALOG.rc",lp::tr("Would you like to quit the game?")):
                    page==Page::MissionReset?lp::tr("Reset this profile's single-player mission unlocks and ranks?"):
                    lp::tr("Mission progress has been reset.");
                const auto first=prompt.find_first_not_of(" \n\r\t");
                if(first!=std::string::npos)prompt.erase(0,first);
                text({box.x+10,box.y+63,box.w-20,35},prompt,12,IM_COL32_WHITE,true);
                const bool done=page==Page::MissionResetDone;
                for(int i=0;i<(done?1:2);++i){
                    const float rowY=box.y+110+16*i;
                    if(navigation.row==i||done)image(logo,{w/2-28,rowY,15,14},{240,14.f*(int(ImGui::GetTime()*10)%4),15,14},256,256);
                    text({w/2-7,rowY,62,16},done?lp::tr("OK"):i?lp::tr("No"):lp::tr("Yes"),12);
                    if(allowInput&&hovered({w/2-30,rowY,89,16})&&ImGui::IsMouseClicked(0)){navigation.row=i;activate(lp::Confirm);}
                }
                if(framedButton({w-51,h-24,49,22},lp::tr("Back")))activate(lp::Back);
                drawList->PopClipRect();return action;
            }
            const char* names[]{lp::tr("GAME START"),lp::tr("ONLINE PLAY"),lp::tr("OPTIONS"),lp::tr("HELP"),lp::tr("MISSION RESET"),lp::tr("EXIT")};
            float y=titleY+123;
            image(frame,{titleX+8,titleY+125,8,10},{154,220,8,10},272,272);
            image(frame,{titleX+224,titleY+125,8,10},{162,220,8,10},272,272);
            if(allowInput&&ImGui::IsMouseClicked(0)){if(hovered({titleX, y-5,55,35}))activate(1);if(hovered({titleX+185,y-5,55,35}))activate(2);}
            const char* originals[]{"GAME START","ONLINE PLAY","OPTIONS","HELP","MISSION RESET","EXIT"};
            constexpr int labelRows[]{0,6,1,2,3,9},labelX[]{71,61,91,100,61,104};
            const auto now=ImGui::GetTime();
            if(previousPage!=Page::Title)titleSlideStarted=-1;
            if(previousTitle!=navigation.title){
                titleSlideFrom=previousTitle;titleSlideTo=navigation.title;
                titleSlideDirection=lp::MenuNavigation::wrap(navigation.title-previousTitle,lp::MenuNavigation::titleCount)==1?1:-1;
                titleSlideStarted=now;
            }
            int labelIndex=navigation.title;float shift=0;bool selected=true;
            constexpr double slideSeconds=.20;
            if(titleSlideStarted>=0&&titleSlideTo==navigation.title&&now-titleSlideStarted<slideSeconds){
                const float t=static_cast<float>((now-titleSlideStarted)/slideSeconds);
                const bool outgoing=t<.5f;
                labelIndex=outgoing?titleSlideFrom:titleSlideTo;
                shift=titleSlideDirection*60.f*(outgoing?-2*t:2*(1-t));selected=false;
            }
            if(labelIndex==5||std::string_view(names[labelIndex])==originals[labelIndex]){
                float labelHeight=labelIndex==1?15.f:14.f;
                image(labels,{titleX+labelX[labelIndex]+shift,y,118,labelHeight},
                      {selected?128.f:0.f,15.f*labelRows[labelIndex],118,labelHeight},246,256);
                if(labelIndex==1&&selected)++multiplayerSelectedDraws;
            }else text({titleX+60+shift,y,120,18},names[labelIndex],12,IM_COL32_WHITE,true);
            if(allowInput&&hovered({titleX+60,y,120,20})&&ImGui::IsMouseClicked(0))activate(lp::Confirm);
            // Original m1/m6/m2/m3/m8 description frame, not a desktop sidebar.
            panel({titleX+11,titleY+155,219,70});
            const char* descriptions[]{lp::tr("Play objective-based missions."),lp::tr("Points Duel, campaign co-op, Training and Records."),lp::tr("Change game settings."),lp::tr("View controls and gameplay help."),lp::tr("Reset single-player mission unlocks and ranks."),lp::tr("Close Lost Planet SH.")};
            const char* resources[]{"RC_FILES.jar!/m1.rc",nullptr,"RC_FILES.jar!/m2.rc","RC_FILES.jar!/m3.rc",nullptr,nullptr};
            auto content=resources[navigation.title]?lp::menuDescription(texts,resources[navigation.title],descriptions[navigation.title]):std::string(descriptions[navigation.title]);
            text({titleX+19,titleY+164,203,51},content,12);
        }else if(page==Page::Briefing){
            auto id=lp::MissionId{chapter,stage};auto briefing=lp::missionBriefing(texts,id);
            storyBlock(w,h,lp::missionDetail(texts,id),briefing.title,lp::uiFormat("Goal: %s",briefing.goal.c_str()));
            if(allowInput){if(framedButton({w-63,h-26,60,24},lp::tr("Start"),true))activate(lp::Confirm);}
            else text({(w-160)/2,h-24,160,18},lp::tr("Waiting for host"),12,IM_COL32_WHITE,true);
        }else if(page==Page::Areas||page==Page::Missions){
            if(page==Page::Areas){const float center=w/2;
                Box preview{center-75,56,160,80},prev{center-112,105,23,29},next{center+94,105,23,29};
                image(previews[chapter-1],preview,{0,0,160,80},160,80);
                image(frame,{center-46,10,92,15},{0,159,92,15},272,272);
                text({center-110,43,220,17},lp::uiFormat("AREA-0%d",chapter),12,IM_COL32_WHITE,true);
                if((static_cast<int>(ImGui::GetTime()*10)&2)||hovered(prev)||hovered(next)){
                    image(frame,{center-112,114,8,10},{154,220,8,10},272,272);
                    image(frame,{center+104,114,8,10},{162,220,8,10},272,272);
                }
                if(allowInput&&ImGui::IsMouseClicked(0)){
                    if(hovered(prev))activate(1);else if(hovered(next))activate(2);else if(hovered(preview))activate(lp::Confirm);
                }
                selectorMessage(center,lp::areaDescription(texts,chapter));
            }else{
                auto id=lp::MissionId{chapter,stage};auto briefing=lp::missionBriefing(texts,id);
                float middle=w/2;
                image(frame,{middle-49,8,98,15},{0,144,98,15},272,272);
                text({middle-110,41,220,17},lp::uiFormat("MISSION-0%d",stage),12,IM_COL32_WHITE,true);
                text({middle-110,56,220,16},briefing.title,12,IM_COL32_WHITE,true);
                int count=lp::chapterMissionCounts[chapter-1];float cell=38,x=middle-cell*count*.5f;
                int tick=static_cast<int>(ImGui::GetTime()*10);
                if(tick!=staticFrame){staticFrame=tick;for(int i=0;i<count;i++){
                    auto noise=(std::uint32_t(tick)*747796405u+std::uint32_t(i)*2891336453u);noise^=noise>>16;
                    staticTiles[i]=(staticTiles[i]+1+int(noise%3))&3;
                }}
                for(int i=1;i<=count;i++){
                    bool available=hostRanks?(*hostRanks)[i-1]>=0:lp::missionAvailable(progress,config.testing,{chapter,i});Box icon{x+(i-1)*cell,72,35,27};
                    auto src=available?Box{32.f*(i-1),24.f*(chapter-1),32,24}:Box{32.f*(4+staticTiles[i-1]),0,32,24};
                    image(missions,{icon.x+2,icon.y+2,32,24},src,256,228);
                    drawList->AddRect(point(icon.x,icon.y),point(icon.x+icon.w,icon.y+icon.h),stage==i?IM_COL32(80,255,50,255):IM_COL32(130,130,130,255),0,0,scale);
                    int rank=hostRanks?(*hostRanks)[i-1]:lp::displayedRank(progress,config.testing,{chapter,i});if(available&&rank)image(missions,{icon.x+19,icon.y+16,15,10},{15.f*(4-rank),218,15,10},256,228);
                    if(allowInput&&hovered(icon)&&ImGui::IsMouseClicked(0)){if(stage==i)activate(lp::Confirm);else stage=i;}
                }
                text({middle-115,114,230,38},lp::uiFormat("Goal: %s",briefing.goal.c_str()),12);
                selectorMessage(middle,briefing.message);
                if(allowInput&&hovered({middle-109.5f,154,219,80})&&ImGui::IsMouseClicked(0))activate(lp::Confirm);
            }
        }else if(page==Page::LocalCoop){
            Box waiting{(w-220)/2,(h-62)/2,220,62};panel(waiting);
            text({waiting.x+9,waiting.y+10,202,18},localVersus?lp::tr("Points Duel (Local)"):lp::tr("Campaign Co-op (Local)"),12,IM_COL32_WHITE,true);
            text({waiting.x+9,waiting.y+29,202,27},localStatus.empty()?lp::tr("Starting private local co-op..."):localStatus,10,IM_COL32_WHITE,true);
        }else if(page==Page::Online||page==Page::Options||page==Page::Advanced){
            panel({left,14,leftW,32});text({left+8,22,leftW-16,20},page==Page::Online?lp::tr("MULTIPLAYER"):page==Page::Advanced?lp::tr("Advanced settings"):lp::tr("OPTIONS"),12,IM_COL32_WHITE,true);
            std::vector<std::string> labels;
            if(page==Page::Online)labels={lp::tr("Points Duel"),lp::tr("Points Duel (Local)"),lp::tr("Campaign Co-op (Online)"),lp::tr("Campaign Co-op (Local)"),lp::tr("Connection settings"),lp::tr("TRAINING"),lp::tr("RECORDS")};
            else if(page==Page::Options)labels={lp::uiFormat("Music: %d",config.musicVolume),lp::uiFormat("Effects: %d",config.effectsVolume),lp::uiFormat("Mute: %s",config.muteAudio?lp::tr("On"):lp::tr("Off")),
                lp::uiFormat("Display FPS: %s",config.fps==0?lp::tr("Unlimited"):std::to_string(config.fps).c_str()),lp::uiFormat("VSync: %s",config.vsync?lp::tr("On"):lp::tr("Off")),
                lp::uiFormat("Input: %s",config.input.value("device",std::string("keyboard"))=="keyboard"?lp::tr("Keyboard"):lp::tr("Controller")),
                lp::uiFormat("Control Type: %s",config.input.value("controlScheme",std::string("A")).c_str()),lp::tr("Advanced settings"),lp::tr("Back")};
            else labels={lp::uiFormat("FOV (default 56): %d",static_cast<int>(config.fieldOfView)),lp::uiFormat("Internal Render Scale: %dx",config.renderScale),
                lp::uiFormat("MSAA: %s",config.msaa?(std::to_string(config.msaa)+"x").c_str():lp::tr("Off")),lp::uiFormat("Output sharpening: %d",config.sharpenStrength),
                lp::uiFormat("World textures: %s",config.textureFilter=="nearest"?lp::tr("Nearest"):lp::tr("Bilinear")),lp::uiFormat("HUD filtering: %s",config.hudFilter=="nearest"?lp::tr("Nearest"):lp::tr("Linear")),
                lp::uiFormat("Vibration: %s",config.input.value("vibration",true)?lp::tr("On"):lp::tr("Off")),lp::uiFormat("Vibration strength: %d",config.input.value("vibrationStrength",100)),
                lp::uiFormat("Orientation: %s",config.orientation=="portrait"?lp::tr("Portrait"):config.orientation=="landscape-right"?lp::tr("Right"):lp::tr("Left")),lp::tr("Back")};
            float rowHeight=page==Page::Online?22.f:16.f;panel({left,52,leftW,rowHeight*labels.size()+16});
            for(int i=0;i<static_cast<int>(labels.size());i++)if(button({left+8,60+i*rowHeight,leftW-16,rowHeight},labels[i],navigation.row==i)){navigation.row=i;activate(lp::Confirm);}
            if(page==Page::Online){const char* descriptions[]{lp::tr("Two-player Points Duel. Set up a direct-IP host or join connection, then start the match."),lp::tr("Start a private Points Duel on this PC. The second window opens automatically."),lp::tr("Two-player campaign. Connect using direct IP, then the host selects the shared mission."),lp::tr("Start a private match on this PC. The current window hosts and the other profile opens automatically."),lp::tr("Host/join address, server status, reconnect and local two-profile tests."),lp::tr("Practice the arena against the CPU rival."),lp::tr("View local Versus and co-op match history.")};description(descriptions[navigation.row]);}
            else description(lp::tr("Use Up/Down to choose an option and Left/Right to change it. Changes are saved for this profile. F1 or L3 + R3 opens desktop tools."),false);
        }
        if(page!=Page::Title&&allowInput&&button({4,h-22,65,18},lp::tr("Back")))activate(lp::Back);


        drawList->PopClipRect();return action;
    }
};
