#pragma once
#include <algorithm>
#include <cstdint>
#include <stdexcept>

namespace lp {
struct RenderPlan {int width{},height{},scale{1},samples{};std::uint64_t bytes{};};
inline std::uint64_t renderBytes(int width,int height,int outputWidth,int outputHeight,int samples){
    auto pixels=static_cast<std::uint64_t>(width)*height;
    // Color/depth + resolved color, separable filter intermediates. Conservative
    // four-byte depth estimate; driver allocation is checked as well.
    return pixels*(samples?8ULL*samples+4:8)+
        (width!=outputWidth||height!=outputHeight?4ULL*outputWidth*(height+outputHeight):0);
}
inline RenderPlan renderPlan(int width,int height,int scale,int samples,int maximum,int maxSamples,std::uint64_t budget=0){
    if(width<1||height<1||maximum<1)throw std::runtime_error("Invalid render dimensions/GPU limits");
    scale=std::clamp(scale,1,4);if(samples!=2&&samples!=4&&samples!=8)samples=0;
    while(samples>maxSamples)samples/=2;if(samples==1)samples=0;
    for(int level=scale;level>=1;level--){
        if(static_cast<std::int64_t>(width)*level>maximum||static_cast<std::int64_t>(height)*level>maximum)continue;
        auto bytes=renderBytes(width*level,height*level,width,height,samples);
        if(budget&&bytes>budget)continue;return {width*level,height*level,level,samples,bytes};
    }
    throw std::runtime_error("Output framebuffer exceeds GPU dimensions or available VRAM");
}
}
