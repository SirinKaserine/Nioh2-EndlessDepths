#pragma once
#include <algorithm>
#include <cstdint>
namespace endless::coop {
constexpr uint16_t quick_change_scroll=48799; // Verified native item name 11709385.
inline bool refill_allowed(uint16_t item){return item!=quick_change_scroll;}
inline int gauge_reward(int current,int maximum){
 if(maximum<=0||maximum>10000000||current<0||current>maximum)return 0;
 return std::min(maximum-current,maximum/5);
}
inline bool return_item_blocked(int item,bool scoped,bool preparation,bool sync_halted=false){
 if(!scoped)return false;
 // Return-to-shrine items remain prohibited in co-op; exit is allowed only
 // in the preparation area (or after a failed/disconnected session).
 if(item==0xcbef||item==0xf774)return true;
 return (item==0xb70a||item==0x1817)&&!preparation&&!sync_halted;
}
constexpr uint32_t record_limit=1000000000;
struct AccountRecord {uint64_t steam=0;uint32_t best=0,runs=0;};
inline bool valid_record(const AccountRecord& r){return r.steam&&r.best<=record_limit&&r.runs<=record_limit;}
}
