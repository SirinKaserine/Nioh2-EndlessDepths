#undef NDEBUG
#include <windows.h>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <map>
static uintptr_t base=0x200000000;
static wchar_t directory[32768]{};
static bool stop_requested=false,infinite=true;
static uintptr_t owner(){return 0x100000;}
static bool infinite_mode(){return infinite;}
static void event(const char*,int64_t=0,int64_t=0,int64_t=0){}
static std::map<uintptr_t,uint64_t> memory;
template<class T>T get(uintptr_t address){auto v=memory[address];T result{};memcpy(&result,&v,sizeof result);return result;}
#include "../Source/video_runtime.hpp"
int main(){
 VideoState state{};video_state=&state;video_enabled=true;
 auto m=owner()+0x3470;uintptr_t player=0x300000,stats=0x400000,motion=0x500000,action=0x600000,component=0x700000;
 memory[base+0x1e661d0]=player;memory[player+0x270]=stats;memory[stats]=player;
 memory[player+0x260]=component;memory[component+8]=motion;memory[motion+0x50]=player;memory[motion+0x58]=action;
 memory[owner()+0x21b8]=3;memory[stats+0x20]=7203;
 auto prep=[&]{memory[m+0x798]=uint64_t(-1);memory[owner()+0x33e3]=0;memory[action]=0;};
 auto fall=[&]{memory[action]=17;video_tick(true,m,0);};
 auto fight=[&]{memory[m+0x798]=1;memory[owner()+0x33e3]=1;memory[action]=0;video_tick(true,m,0);};
 prep();video_tick(false,m,0);video_tick(true,m,0);assert(!state.active&&state.run==0);
 for(int a:{0,12,199,41,1177}){memory[action]=a;video_tick(true,m,0);assert(!state.active);}
 memory[motion+0x50]=player+1;fall();assert(!state.active);memory[motion+0x50]=player;
 fall();assert(state.active&&state.run==1&&memory[m+0x798]==uint64_t(-1)&&!memory[owner()+0x33e3]);
 // Preparation flags persist throughout falling, landing and the spawn wait.
 for(int a:{17,18,1,12,199,0}){memory[action]=a;video_tick(true,m,0);assert(state.active&&state.run==1);}
 fight();assert(state.active&&state.run==1);
 for(int i=0;i<4;++i){memory[m+0x798]=i==3?uint64_t(-1):i;video_tick(true,m,i);assert(state.active&&state.run==1);}
 memory[m+0x798]=0;video_tick(true,m,4);assert(state.active&&state.run==1); // native next-set recycle
 memory[stats+0x10]=1;video_tick(true,m,4);assert(!state.active&&state.reason==1);
 memory[stats+0x10]=0;video_tick(true,m,0);assert(!state.active); // death fade
 prep();fall();assert(!state.active); // stale preparation flags cannot rearm
 video_preparation_reset();memory[stats+0x10]=1;video_tick(true,m,0);memory[stats+0x10]=0;prep();video_tick(true,m,0);
 fall();assert(state.active&&state.run==2);
 video_end(2);fall();assert(!state.active&&state.reason==2); // return during descent
 video_preparation_reset();prep();video_tick(true,m,0);fall();assert(state.active&&state.run==3);
 video_preparation_reset();assert(!state.active); // native return fallback
 prep();infinite=false;fall();fight();assert(!state.active&&state.run==3);
 infinite=true;prep();video_set_enabled(false);fall();assert(!state.active);
 video_set_enabled(true);fall();assert(state.active&&state.run==4);
 video_set_enabled(false);video_set_enabled(true);fall();fight();assert(!state.active);
 video_preparation_reset();prep();video_tick(true,m,0);fight();assert(state.active&&state.run==5);
 video_tick(false,m,0);assert(!state.active&&state.reason==3);
 assert((state.sequence&1)==0);
 puts("PASS ledge start before spawn, landing wait, cross-set, death/reset, travel mid-fall, finite exclusion, toggle, arena fallback");
}
