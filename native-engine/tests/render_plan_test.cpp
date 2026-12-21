#include "render_plan.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){try{
    for(int scale=1;scale<=4;scale++)for(int samples:{0,2,4,8}){
        auto plan=lp::renderPlan(854,480,scale,samples,16384,8);
        check(plan.width==854*scale&&plan.height==480*scale&&plan.scale==scale&&plan.samples==samples,"Render scale is not output-relative");
        check(plan.bytes==lp::renderBytes(plan.width,plan.height,854,480,samples),"Allocation estimate changed");
    }
    check(lp::renderPlan(1920,1080,4,8,4096,4).scale==2,"Texture/renderbuffer limit did not lower scale");
    check(lp::renderPlan(1920,1080,1,8,4096,4).samples==4,"MSAA limit ignored");
    auto budget=lp::renderBytes(854*2,480*2,854,480,4);
    check(lp::renderPlan(854,480,4,4,16384,8,budget).scale==2,"Available VRAM did not constrain allocation");
    bool rejected=false;try{lp::renderPlan(20000,1080,1,0,16384,8);}catch(const std::exception&){rejected=true;}check(rejected,"Oversized output accepted");
    std::cout<<"Output-relative scales, MSAA, dimension/VRAM fallbacks passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
