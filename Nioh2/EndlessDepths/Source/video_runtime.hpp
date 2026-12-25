#include "video_state.hpp"
static HANDLE video_mapping=nullptr;
static VideoState* video_state=nullptr;
static bool video_enabled=false,video_running=false,video_hold=false;
static bool video_departed=false;
static uint64_t video_grounded_since=0;
static bool video_descent_armed=false;
static bool video_keep_on_exit=false;
static int video_fps=60;
static void video_init(){
 wchar_t config[32768],name[120];swprintf(config,32768,L"%ls\\EndlessDepths.ini",directory);
 video_enabled=GetPrivateProfileIntW(L"Video",L"Enabled",0,config)!=0;
 video_keep_on_exit=GetPrivateProfileIntW(L"Video",L"KeepOnExit",0,config)!=0;
 video_fps=GetPrivateProfileIntW(L"Video",L"Framerate",60,config)==30?30:60;
 swprintf(name,120,L"Local\\EndlessDepths.Video.%lu",GetCurrentProcessId());
 video_mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(VideoState),name);
 if(video_mapping)video_state=static_cast<VideoState*>(MapViewOfFile(video_mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(VideoState)));
 if(video_state){memset(video_state,0,sizeof(VideoState));video_state->magic=0x45445631;video_state->version=1;video_state->run=static_cast<LONG>(GetTickCount64()&0x3fffffff);video_state->enabled=video_enabled;}
}
static void video_end(int reason){
 if(!video_state)return;
 if(video_running){InterlockedIncrement(&video_state->sequence);video_state->active=0;video_state->reason=reason;InterlockedIncrement(&video_state->sequence);video_running=false;event("video_run_ended",reason,video_state->run);}
 else if((reason==3||reason==4)&&video_state->reason!=reason){
  // A previous death/Daozu clip may still await a choice when the player
  // leaves with Himorogi. Publish that departure even without active capture.
  InterlockedIncrement(&video_state->sequence);video_state->reason=reason;InterlockedIncrement(&video_state->sequence);
 }
 video_hold=true;
}
static void video_set_enabled(bool enabled){
 video_enabled=enabled;if(!enabled){video_end(5);video_grounded_since=0;video_descent_armed=false;}
 if(enabled&&!video_departed)video_hold=false;
 if(video_state)InterlockedExchange(&video_state->enabled,enabled?1:0);
}
static void video_preparation_reset(){
 // Native retry/return, not the temporary -1 boss index between sets. A
 // descent can still have preparation flags after landing, before spawning.
 video_end(2);video_departed=false;video_hold=false;
 video_grounded_since=0;video_descent_armed=false;
}
static void video_tick(bool in_floor,uintptr_t m,uint32_t kills){
 if(!video_state)return;
 if(!video_enabled&&!video_running)return;
 if(!in_floor||!infinite_mode()||stop_requested){video_end(3);video_departed=false;video_hold=false;video_grounded_since=0;video_descent_armed=false;return;}
 auto o=owner();auto world=get<int>(o+0x21b8);
 if(world!=3){video_end(3);video_departed=false;video_hold=false;video_grounded_since=0;video_descent_armed=false;return;}
 auto player=get<uintptr_t>(base+0x1e661d0),stats=get<uintptr_t>(player+0x270);
 if(!player||get<uintptr_t>(stats)!=player)return;
 if(get<int>(stats+0x10)==1){video_end(1);video_grounded_since=0;video_descent_armed=false;return;}
 bool fighting=get<uint8_t>(o+0x33e3)!=0;
 if(video_running){video_state->kills=static_cast<LONG>(kills);return;}
 int started=get<int>(m+0x798);bool descent=false;
 if(!video_departed&&!fighting&&started<0)video_hold=false;
 if(!video_enabled||video_hold||get<int64_t>(stats+0x20)<=0)return;
 if(!video_departed&&!fighting&&started<0){
  auto motion=get<uintptr_t>(get<uintptr_t>(player+0x260)+8);
  // Observed native ledge descent: 12 (walk) -> 17 (fall) -> 18
  // (land), while started stays -1 and the arena flag remains clear.
  if(motion&&get<uintptr_t>(motion+0x50)==player){
   int action=get<int>(get<uintptr_t>(motion+0x58));
   // Loading/respawning places the player slightly above the platform and
   // also runs action 17. Arm only after a stable idle/walk on the platform;
   // once armed, the actual ledge fall still starts capture immediately.
   if(!video_descent_armed){
    if(action==0||action==12){auto now=GetTickCount64();
     if(!video_grounded_since)video_grounded_since=now;
     else if(now-video_grounded_since>=500)video_descent_armed=true;
    }else video_grounded_since=0;
   }
   descent=video_descent_armed&&action==17;
  }
 }
 if(descent||(fighting&&started>=0)){
  InterlockedIncrement(&video_state->sequence);++video_state->run;video_state->reason=0;video_state->kills=0;video_state->active=1;InterlockedIncrement(&video_state->sequence);
  video_running=true;video_departed=true;event("video_run_started",video_state->run,descent?1:0);
 }
}
static void video_close(){video_end(3);if(video_state){UnmapViewOfFile(video_state);video_state=nullptr;}if(video_mapping){CloseHandle(video_mapping);video_mapping=nullptr;}}
