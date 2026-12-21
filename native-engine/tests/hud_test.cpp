#include "hud_atlas.hpp"
#include "camera.hpp"
#include <iostream>
#include <stdexcept>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){try{
    lp::TextureImage source{480,476,std::vector<unsigned char>(480*476*4,0)};
    source.pixels[(346*480+144)*4+3]=213;
    auto digits=lp::timerDigitImage(source,{240,238});
    check(digits.width==220&&digits.height==20&&digits.pixels[0]==255&&digits.pixels[3]==213&&digits.pixels[7]==213,
        "Timer digit lost its mask or sampled outside its padded cell");
    for(bool portrait:{false,true}){
        float w=portrait?480:854,h=portrait?854:480;
        auto gauges=lp::partnerHudPlan({500,1000,1201000,1000,12},w,h,portrait);
        check(gauges.size()==8&&gauges[0].atlas==3&&gauges[0].destination.y==76&&gauges[3].destination.y==100,"Partner HUD not below local gauges");
        check(gauges[1].source.y==29&&gauges[1].source.width==66&&gauges[2].source.y==23&&gauges[2].source.width==33,"Partner damage trail/fill geometry differs");
        check(gauges[4].source.x==82&&gauges[5].source.x==72&&gauges[6].source.x==92&&gauges[7].source.x==82&&gauges[7].destination.x==106,"Partner T-ENG digits differ");
        auto down=lp::partnerHudPlan({0,1000,0},w,h,portrait);check(down.size()==3&&down.back().source.x==72,"Empty partner life or zero heat rendered incorrectly");
    }
    check(lp::radarContactRadius(2,6)==48&&lp::radarContactRadius(1,30)==0,"Radar contact includes compass padding");
    check(lp::radarEnemyMarker(10)==177&&lp::radarEnemyMarker(20)==170&&lp::radarEnemyMarker(13)<0,"Radar uses original small/large enemy atlas cells");
    for(bool portrait:{false,true})for(auto dims:{std::array{450.f,507.f},std::array{901.f,253.f}}){
        lp::HudStatus status{1000,1000,500000,0,140,3};
        const auto [w,h]=dims;const lp::HudLayout fill(w,h,portrait,true);
        const auto [cx,cy]=fill.radarCenter();
        const auto plan=lp::hudAtlasPlan(status,w,h,portrait,240,238,0,128,64,true);
        const auto& radar=plan.back().destination;
        auto near=[](float a,float b){return std::abs(a-b)<.01f;};
        check(near(cx,w-43*fill.scale)&&near(cy,44*fill.scale)&&
            near(cx,radar.x+radar.width/2)&&near(cy,radar.y+radar.height/2),"Fill radar artwork/markers do not share the top-right anchor");
        check(near(plan.front().destination.y,8*fill.scale),"Fill life meter did not move to the pane's top");
        check(std::any_of(plan.begin(),plan.end(),[&](const auto& q){return near(q.destination.y,h-43*fill.scale);}),"Fill weapon HUD did not move to the pane's bottom");
        auto timer=lp::timerHudAtlasPlan(54,w,h,portrait,{240,238},{256,256},true);
        check(near(timer.front().destination.y,20*fill.scale),"Fill timer did not move to the pane's top");
    }
    auto boss=lp::bossHudAtlasPlan(5100,8000,854,480,false);
    check(boss.size()==2&&boss[0].source.y==56&&boss[0].destination.y==452&&boss[0].destination.width==448&&boss[1].source.width==108,"Original bottom boss gauge or integer fill changed");
    check(lp::bossHudAtlasPlan(0,8000,480,854,true).size()==1,"Empty boss gauge retained a fill");
    for(bool red:{false,true})for(float scale:{.5f,1.f,2.f,4.f}){
        auto aim=lp::hudAimQuad(427,240,scale,red);
        check(aim&&aim->source.x==(red?202:186)&&aim->source.y==98&&aim->source.width==16&&aim->source.height==17,"Original neutral/red reticle source changed");
        check(aim->destination.x==427-8*scale&&aim->destination.y==240-8*scale&&aim->destination.width==16*scale&&aim->destination.height==17*scale,"Original reticle anchor/output scale changed");
    }
    check(!lp::hudAimQuad(0,0,0,false)&&!lp::hudAimQuad(NAN,0,1,false)&&!lp::hudAimQuad(0,0,1,true,217,238)&&!lp::hudAimQuad(0,0,1,false,240,114),"Invalid reticle geometry or atlas accepted");
    auto empty=lp::hudMagazineQuad(200,100,2,0,20),half=lp::hudMagazineQuad(200,100,2,10,20),full=lp::hudMagazineQuad(200,100,2,20,20);
    check(empty&&half&&full&&empty->source.x==148&&empty->source.y==161&&half->source.x==110&&half->source.y==149&&
        full->source.x==74&&full->source.y==137&&full->destination.x==164&&full->destination.y==128,"Reticle magazine artwork or anchor differs");
    lp::HudStatus status{1000,1000,200000,0,300,10};
    auto plan=lp::hudAtlasPlan(status,854,480,false);
    check(plan.size()>15,"Original HUD atlas is missing functional panels/numbers");
    check(plan[0].source.x==0&&plan[0].source.y==108&&plan[0].destination.x==16&&plan[0].destination.width==180,"Original LIFE panel source/output scale changed");
    check(plan[1].source.x==91&&plan[1].source.width==66&&plan[1].destination.width==132,"Original integer health fill changed");
    for(bool portrait:{false,true}){
        auto two=status;two.secondaryWeapon=0;two.secondaryAmmunition=277;two.weapon=2;two.groundWeapon=1;two.groundAmmunition=8;
        auto layout=lp::hudAtlasPlan(two,portrait?480:854,portrait?854:480,portrait);
        auto icon=std::find_if(layout.begin(),layout.end(),[](const auto& q){return q.atlas==2&&q.source.width==32;});
        auto panel=[](const auto& q){return q.atlas==0&&q.source.width==96&&q.source.y==97;};
        auto preview=std::find_if(layout.begin(),layout.end(),panel);
        check(preview!=layout.end()&&icon!=layout.end(),"Pickup or holstered preview missing");
        auto main=std::find_if(preview+1,layout.end(),panel);
        check(main!=layout.end()&&preview->destination.y<icon->destination.y&&icon->destination.y<main->destination.y,"Weapon preview order differs from the original");
        check(std::count_if(layout.begin(),layout.end(),[](const auto& q){return q.atlas==2&&q.source.y==49;})==3,"Holstered ammunition digits missing");
    }
    status.health=500;plan=lp::hudAtlasPlan(status,854,480,false);check(plan[1].source.width==33,"Half-health bar is not proportional");
    {
        lp::HudStatus hit{500,1000,85000,0,300,10};
        hit.previousHealth=1000;hit.heatHighlighted=true;
        for(bool portrait:{false,true})for(int frame=0;frame<=12;frame++){
            hit.damageFramesLeft=lp::hudFramesLeft(1+frame*3,1,12);
            auto quads=lp::hudAtlasPlan(hit,portrait?480.f:854.f,portrait?854.f:480.f,portrait);
            if(frame<12){
                int trail=66*(500+500*(12-frame)/12)/1000;
                check(quads[1].source.x==174&&quads[1].source.y==127&&quads[1].source.width==trail&&quads[2].source.x==91&&quads[2].source.width==33,
                    "LIFE trail timing, atlas origin or layering changed");
            }else check(quads[1].source.x==91,"Expired LIFE damage trail still draws");
            int heatDigits=static_cast<int>(std::count_if(quads.begin(),quads.end(),[](auto quad){return quad.source.y==182;}));
            check(heatDigits==2,"Yellow collection digits lost priority over low T-ENG digits");
        }
        check(lp::hudFramesLeft(15,1,5)==1&&lp::hudFramesLeft(16,1,5)==0&&
              lp::hudFramesLeft(1,-1,5)==0&&lp::hudFramesLeft(1,2,5)==0,"T-ENG flash is not five source frames");
    }
    for(bool portrait:{false,true})for(int width:{240,480,854,1080,1920,2560})for(int height:{240,480,854,1440})for(int health:{0,500,1000,2000}){
        status.health=health;status.heat=2147483647;status.grenades=99999999;
        auto quads=lp::hudAtlasPlan(status,static_cast<float>(width),static_cast<float>(height),portrait);
        for(auto q:quads){check(q.source.x>=0&&q.source.y>=0&&q.source.x+q.source.width<=240.001f&&q.source.y+q.source.height<=238.001f,"HUD source samples beyond cropped English atlas");
            check(q.destination.x>=-.001f&&q.destination.y>=-.001f&&q.destination.x+q.destination.width<=width+.001f&&q.destination.y+q.destination.height<=height+.001f,"HUD spills outside output-relative layout");}
    }
    for(int type=-1;type<=4;type++){status.weapon=type;status.mounted=false;check(!lp::hudAtlasPlan(status,480,854,true).empty(),"Weapon selection lost HUD");}
    status.mounted=true;status.arms={5,0};check(lp::hudAtlasPlan(status,854,480,false).size()>10,"Suit resources did not use independent arm counts");
    check(lp::hudAtlasPlan(status,0,480,false).empty(),"Zero-size output generated HUD geometry");
    for(bool portrait:{false,true}){
        float width=portrait?480:854,height=portrait?854:480;
        for(auto points:{std::pair{0,0},{300,200},{700,600},{100000000,0},{0,100000000}}){
            auto quads=lp::duelHudAtlasPlan({points.first,points.second,90,2,3},width,height,portrait);
            auto count=[&](int atlas,int row){return std::count_if(quads.begin(),quads.end(),[&](auto q){return q.atlas==atlas&&q.source.y==row;});};
            check(!quads.empty()&&quads[0].source.width==140&&quads[0].source.y==124&&quads[0].atlas==1&&count(1,231)==1&&count(0,173)==2&&count(1,56)==5,
                  "Duel HUD lost the original score, time, or post artwork");
            long long denominator=std::max(1000LL,static_cast<long long>(points.first)+points.second);
            int drawnLocal=0,drawnRival=0,blueIcons=0,redIcons=0;
            for(const auto& quad:quads){
                if(quad.source.y==149)drawnLocal=static_cast<int>(quad.source.width);
                if(quad.source.y==211)drawnRival=static_cast<int>(quad.source.width);
                if(quad.source.y==56){if(quad.source.x==241)++blueIcons;else if(quad.source.x==248)++redIcons;}
                const auto& d=quad.destination;
                check(d.x>=0&&d.y>=0&&d.x+d.width<=width+.001f&&d.y+d.height<=height+.001f,"Versus HUD overflows the viewport");
            }
            check(drawnLocal==132LL*points.first/denominator&&drawnRival==132LL*points.second/denominator&&blueIcons==2&&redIcons==3,
                  "Score bar normalization or blue/red post counts changed");
        }
    }
    for(int orientation=0;orientation<3;orientation++){
        const bool portrait=orientation==0,right=orientation==2;
        const float width=portrait?240.f:427.f,height=portrait?427.f:240.f;
        lp::DuelHudStatus duel{};duel.comboCount=2;duel.comboFrames=1;
        auto plan=[&](){return lp::duelHudAtlasPlan(duel,width,height,portrait,{240,238},{256,256},right);};
        auto find=[](const auto& quads,int x,int y){return std::find_if(quads.begin(),quads.end(),[&](auto q){return q.atlas==1&&q.source.x==x&&q.source.y==y;});};
        auto active=plan();auto label=find(active,141,142),bar=find(active,0,153);
        check(label!=active.end()&&label->destination.x==(portrait?87:right?188:186)&&label->opacity==255&&
            bar!=active.end()&&bar->source.width==83&&find(active,160,153)!=active.end(),"Missing combo label, count or original full countdown bar");
        duel.comboFrames=70;auto expiredBar=plan();auto red=find(expiredBar,0,157);
        check(red!=expiredBar.end()&&red->source.width==2,"Combo countdown did not turn red and shrink");
        duel.comboCount=0;duel.bonus=60;
        for(int elapsed:{0,1,20,39,40}){
            duel.bonusFramesLeft=lp::hudFramesLeft(3+elapsed*3,3,40);
            auto bonus=plan();auto award=find(bonus,195,142),plus=find(bonus,124,153);
            check(find(bonus,141,142)==bonus.end(),"Settled combo retained its old label");
            if(elapsed<39)check(award!=bonus.end()&&plus!=bonus.end()&&award->opacity==255-255*(elapsed+1)/40&&plus->opacity==award->opacity,
                "Bonus sprite and numeric glyphs do not use the same 40-frame fade");
            else check(award==bonus.end()&&plus==bonus.end(),"Expired combo award still draws");
        }
    }
    for(double yaw:{-3.141592653589793,-1.570796326794897,0.,1.570796326794897,3.141592653589793}){
        auto radar=lp::hudAtlasPlan(status,854,480,false,240,238,yaw).back();auto corners=lp::hudQuadCorners(radar);
        double cx=radar.destination.x+radar.destination.width/2,cy=radar.destination.y+radar.destination.height/2;
        auto north=lp::radarOffset({},yaw,{0,0,-3072});
        check(north&&std::abs(((corners[0][0]+corners[1][0])/2-cx)/72-(*north)[0])<1e-5&&std::abs(((corners[0][1]+corners[1][1])/2-cy)/72-(*north)[1])<1e-5,"Compass rotation disagrees with camera-relative contact basis");
    }
    std::cout<<"Recovered atlas sources, health/heat/ammunition, cropped English edges and portrait/landscape output-independent HUD passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
