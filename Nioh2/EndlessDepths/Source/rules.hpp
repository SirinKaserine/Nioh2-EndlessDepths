#pragma once
#include <algorithm>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>
namespace endless {
inline size_t repeat_window(size_t pool_size){return pool_size<=5?0:std::min<size_t>(10,pool_size-1);}
inline bool double_low_hp(int64_t hp){return hp>0&&hp<160000;}
inline int refill(int current,int cap){
 if(cap<=0)return current;
 const auto amount=std::max(1,cap/3);
 return current>=cap?current:static_cast<int>(std::min<int64_t>(cap,static_cast<int64_t>(current)+amount));
}
inline void remember(std::vector<uint32_t>& history,uint32_t id,size_t window){
 history.push_back(id);if(history.size()>window)history.erase(history.begin(),history.end()-window);
}
template<class Rng> std::vector<uint32_t> draw(const std::vector<uint32_t>& pool,const std::vector<uint32_t>& history,size_t count,size_t window,Rng& rng){
 auto simulated=history;std::vector<uint32_t> result;
 // History can include bosses removed by a preset change. Keep recent order,
 // but only retain the requested window; small pools deliberately allow repeats.
 if(simulated.size()>window)simulated.erase(simulated.begin(),simulated.end()-window);
 for(size_t i=0;i<count;++i){
  std::vector<uint32_t> candidates;
  for(auto id:pool)if(std::find(simulated.begin(),simulated.end(),id)==simulated.end()&&std::find(candidates.begin(),candidates.end(),id)==candidates.end())candidates.push_back(id);
  if(candidates.empty())return {};
  std::uniform_int_distribution<size_t> select(0,candidates.size()-1);auto id=candidates[select(rng)];
  result.push_back(id);remember(simulated,id,window);
 }
 return result;
}
}
