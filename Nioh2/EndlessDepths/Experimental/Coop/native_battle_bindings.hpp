#pragma once
#include <windows.h>
#include <cmath>
#include "native_scaling.hpp"
namespace endless::coop {
// Only call from the game update thread, after verifying the 1.28.08 signatures.
class NativeBattleBindings {
 uintptr_t base;
 template<class T>T read(uintptr_t p)const{T v{};SIZE_T n=0;if(p>=65536)ReadProcessMemory(GetCurrentProcess(),(void*)p,&v,sizeof v,&n);return n==sizeof v?v:T{};}
 public:
 explicit NativeBattleBindings(uintptr_t module):base(module){}
 // Same completion conditions as Load::IsLoadEnd (9e26d0), without constructing
 // a temporary script VM. This is an actual loader barrier, not a sleep timer.
 bool assets_loaded()const{
  auto stage=read<uintptr_t>(base+0x1e19c80),loader=read<uintptr_t>(base+0x1cc5930);
  if(!stage||!loader)return false;
  if(!reinterpret_cast<bool(*)(uintptr_t)>(base+0x1136660)(stage)||
     !reinterpret_cast<bool(*)()>(base+0xc8c100)()||
      reinterpret_cast<bool(*)(uintptr_t)>(base+0x13d0ed0)(loader))return false;
  if(read<int>(stage+0x10)!=-1){auto bank=read<uintptr_t>(stage+0x18);
   if(!bank||!reinterpret_cast<uintptr_t(*)(uintptr_t,int)>(base+0x1134ac0)(bank,read<int>(bank+0x158)))return false;
  }
  return true;
 }
 // Ask the original game's factor functions with exactly the same argument
 // sources used by RecalculateStats; never use a guessed 2/3-player constant.
 bool compensation(uintptr_t stats,float& hp,float& ki)const{
  auto actor=read<uintptr_t>(stats),row=read<uintptr_t>(actor+0x1688);
  if(!actor||read<uintptr_t>(actor+0x270)!=stats||!row)return false;
  unsigned others=read<uint8_t>(stats+0x1839);bool special=read<uint8_t>(stats+0x183b)!=0;
  bool alternate=reinterpret_cast<bool(*)()>(base+0xa2ef40)();
  int difficulty=reinterpret_cast<int(*)()>(base+0x974820)();
  if(others>2||difficulty<0||difficulty>5)return false;
  using Factor=float(*)(uintptr_t,unsigned,bool,bool,int);
  hp=reinterpret_cast<Factor>(base+0x8d5b60)(row,others,special,alternate,difficulty);
  ki=reinterpret_cast<Factor>(base+0x8d5c20)(row,others,special,alternate,difficulty);
  return std::isfinite(hp)&&std::isfinite(ki)&&hp>0&&hp<=100&&ki>0&&ki<=100;
 }
};
}
