#include "core.hpp"
#include <iostream>
#include <stdexcept>
#include <limits>
void check(bool condition,const char* message) { if(!condition) throw std::runtime_error(message); }
int main() {
    try {
        constexpr double pi=3.141592653589793;
        check(std::abs(lp::interpolateAngle(179*pi/180,-179*pi/180,.5)-pi)<1e-9,"Angle interpolation took the long path through zero");
        check(lp::originalDecisionDistance({0,0,2000},{})==0&&lp::originalDecisionDistance({100,700,2000},{})==100,"Original PointDistance unexpectedly included Y/Z");
        check(std::abs(lp::originalDecisionDistance({1e10,0,0},{})-46340.95)<.01,"PointDistance did not retain Java's saturating squared float cast");
        for(int fps : {30,60,144,1000}) {
            lp::Clock clock; int ticks=0; double distance=0;
            for(int frame=0;frame<fps*10;++frame) {
                auto count=clock.advance(1.0/fps); ticks+=count;
                for(int i=0;i<count;++i) distance+=300.0*lp::tickSeconds;
            }
            check(ticks==300,"simulation depends on rendering FPS");
            check(std::abs(distance-3000)<0.001,"movement speed changed");
        }
        lp::Clock stalled;check(stalled.advance(.8,8)==8&&stalled.alpha()==1,"Long frame was not budgeted or interpolation extrapolated");
        check(stalled.advance(0,8)==8&&stalled.advance(0,8)==8&&stalled.advance(0,8)==0,"Bounded catch-up discarded elapsed gameplay time");
        bool invalidBudget=false;try{stalled.advance(0,0);}catch(const std::invalid_argument&){invalidBudget=true;}check(invalidBudget,"Invalid simulation budget accepted");
        lp::InputQueue input; input.submit(1);input.submit(0);input.submit(1);input.submit(0);
        check(input.consume().pressed==1,"first tap lost"); check(input.consume().pressed==1,"second tap lost");
        check(input.consume().pressed==0,"tap repeated");
        lp::Authority host; host.enemies[12]={12,100,50,false};
        check(host.apply({1,12,120}),"guest lethal hit rejected");
        check(host.kills==1&&host.score==50&&host.enemies[12].dead,"guest kill not finalized");
        check(!host.apply({1,12,120}),"duplicate hit accepted");
        check(!host.apply({2,11,120}),"stale instance accepted");
        lp::Player first, second; second.damage(1000); auto heat=first.teng;
        check(first.revive(second,true,350),"revive failed");
        check(second.health==1000&&second.teng==300&&first.teng==heat,"wrong revival resources");
        check(lp::javaAdd(std::numeric_limits<int>::max(),1)==std::numeric_limits<int>::min(),"Java overflow differs");
        auto rect=lp::letterbox(1920,1080,false);check(rect.width<=1920&&rect.height<=1080,"letterbox exceeds output");
        std::cout << "engine timing, buffered input, authority, revival and arithmetic passed\n";
        return 0;
    } catch(const std::exception& e) { std::cerr << e.what() << '\n';return 1; }
}
