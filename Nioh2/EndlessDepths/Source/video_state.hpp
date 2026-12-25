#pragma once
#include <windows.h>
struct VideoState {
 LONG magic,version;
 volatile LONG sequence;
 LONG enabled,active,run,reason,kills;
 volatile LONG helper_pid,status,error;
 LONG reserved;
};
static_assert(sizeof(VideoState)==48);
// status: 0 off/idle,1 starting,2 recording,3 finishing,4 unsaved,5 saved,6 error.
