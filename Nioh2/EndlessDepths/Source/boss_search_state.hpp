#pragma once
#include <cstdint>
// Separate from the read-only label protocol, preserving compatibility with the local test HUD.
// Only query text crosses this mapping; the helper never accesses game memory.
struct BossSearchState {
 uint32_t version;
 volatile long serial,request_id,response_id,response_status;
 volatile long renderer_pid;
 wchar_t initial[64],result[64];
};
