#pragma once
#include "texture_pack.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace lp {
struct HudRect {float x{},y{},width{},height{};};
struct HudQuad {HudRect source,destination;double rotation{};int atlas{};int opacity{255};bool timerDigit{};};
struct HudLayout {
    float logicalWidth{},logicalHeight{},scale{},ox{},oy{};
    HudLayout(float width,float height,bool portrait,bool fill=false)
        :logicalWidth(portrait?240.f:427.f),logicalHeight(portrait?427.f:240.f),
         scale(std::min(width/logicalWidth,height/logicalHeight)),
         ox((width-logicalWidth*scale)/2),oy((height-logicalHeight*scale)/2){
        if(fill&&scale>0){logicalWidth=width/scale;logicalHeight=height/scale;ox=oy=0;}
    }
    std::array<float,2> radarCenter()const{
        return {ox+(logicalWidth-43)*scale,oy+44*scale};
    }
};
// The source row has shaded strokes and touches another row of digits.
// Isolate each time glyph with an extruded border so linear sampling cannot
// pick up neighboring art. Keep the mask and proportions of replacements.
inline TextureImage timerDigitImage(const TextureImage& atlas,std::array<int,2> logical){
    if(atlas.width<=0||atlas.height<=0||logical[0]<172||logical[1]<182)return {};
    const int width=std::max(1,int(std::lround(10.*atlas.width/logical[0])));
    const int height=std::max(1,int(std::lround(9.*atlas.height/logical[1])));
    const int stride=width+2;
    TextureImage result{10*stride,height+2,std::vector<unsigned char>(size_t(10*stride)*(height+2)*4,255)};
    for(int digit=0;digit<10;++digit)for(int y=-1;y<=height;++y)for(int x=-1;x<=width;++x){
        const auto sx=std::min(atlas.width-1,int((72+digit*10+(std::clamp(x,0,width-1)+.5)*10/width)*atlas.width/logical[0]));
        const auto sy=std::min(atlas.height-1,int((173+(std::clamp(y,0,height-1)+.5)*9/height)*atlas.height/logical[1]));
        result.pixels[(size_t(y+1)*result.width+digit*stride+x+1)*4+3]=atlas.pixels[(size_t(sy)*atlas.width+sx)*4+3];
    }
    return result;
}
// The 72x72 radar tile includes transparent margins and rotating compass
// ticks. Contacts belong inside the 54-pixel inner disk, not the full tile.
inline float radarContactRadius(float atlasScale,float dotRadius){return std::max(0.f,27*atlasScale-dotRadius);}
inline int radarEnemyMarker(int type){
    switch(type){
    case 10:case 14:case 15:case 30:return 177;
    case 11:case 12:case 16:case 20:case 21:case 22:case 23:case 31:return 170;
    default:return -1;
    }
}
// Mgr3d.DrawConpane's original enemy gauge, upright in desktop orientations.
inline std::vector<HudQuad> bossHudAtlasPlan(int health,int maximum,float width,float height,bool portrait,bool fill=false){
    const auto [lw,lh,s,ox,oy]=HudLayout(width,height,portrait,fill);
    if(!(s>0)||maximum<=0)return {};
    const float x=(width-224*s)/2,y=oy+(lh-(portrait?31:14))*s;
    std::vector<HudQuad> result{{{0,56,224,11},{x,y,224*s,11*s}}};
    if(health>0){auto fill=static_cast<float>(std::max(1LL,170LL*std::min(health,maximum)/maximum));
        result.push_back({{52,47,fill,7},{x+52*s,y+2*s,fill*s,7*s}});}
    return result;
}
// Mgr3d.DrawConpane: the 16x17 aim sprite is anchored eight pixels
// above/left of the projected aim point (not centered at half its height).
// Dimensions here are original logical texels, never replacement image sizes.
inline std::optional<HudQuad> hudAimQuad(float cx,float cy,float scale,bool red,int atlasWidth=240,int atlasHeight=238){
    if(!std::isfinite(cx)||!std::isfinite(cy)||!std::isfinite(scale)||scale<=0||atlasWidth<(red?218:202)||atlasHeight<115)return {};
    return HudQuad{{red?202.f:186.f,98,16,17},{cx-8*scale,cy-8*scale,16*scale,17*scale}};
}
inline std::optional<HudQuad> hudMagazineQuad(float cx,float cy,float scale,int loaded,int capacity,int atlasWidth=240,int atlasHeight=238){
    if(!std::isfinite(cx)||!std::isfinite(cy)||!std::isfinite(scale)||scale<=0||capacity<=0)return {};
    loaded=std::clamp(loaded,0,capacity);
    int frame=loaded==capacity?10:loaded==0?0:1+static_cast<int>(9LL*loaded/capacity);
    constexpr int x[]{148,110,74,184,148,110,74,184,148,110,74};
    constexpr int y[]{161,161,161,149,149,149,149,137,137,137,137};
    if(x[frame]+37>atlasWidth||y[frame]+12>atlasHeight)return {};
    return HudQuad{{static_cast<float>(x[frame]),static_cast<float>(y[frame]),37,12},{cx-18*scale,cy+14*scale,37*scale,12*scale}};
}
inline std::array<std::array<float,2>,4> hudQuadCorners(const HudQuad& quad){
    auto d=quad.destination;float cx=d.x+d.width/2,cy=d.y+d.height/2;
    std::array<std::array<float,2>,4> points{{{d.x,d.y},{d.x+d.width,d.y},{d.x+d.width,d.y+d.height},{d.x,d.y+d.height}}};
    for(auto& point:points){double x=point[0]-cx,y=point[1]-cy;
        point={cx+static_cast<float>(x*std::cos(quad.rotation)-y*std::sin(quad.rotation)),cy+static_cast<float>(x*std::sin(quad.rotation)+y*std::cos(quad.rotation))};}
    return points;
}
struct HudStatus {
    int health{},maximumHealth{1000},heat{},weapon{-1},ammunition{},grenades{};
    bool mounted{};std::array<int,2> arms{};
    int previousHealth{},damageFramesLeft{};
    bool heatHighlighted{};
    int secondaryWeapon{-1},secondaryAmmunition{};
    int groundWeapon{-1},groundAmmunition{};
};
// HUD timers count original 100-ms frames, independent of display cadence.
inline int hudFramesLeft(int tick,int eventTick,int duration){
    if(eventTick<0||eventTick>tick||duration<=0)return 0;
    int elapsed=std::max(0,tick-1)/3-std::max(0,eventTick-1)/3;
    return std::max(0,duration-elapsed);
}
struct PartnerHudStatus {int health{},maximum{1000},heat{},previousHealth{},damageFramesLeft{};};
inline std::vector<HudQuad> partnerHudPlan(PartnerHudStatus status,float width,float height,bool portrait){
    const float lw=portrait?240.f:427.f,lh=portrait?427.f:240.f;
    float s=std::min(width/lw,height/lh),ox=(width-lw*s)/2,oy=(height-lh*s)/2;
    if(!(s>0)||!std::isfinite(s))return {};
    std::vector<HudQuad> result;
    auto add=[&](float sx,float sy,float sw,float sh,float x,float y,int atlas=3){
        if(sw>0)result.push_back({{sx,sy,sw,sh},{ox+x*s,oy+y*s,sw*s,sh*s},0,atlas});};
    constexpr float x=8,lifeY=38,heatY=50;
    add(0,0,90,10,x,lifeY);
    int maximum=std::max(1,status.maximum),health=std::clamp(status.health,0,maximum);
    int old=std::clamp(status.previousHealth,health,maximum),frames=std::clamp(status.damageFramesLeft,0,12);
    const int fill=static_cast<int>(66LL*health/maximum);
    const int trail=static_cast<int>(66LL*(health+(old-health)*static_cast<long long>(frames)/12)/maximum);
    if(trail>fill)add(0,29,static_cast<float>(trail),6,x+21,lifeY+1);
    add(0,23,static_cast<float>(fill),6,x+21,lifeY+1);
    add(0,10,90,13,x,heatY);
    int heat=std::clamp(status.heat/1000,0,9999),place=0;
    do{add(static_cast<float>(72+10*(heat%10)),173,10,9,x+89-11*(++place),heatY+2,0);heat/=10;}while(heat);
    return result;
}
// Mgr3d.DrawConpane / _registerConpaneNumber atlas coordinates. Layout is
// upright and output-independent; phone framebuffer rotation is not emulated.
inline std::vector<HudQuad> hudAtlasPlan(const HudStatus& status,float width,float height,bool portrait,int atlasWidth=240,int atlasHeight=238,double cameraYaw=0,int compactWidth=128,int compactHeight=64,bool fill=false){
    std::vector<HudQuad> result;
    if(!(width>0&&height>0)||!std::isfinite(width)||!std::isfinite(height)||atlasWidth<=0||atlasHeight<=0)return result;
    const auto [logicalWidth,logicalHeight,scale,ox,oy]=HudLayout(width,height,portrait,fill);
    auto add=[&](float sx,float sy,float sw,float sh,float x,float y,float dw=-1,float dh=-1,int atlas=0){
        if(sw<=0||sh<=0)return;if(dw<0)dw=sw;if(dh<0)dh=sh;
        // The edited English atlas has cropped edge rows. Clip source and
        // destination together, exactly as the original image draw would.
        float left=std::max(0.f,-sx),top=std::max(0.f,-sy),right=std::min(sw,(atlas==2?compactWidth:atlasWidth)-sx),bottom=std::min(sh,(atlas==2?compactHeight:atlasHeight)-sy);
        if(right<=left||bottom<=top)return;
        result.push_back({{sx+left,sy+top,right-left,bottom-top},
            {ox+(x+dw*left/sw)*scale,oy+(y+dh*top/sh)*scale,dw*(right-left)/sw*scale,dh*(bottom-top)/sh*scale},0,atlas});
    };
    auto digits=[&](int value,float right,float y,int row=173){
        auto remaining=static_cast<unsigned>(std::clamp(value,0,99999999));int place=0;
        do {int digit=remaining%10;add(72+10*digit,static_cast<float>(row),10,9,right-11*(++place)+1,y);remaining/=10;}while(remaining);
    };
    add(0,108,90,9,8,8);
    int maxLife=std::max(1,status.maximumHealth),life=std::clamp(status.health,0,maxLife);
    int filled=static_cast<int>(66LL*life/maxLife);
    int former=std::clamp(status.previousHealth,0,maxLife),remaining=std::clamp(status.damageFramesLeft,0,12);
    if(former>life&&remaining>0){
        int trailing=life+static_cast<int>((former-life)*static_cast<long long>(remaining)/12);
        int trailWidth=static_cast<int>(66LL*trailing/maxLife);
        if(trailWidth>filled)add(174,127,static_cast<float>(trailWidth),6,29,9);
    }
    add(91,127,static_cast<float>(filled),6,29,9);
    int heat=std::max(0,status.heat/1000),figures=1;for(int n=heat;n>=10;n/=10)++figures;
    float heatWidth=std::max(90,40+figures*11+4);
    add(0,92,40,16,8,19);add(40,92,50,16,48,19,heatWidth-40,16);
    digits(heat,8+heatWidth-2,24,status.heatHighlighted?182:heat<100?191:173);
    constexpr std::array<int,5> iconX{185,193,148,148,222},iconY{161,200,200,215,137};
    constexpr std::array<int,5> labelX{147,0,74,74,0},labelY{230,221,221,203,230};
    auto weapon=[&](int type,int ammo,bool left,bool preview=false){
        if(type<0||type>4)return;
        float x=left?(preview?18:10):logicalWidth-(preview?110:102),y=logicalHeight-(preview?96:43);
        add(left?89:90,left?67:97,96,30,x,y);
        add(static_cast<float>(iconX[type]),static_cast<float>(iconY[type]),45,15,x+(left?(type==4?27:2):50),y+3);
        add(static_cast<float>(labelX[type]),static_cast<float>(labelY[type]),left?75.f:74.f,9,x+(left?20:1),y+21);
        if(ammo<0)add(224,54,20,9,x+(left?54:22),y+9);
        else digits(ammo,x+(left?83:42),y+9);
    };
    if(status.mounted){weapon(1,status.arms[0],false);weapon(1,status.arms[1],true);}
    else {
        if(status.groundWeapon>=0){
            const int type=status.groundWeapon;
            weapon(type,type==2||type==3||status.groundAmmunition==1000?-1:status.groundAmmunition,type==4,true);
        }
        if(int type=status.secondaryWeapon;type>=0&&type<4){
            // Draw behind the active panel as in DrawConpane. Icons, text and
            // small digits come from the dedicated conpane3 artwork.
            constexpr int iconLeft[]{63,95,63,95},iconTop[]{0,11,33,0},labelTop[]{42,0,35,28};
            float x=logicalWidth-73,y=logicalHeight-65;
            add(90,97,95,29,x,y,67,21);
            add(iconLeft[type],iconTop[type],32,11,x+34,y+3,-1,-1,2);
            add(0,labelTop[type],53,7,x+1,y+15,-1,-1,2);
            auto value=static_cast<unsigned>(std::clamp(type>=2?status.heat/20000:status.secondaryAmmunition,0,9999));
            int place=0;do{add(7*(value%10),49,7,7,x+28-8*(++place),y+7,-1,-1,2);value/=10;}while(value);
        }
        weapon(status.weapon,status.weapon==2||status.weapon==3?status.heat/20000:status.ammunition,false);
        weapon(4,status.grenades,true);
    }
    size_t beforeRadar=result.size();add(0,149,72,72,logicalWidth-79,8);
    if(result.size()>beforeRadar&&std::isfinite(cameraYaw))result.back().rotation=cameraYaw;
    return result;
}
struct DuelHudStatus {
    int localPoints{},rivalPoints{},seconds{},localPosts{},rivalPosts{};
    int comboCount{},comboFrames{},bonus{},bonusFramesLeft{};
};
inline std::vector<HudQuad> timerHudAtlasPlan(int seconds,float width,float height,bool portrait,
                                             std::array<int,2> base={240,238},std::array<int,2> time={256,256},bool fill=false){
    const auto [logicalWidth,logicalHeight,scale,ox,oy]=HudLayout(width,height,portrait,fill);
    if(!(scale>0)||!std::isfinite(scale)||time[0]<196||time[1]<=231)return {};
    const float x=fill?std::max(99.f,(logicalWidth-50)/2):portrait?99.f:(logicalWidth-50)/2,y=20;
    const float tileHeight=static_cast<float>(std::min(15,time[1]-231));
    std::vector<HudQuad> result{{{146,231,50,tileHeight},{ox+x*scale,oy+y*scale,50*scale,tileHeight*scale},0,1}};
    seconds=std::clamp(seconds,0,9999);
    int place=0;do{int sx=72+10*(seconds%10);
        if(base[0]>=sx+10&&base[1]>=182)result.push_back({{static_cast<float>(sx),173,10,9},
            {ox+(x+47-11*(++place))*scale,oy+(y+3)*scale,10*scale,9*scale},0,0,255,true});
        else ++place;
        seconds/=10;
    }while(seconds);
    return result;
}
// Mgr3d.DrawConpane online graphics, using conpane.gif (0) and lp_00.gif
// (1) in a shared upright, output-independent layout.
inline std::vector<HudQuad> duelHudAtlasPlan(const DuelHudStatus& status,float width,float height,bool portrait,
                                           std::array<int,2> base={240,238},std::array<int,2> online={256,256},bool landscapeRight=false,bool fill=false){
    std::vector<HudQuad> result;
    if(!(width>0&&height>0)||!std::isfinite(width)||!std::isfinite(height))return result;
    const auto [logicalWidth,logicalHeight,scale,ox,oy]=HudLayout(width,height,portrait,fill);
    auto add=[&](int atlas,int sx,int sy,int sw,int sh,float x,float y,int destWidth=-1,int opacity=255){
        if(sw<=0||sh<=0||opacity<=0)return;
        auto dimensions=atlas?online:base;
        int availableWidth=std::min(sw,dimensions[0]-sx),availableHeight=std::min(sh,dimensions[1]-sy);
        if(availableWidth<=0||availableHeight<=0)return;
        const float projectedWidth=(destWidth<0?sw:destWidth)*static_cast<float>(availableWidth)/sw;
        result.push_back({{float(sx),float(sy),float(availableWidth),float(availableHeight)},
                          {ox+x*scale,oy+y*scale,projectedWidth*scale,availableHeight*scale},0,atlas,opacity});
    };
    auto digits=[&](int atlas,int value,int glyphX,int row,int spacing,int destWidth,float right,float y){
        int place=0;
        do{add(atlas,glyphX+10*(value%10),row,10,9,right-spacing*(++place)+1,y,destWidth);value/=10;}while(value>0);
    };
    const auto local=std::clamp(status.localPoints,0,999999),rival=std::clamp(status.rivalPoints,0,999999);
    const auto denominator=std::max(1000LL,static_cast<long long>(std::max(0,status.localPoints))+std::max(0,status.rivalPoints));
    const int localWidth=static_cast<int>(132LL*std::max(0,status.localPoints)/denominator),
              rivalWidth=static_cast<int>(132LL*std::max(0,status.rivalPoints)/denominator);
    add(1,0,124,140,24,7,40);
    add(1,0,149,localWidth,4,12,58);
    add(1,0,211,rivalWidth,4,144-rivalWidth,58);
    digits(1,local,141,124,9,9,64,47);digits(1,rival,141,133,9,9,143,47);
    for(auto tile:timerHudAtlasPlan(status.seconds,width,height,portrait,base,online,fill))result.push_back(tile);
    int localPosts=std::clamp(status.localPosts,0,8),rivalPosts=std::clamp(status.rivalPosts,0,8-localPosts);
    float iconX=logicalWidth-12-7*(localPosts+rivalPosts);
    for(int i=0;i<localPosts+rivalPosts;i++)add(1,i<localPosts?241:248,56,5,16,iconX+7*i,82);
    // Mgr3d.DrawConpane / _registerConpaneNumber 19 and 20. Each HUD
    // draws only its viewer's chain; the award starts on the scoring tick.
    const float centerShift=(logicalWidth-(portrait?240.f:427.f))/2;
    const float labelX=centerShift+(portrait?87.f:landscapeRight?188.f:186.f),labelY=portrait?70.f:landscapeRight?44.f:43.f;
    auto comboNumber=[&](int value,float right,float y,int alpha,bool plus){
        int count=0;value=std::clamp(value,0,9999);
        do{add(1,136+12*(value%10),153,12,11,right-12*(++count)+1,y,-1,alpha);value/=10;}while(value);
        if(plus)add(1,124,153,11,11,right-12*(++count)+1,y,-1,alpha);
    };
    if(status.comboCount>1){
        add(1,141,142,54,11,labelX,labelY);
        comboNumber(status.comboCount,centerShift+(portrait?85.f:landscapeRight?185.f:184.f),portrait?70.f:landscapeRight?43.f:44.f,255,false);
        if(status.comboFrames>0){
            const int elapsed=82*std::clamp(status.comboFrames,0,70)/70;
            const float barX=centerShift+(portrait?65.f:landscapeRight?172.f:171.f);
            add(1,0,elapsed<67?153:157,84-elapsed,4,
                barX+(landscapeRight&&!portrait?(elapsed+1)/2:elapsed/2),portrait?83.f:landscapeRight?59.f:57.f);
        }
    }else if(status.bonus>0&&status.bonusFramesLeft>0){
        const int alpha=255-255*(41-std::clamp(status.bonusFramesLeft,1,40))/40;
        add(1,195,142,54,11,labelX,labelY,-1,alpha);
        comboNumber(status.bonus,centerShift+(portrait?146.f:landscapeRight?240.f:235.f),portrait?83.f:landscapeRight?56.f:59.f,alpha,true);
    }
    return result;
}
}
