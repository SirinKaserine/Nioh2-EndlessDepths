#include "arena_safety.hpp"
#include <cassert>
#include <initializer_list>
#include <limits>
#include <cstdio>
using endless::ArenaPoint;
static const ArenaPoint pillars[]={{16814.59f,85.33f,13925.84f},{16088.82f,89.74f,14146.99f},{17179.53f,89.74f,13149.71f},{15268.71f,94.52f,14009.53f},{14910.96f,103.44f,13158.91f},{15279,98,12325},{16077,100,12036},{16734,93,12289}};
static const ArenaPoint trees[]={{15025,90,13728},{16554,101,12471},{17041,89,13772},{15275,87,12421}};
template<size_t N> void positions(const ArenaPoint (&props)[N],float radius){
 for(auto prop:props)for(int a=0;a<32;++a)for(float d:{0.f,radius*.5f,radius-.1f}){
  float angle=a*6.2831853f/32;ArenaPoint player{prop.x+std::cos(angle)*d,prop.y,prop.z+std::sin(angle)*d},target;
  assert(endless::avoid_arena_prop(player,prop,radius,target));
  assert(target.x>14800&&target.x<17300&&target.z>11900&&target.z<14300);
  for(auto other:props){float x=target.x-other.x,z=target.z-other.z;assert(x*x+z*z>radius*radius);}
 }
 for(auto prop:props){ArenaPoint out{};
  assert(!endless::avoid_arena_prop({20300,500,13300},prop,radius,out));
  assert(!endless::avoid_arena_prop({prop.x,prop.y+1201,prop.z},prop,radius,out));
  assert(!endless::avoid_arena_prop({16050,116,13150},prop,radius,out));
 }
}
int main(){positions(pillars,180);positions(trees,360);ArenaPoint out{};
 assert(!endless::avoid_arena_prop({0,0,0},{0,0,0},180,out));
 assert(!endless::avoid_arena_prop({NAN,100,13000},pillars[0],180,out));
 puts("All 12 prop positions and 1152 overlap samples passed");
}
