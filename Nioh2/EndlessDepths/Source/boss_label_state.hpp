#pragma once
#include <cstdint>
// Runtime publishes the missing native label and per-save run records.
// The renderer maps this read-only and never reads or writes game memory.
struct BossLabelState {
 uint32_t version;volatile long visible;wchar_t text[64];
 volatile long record_sequence;long records_visible;
 uint32_t current,best,previous;long profile_known;
 // Retired numeric-HUD fields remain zero for the version-2 ABI; the runtime
 // no longer publishes actor pointers or encounter data for a numeric overlay.
 volatile long encounter_sequence;uintptr_t encounter_actor;uint32_t encounter_id;
 uint32_t ordinal,session_total; // Version 3: life ordinal and full-visit defeats.
};
