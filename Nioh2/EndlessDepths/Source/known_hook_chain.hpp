#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>

namespace endless {
// Only the observed MinHook E9 -> FF25 relay is accepted. The caller separately
// verifies the destination module, build hash, exact offset and entry bytes.
template<class Read>
uintptr_t known_hook_destination(uintptr_t entry,const unsigned char* original,size_t n,Read read){
 if(n<6||n>32)return 0;
 unsigned char bytes[32]{};
 if(!read(entry,bytes,n)||bytes[0]!=0xe9||memcmp(bytes+5,original+5,n-5))return 0;
 int32_t relative=0;memcpy(&relative,bytes+1,4);
 const auto relay=static_cast<uintptr_t>(static_cast<int64_t>(entry)+5+relative);
 unsigned char jump[14]{};
 if(!read(relay,jump,sizeof jump))return 0;
 const unsigned char prefix[]={0xff,0x25,0,0,0,0};
 if(memcmp(jump,prefix,sizeof prefix))return 0;
 uintptr_t target=0;memcpy(&target,jump+6,8);return target;
}
}
