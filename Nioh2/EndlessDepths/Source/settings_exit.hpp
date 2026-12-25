// Poll only while the native Suzuka choices are open. No combat input hook.
#include <xinput.h>
static bool settings_exit_pressed(){
 DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
 if(foreground!=GetCurrentProcessId())return false;
 bool pressed=(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0;
 using PadState=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
 static auto library=LoadLibraryW(L"xinput1_4.dll");
 static auto query=library?reinterpret_cast<PadState>(GetProcAddress(library,"XInputGetState")):nullptr;
 static ULONGLONG next_probe[4]{};
 if(query){auto now=GetTickCount64();for(DWORD i=0;i<4;++i){
  if(now<next_probe[i])continue;
  XINPUT_STATE state{};
  if(query(i,&state)==ERROR_SUCCESS)pressed=pressed||((state.Gamepad.wButtons&XINPUT_GAMEPAD_START)!=0);
  else next_probe[i]=now+1000;
 }}
 return pressed;
}
static void settings_close_all(){
 // Each accepted change has already been persisted. An empty selection draft
 // is intentionally not committed, just as when backing out normally.
 settings_active=false;settings_pending=false;settings_search_resume=0;
 cancel_boss_search();clear_settings_greeting();
 auto menu=choice_menu();if(menu)reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0xc73150)(menu);
 event("settings_quick_exit");
}
