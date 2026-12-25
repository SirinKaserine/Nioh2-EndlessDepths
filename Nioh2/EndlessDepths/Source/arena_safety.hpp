#pragma once
#include <cmath>
namespace endless {
struct ArenaPoint {float x,y,z;};
// The infinite entrance uses cave 7600. Its boss floor is open toward this
// center; pillars and trees must keep their native positions for boss AI.
inline bool avoid_arena_prop(ArenaPoint player,ArenaPoint prop,float radius,ArenaPoint& target){
 if(!std::isfinite(player.x)||!std::isfinite(player.y)||!std::isfinite(player.z)||
    !std::isfinite(prop.x)||!std::isfinite(prop.y)||!std::isfinite(prop.z))return false;
 if(prop.x<14500||prop.x>17500||prop.z<11700||prop.z>14500||prop.y<60||prop.y>160)return false;
 float dx=player.x-prop.x,dz=player.z-prop.z;
 if(player.y<prop.y-100||player.y>prop.y+1200||dx*dx+dz*dz>=radius*radius)return false;
 float ix=16050-prop.x,iz=13150-prop.z,length=std::sqrt(ix*ix+iz*iz);
 if(length<600)return false;
 float step=radius+80;
 target={prop.x+ix*step/length,std::fmax(player.y,prop.y+45),prop.z+iz*step/length};
 return true;
}
}
