#pragma once
#include <cstdint>
struct CoopDisplayState {
 uint32_t version=3;volatile long sequence=0;
 uint32_t visible=0,phase=0,round=0,kills=0,encounter=0,room_best=0,members=0,halted=0;
 uint64_t steam[3]{};uint32_t best[3]{},runs[3]{},rtt[3]{};
 wchar_t names[3][64]{};
 uint64_t local_account=0;
 uint32_t session_total=0,in_depth=0;
};
