#pragma once
#include <cstdint>
#include <stdexcept>
namespace lp {
inline constexpr std::uint64_t javaRandomMask=(1ULL<<48)-1;
inline std::uint64_t javaRandomSeed(std::uint64_t seed){return (seed^0x5deece66dULL)&javaRandomMask;}
inline int javaNextInt(std::uint64_t& state,int bound){
    if(bound<=0)throw std::invalid_argument("Random bound must be positive");
    for(;;){state=(state*0x5deece66dULL+0xb)&javaRandomMask;auto bits=static_cast<std::uint32_t>(state>>17);
        if((bound&(bound-1))==0)return static_cast<int>((static_cast<std::uint64_t>(bound)*bits)>>31);
        auto value=bits%static_cast<std::uint32_t>(bound);
        // Java's rejection expression wraps signed int. Keep the C++ sum
        // unsigned before testing its sign bit: signed overflow is undefined.
        if(bits-value+static_cast<std::uint32_t>(bound)-1<0x80000000u)return static_cast<int>(value);
    }
}
}
