#ifdef NDEBUG
#undef NDEBUG
#endif
#include "rules.hpp"
#include "mode_rules.hpp"
#include "pool_config.hpp"
#include <cassert>
#include <cstdio>
int main(){
 using M=endless::SessionMode;
 assert(endless::selected_mode(134)==M::Native);
 assert(endless::selected_mode(139)==M::Expedition);
 assert(endless::selected_mode(144)==M::Infinite);
 for(int floor=0;floor<150;++floor){
  assert(!endless::native_floor_valid(M::Native,floor));
  assert(endless::native_floor_valid(M::Infinite,floor)==(floor==134));
  assert(endless::native_floor_valid(M::Expedition,floor)==(floor>=134&&floor<=138));
 }
 assert(endless::display_floor(M::Expedition,134)==31);
 assert(endless::display_floor(M::Expedition,138)==35);
 assert(endless::refill(0,12)==4);assert(endless::refill(0,11)==3);assert(endless::refill(0,2)==1);assert(endless::refill(0,1)==1);assert(endless::refill(0,0)==0);assert(endless::refill(11,12)==12);assert(endless::refill(13,12)==13);
 std::mt19937 rng(42);std::vector<uint32_t> pool,history;for(unsigned i=1;i<=11;++i)pool.push_back(i);
 for(int batch=0;batch<10000;++batch){auto next=endless::draw(pool,history,3,10,rng);assert(next.size()==3);for(auto id:next){assert(std::find(history.begin(),history.end(),id)==history.end());endless::remember(history,id,10);}}
 // A death retains the most recently spawned boss; abandoned queued picks do not enter history.
 auto next=endless::draw(pool,history,3,10,rng);endless::remember(history,next[0],10);auto retry=endless::draw(pool,history,3,10,rng);assert(retry.size()==3&&retry[0]!=next[0]);
 assert(endless::draw(std::vector<uint32_t>{1,2},std::vector<uint32_t>{1,2},1,10,rng).empty());
 // Small selections must keep producing waves, including one boss repeated
 // across all three native slots and across restarts.
 for(unsigned count=1;count<=endless::boss_count;++count){
  std::vector<uint32_t> small;for(unsigned i=0;i<count;++i)small.push_back(endless::bosses[i].id);
  auto window=endless::repeat_window(count);assert(window==(count<=5?0:std::min<unsigned>(10,count-1)));
  history.clear();
  for(int n=0;n<100;++n){auto picks=endless::draw(small,history,3,window,rng);assert(picks.size()==3);
   assert(endless::map_batch(picks).valid);
   for(auto id:picks){auto start=history.size()>window?history.size()-window:0;
    assert(std::find(history.begin()+start,history.end(),id)==history.end());endless::remember(history,id,10);}}
 }
 assert(endless::double_low_hp(145608)&&endless::double_low_hp(159999));
 assert(!endless::double_low_hp(160000)&&!endless::double_low_hp(0)&&!endless::double_low_hp(345819));
 assert(endless::preset(0).size()==61&&endless::preset(1).size()==31&&endless::preset(2).size()==30);
 assert(endless::preset(4).size()==41&&endless::preset(5).size()==20);
 assert(endless::boss(1000019)->human&&endless::boss(1000019)->character==926343);
 assert(endless::boss(1000020)->human&&endless::boss(1000020)->character==204476);
 for(auto id:endless::preset(4))assert(id<1000000);
 for(auto id:endless::preset(5))assert(id>=1000000);
 for(auto id:{1538,9463,1972,1000016,1000017,1000018})assert(!endless::boss(id)->human);
 assert(endless::boss(1000018)->character==391531);
 assert(endless::boss(1000017)->placement==endless::boss(85)->placement);
 for(int mode:{0,1,2,4,5}){auto ids=endless::preset(mode);assert(endless::parse_pool(endless::pool_text(ids).c_str())==ids);}
 assert(endless::parse_pool(L"4321")==std::vector<uint32_t>{4321});
 assert((endless::parse_pool(L"4321,5570")==std::vector<uint32_t>{4321,5570}));
 assert(endless::parse_pool(L"").empty());
 auto text=endless::pool_text(endless::preset(0));
 assert(endless::parse_pool((text+L",4321").c_str()).empty());
 assert(endless::parse_pool((text+L",").c_str()).empty());
 assert(endless::parse_pool((text+L",42949672960000000").c_str()).empty());
 assert(endless::parse_pool((L"-"+text).c_str()).empty());
 size_t batches=0;
 for(const auto& a:endless::bosses)for(const auto& b:endless::bosses)for(const auto& c:endless::bosses){
  std::vector<uint32_t> ids{a.id,b.id,c.id};auto mapped=endless::map_batch(ids);
  assert(mapped.valid);++batches;
  for(int i=0;i<3;++i){
   assert(endless::logical_id(mapped.aliases,mapped.native[i])==ids[i]);
   assert(endless::mapped_character(mapped.aliases,endless::boss(mapped.native[i])->character)==endless::boss(ids[i])->character);
   for(int j=0;j<i;++j)assert(mapped.native[j]!=mapped.native[i]);
  }
 }
 assert(!endless::map_batch({1,4321,5570}).valid);
 for(int mode:{0,1,2,4,5}){
  pool=endless::preset(mode);
  // Preserve history across category switches and death; use logical identities, not carrier slots.
  for(int batch=0;batch<1000;++batch){auto drawn=endless::draw(pool,history,3,10,rng);auto mapped=endless::map_batch(drawn);assert(mapped.valid);
   for(int i=0;i<3;++i){auto id=endless::logical_id(mapped.aliases,mapped.native[i]);assert(std::find(history.begin(),history.end(),id)==history.end());endless::remember(history,id,10);}}
 }
 printf("PASS: refill, pools 1..61, rolling windows, HP threshold, category switches, config validation; %zu ordered spawn mappings including duplicates\n",batches);
}
