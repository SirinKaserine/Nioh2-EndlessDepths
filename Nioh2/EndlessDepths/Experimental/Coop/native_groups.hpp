#pragma once
#include <array>
#include <cstdint>
#include <cstddef>

namespace endless::coop {
// Vanilla Expeditions appends groups after the three Depths bosses. This
// bounded snapshot deliberately includes empty groups and every placement;
// group ordinal alone is not an enemy type or proof of a spawned actor.
struct NativeGroupEntry {
 uintptr_t address=0,actor=0;
 uint32_t placement=0,native_id=0;
};
struct NativeGroup {
 uintptr_t address=0;
 int32_t state=0;
 unsigned first=0,count=0;
};
struct NativeGroups {
 std::array<NativeGroup,32> groups{};
 std::array<NativeGroupEntry,128> entries{};
 unsigned count=0,entry_count=0;
};
enum class GroupRead {Ok,Unreadable,OuterRange,InnerRange,TooManyEntries,Changed};
inline bool native_span(uintptr_t begin,uintptr_t end,uintptr_t capacity,size_t stride,size_t maximum){
 if(!begin)return !end&&!capacity;
 constexpr uintptr_t limit=0x00007fffffffffffULL;
 return begin>=65536&&end>=begin&&capacity>=end&&capacity<=limit&&
        (end-begin)%stride==0&&(capacity-begin)%stride==0&&
        (end-begin)/stride<=maximum&&(capacity-begin)/stride<=4096;
}
template<class Read>GroupRead read_native_groups(uintptr_t manager,Read read,NativeGroups& result){
 result={};
 std::array<uintptr_t,3> outer{};
 if(!manager||!read(manager+0x780,outer.data(),sizeof outer))return GroupRead::Unreadable;
 if(!native_span(outer[0],outer[1],outer[2],0x38,result.groups.size()))return GroupRead::OuterRange;
 NativeGroups snapshot{};
 snapshot.count=unsigned((outer[1]-outer[0])/0x38);
 for(unsigned i=0;i<snapshot.count;++i){
  auto& group=snapshot.groups[i];group.address=outer[0]+i*0x38;group.first=snapshot.entry_count;
  std::array<uintptr_t,3> inner{};
  if(!read(group.address,&group.state,sizeof group.state)||!read(group.address+8,inner.data(),sizeof inner))return GroupRead::Unreadable;
  if(!native_span(inner[0],inner[1],inner[2],0x28,32))return GroupRead::InnerRange;
  group.count=unsigned((inner[1]-inner[0])/0x28);
  if(group.count>snapshot.entries.size()-snapshot.entry_count)return GroupRead::TooManyEntries;
  for(unsigned j=0;j<group.count;++j){
   auto& entry=snapshot.entries[snapshot.entry_count++];entry.address=inner[0]+j*0x28;
   if(!read(entry.address,&entry.placement,sizeof entry.placement)||
      !read(entry.address+8,&entry.actor,sizeof entry.actor)||
      !read(entry.address+0x20,&entry.native_id,sizeof entry.native_id))return GroupRead::Unreadable;
  }
  std::array<uintptr_t,3> again{};
  if(!read(group.address+8,again.data(),sizeof again)||again!=inner)return GroupRead::Changed;
 }
 std::array<uintptr_t,3> again{};
 if(!read(manager+0x780,again.data(),sizeof again)||again!=outer)return GroupRead::Changed;
 result=snapshot;return GroupRead::Ok;
}
}
