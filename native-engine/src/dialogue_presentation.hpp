#pragma once
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace lp {
struct RadioDialogueLayout {
    int x,y,faceX,faceY,textX,textY,foldY;
    static constexpr int width=218,faceSize=64,lines=5,lineHeight=14;
    static constexpr RadioDialogueLayout forOrientation(std::string_view orientation){
        // Mgr3d.DrawTutorial2, scene 2. Landscape values are the upright
        // destination coordinates after the phone canvas and sprite flips.
        if(orientation=="portrait")return {11,84,17,92,81,88,122};
        if(orientation=="landscape-right")return {101,50,104,58,172,55,92};
        return {93,62,100,72,165,69,93};
    }
    constexpr int textLeft(bool portraitVisible)const{return portraitVisible?textX:x+8;}
    constexpr int textWidth(bool portraitVisible)const{return x+width-8-textLeft(portraitVisible);}
};
// Presentation only: never changes the authoritative simulation clock.
struct DialoguePresentation {
    enum class Phase {Alert,Opening,Text,Closing};
    static constexpr int alertFrames=12,foldFrames=4;
    std::string identity;size_t queueSize{},page{};double intro{},started{},closing=-1;bool revealed{},closeSent{};
    int lastAlert=-1;
    std::vector<std::string> pages;
    static int sourceFrame(double elapsed){return static_cast<int>(std::clamp(elapsed,0.,86400.)*10.+1e-8);}
    void sync(const std::string& text,size_t count,double now){
        if(identity==text&&queueSize==count)return;
        *this={};identity=text;queueSize=count;intro=now;started=now+(alertFrames+foldFrames)/10.;
    }
    Phase phase(double now)const{
        if(closing>=0)return Phase::Closing;
        const int frame=sourceFrame(now-intro);
        return frame<alertFrames?Phase::Alert:frame<alertFrames+foldFrames?Phase::Opening:Phase::Text;
    }
    int alpha(double now)const{constexpr int blink[]{255,200,150,100,50,0};return blink[sourceFrame(now-intro)%6];}
    int foldHeight(double now)const{
        return 4+6*(closing>=0?std::max(0,foldFrames-1-sourceFrame(now-closing)):
            std::clamp(sourceFrame(now-intro)-alertFrames,0,foldFrames-1));
    }
    bool takeAlert(double now){
        if(phase(now)!=Phase::Alert)return false;
        const int slot=sourceFrame(now-intro)/3;
        if(slot==lastAlert)return false;
        lastAlert=slot;return true;
    }
    const std::string& current()const{return pages.empty()?identity:pages[std::min(page,pages.size()-1)];}
    size_t visible(double now)const{
        const auto& text=current();if(revealed)return text.size();
        size_t end=0,count=static_cast<size_t>(std::max(0.,now-started)*10.);
        while(end<text.size()&&count){
            bool newline=text[end]=='\n';++end;
            while(end<text.size()&&(static_cast<unsigned char>(text[end])&0xc0)==0x80)++end;
            if(!newline)--count;
        }return end;
    }
    void confirm(double now){
        switch(phase(now)){
        case Phase::Alert:case Phase::Closing:return;
        case Phase::Opening:intro=now-(alertFrames+foldFrames)/10.;started=now;revealed=true;return;
        case Phase::Text:break;
        }
        if(visible(now)<current().size()){revealed=true;return;}
        if(page+1<pages.size()){++page;started=now;revealed=false;return;}
        closing=now;
    }
    bool takeClosed(double now){
        if(closing<0||closeSent||sourceFrame(now-closing)<foldFrames)return false;
        closeSent=true;return true;
    }
};
}
