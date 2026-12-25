#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace endless::coop {
// Mirrors the verified 1.28.08 functions 8d5b60 (HP), 8d5c20 (Ki).
// `others` is the native argument (1 and >=2 are distinct), NOT total party size.
inline unsigned scaling_offset(bool ki,unsigned others,bool special,bool alternate){
 unsigned block=alternate?0:0x10;
 if(!others)return 0;
 return (ki?0x1b0:0x1a8)+block+(others>=2?2:0)+(special?4:0);
}
inline float scaling_factor(uint16_t percent,float difficulty_weight){
 auto excess=float(percent)*0.01f-1.0f;
 if(excess>0)excess=std::max(0.0f,excess*difficulty_weight);
 return excess+1.0f;
}
// Fixed solo targets must be multiplied once by their appropriate native
// compensation. Never derive a multiplier by dividing already-adjusted HP.
inline bool compensated_target(double solo,float multiplier,double& output){
 if(!std::isfinite(solo)||!std::isfinite(multiplier)||solo<=0||multiplier<=0||multiplier>100)return false;
 output=solo*multiplier;return std::isfinite(output)&&output<1e12;
}
}
