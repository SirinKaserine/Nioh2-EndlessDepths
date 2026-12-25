#include "native_groups.hpp"
#include <vector>
#include <cstring>
#include <cstdio>
#include <cstdlib>
using namespace endless::coop;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
int main(){
 constexpr uintptr_t base=0x10000,manager=base,groups=base+0x1000,entries=base+0x2000;
 std::vector<uint8_t> memory(0x10000);
 auto write=[&](uintptr_t address,const void* data,size_t size){std::memcpy(memory.data()+address-base,data,size);};
 auto pointer=[&](uintptr_t address,uintptr_t value){write(address,&value,sizeof value);};
 auto read=[&](uintptr_t address,void* data,size_t size){if(address<base||address-base>memory.size()||size>memory.size()-(address-base))return false;std::memcpy(data,memory.data()+address-base,size);return true;};
 pointer(manager+0x780,groups);pointer(manager+0x788,groups+6*0x38);pointer(manager+0x790,groups+8*0x38);
 for(unsigned i=0;i<6;++i){
  uintptr_t group=groups+i*0x38,entry=entries+i*0x100;
  int32_t state=i<2?3:0;write(group,&state,sizeof state);
  unsigned count=i==4?0:i==5?2:1;
  pointer(group+8,entry);pointer(group+16,entry+count*0x28);pointer(group+24,entry+3*0x28);
  for(unsigned j=0;j<count;++j){uint32_t placement=100+i*10+j,id=200+i;write(entry+j*0x28,&placement,4);pointer(entry+j*0x28+8,0x100000+i*100+j);write(entry+j*0x28+0x20,&id,4);}
 }
 NativeGroups snapshot;
 CHECK(read_native_groups(manager,read,snapshot)==GroupRead::Ok);
 CHECK(snapshot.count==6&&snapshot.entry_count==6);
 CHECK(snapshot.groups[4].count==0&&snapshot.groups[5].count==2);
 CHECK(snapshot.entries[snapshot.groups[5].first+1].placement==151);
 CHECK(snapshot.groups[0].state==3&&snapshot.groups[2].state==0);
 pointer(manager+0x788,groups-1);CHECK(read_native_groups(manager,read,snapshot)==GroupRead::OuterRange);CHECK(snapshot.count==0);
 pointer(manager+0x788,groups+6*0x38+1);CHECK(read_native_groups(manager,read,snapshot)==GroupRead::OuterRange);
 pointer(manager+0x788,groups+6*0x38);pointer(groups+16,entries+0x29);CHECK(read_native_groups(manager,read,snapshot)==GroupRead::InnerRange);
 pointer(groups+16,entries+0x28);pointer(groups+8,0);CHECK(read_native_groups(manager,read,snapshot)==GroupRead::InnerRange);
 pointer(groups+8,entries);pointer(manager+0x790,groups+5*0x38);CHECK(read_native_groups(manager,read,snapshot)==GroupRead::OuterRange);
 pointer(manager+0x790,groups+8*0x38);
 unsigned outer_reads=0;
 auto racing_read=[&](uintptr_t address,void* data,size_t size){if(!read(address,data,size))return false;if(address==manager+0x780&&++outer_reads==2)static_cast<uintptr_t*>(data)[1]+=0x38;return true;};
 CHECK(read_native_groups(manager,racing_read,snapshot)==GroupRead::Changed);CHECK(snapshot.count==0);
 CHECK(!native_span(0xfffffffffffffff0ULL,0x10,0x20,0x38,32));
 CHECK(native_span(0,0,0,0x38,32));
 std::printf("{\"checks\":%u,\"status\":\"passed\",\"vanilla_groups\":6}\n",checks);
}
