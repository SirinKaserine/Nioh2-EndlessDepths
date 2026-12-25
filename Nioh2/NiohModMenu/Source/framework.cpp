#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "registry.hpp"
#include "../../SirinWeaponBag/Tools/minhook-1.3.4/include/MinHook.h"
#include "menu.hpp"
#include "graphics.hpp"

namespace nm {
template<class T>bool replace_slot(void** slot,T next,T& original){
 DWORD mode=0;if(!VirtualProtect(slot,sizeof(void*),PAGE_READWRITE,&mode))return false;
 original=reinterpret_cast<T>(*slot);
 auto prev=InterlockedCompareExchangePointer(slot,reinterpret_cast<void*>(next),reinterpret_cast<void*>(original));
 DWORD ignored;VirtualProtect(slot,sizeof(void*),mode,&ignored);return prev==reinterpret_cast<void*>(original);
}
using EndCommands=void(*)(uintptr_t);
inline EndCommands finish_commands;
void draw_game_frame(uintptr_t graphics){
 finish_commands(graphics);
 // The retail renderer drains its frame commands, flushes the immediate
 // context and then dispatches Present through Steam. Draw before that flush
 // so capture, screenshots, and the displayed frame consume the same image.
 if(reinterpret_cast<uintptr_t>(__builtin_return_address(0))!=base+0x13b9b0)return;
 auto swap=mem<IDXGISwapChain*>(graphics+0x3080);
 if(swap)paint(swap);
}
bool attach_graphics(){
 const unsigned char signature[]={0x40,0x57,0x48,0x83,0xec,0x30,0x48,0x8b,0xf9,0x48,0x8b,0x89,0x70,0x31,0,0};
 if(memcmp((void*)(base+0x144df0),signature,sizeof(signature)))return false;
 auto call=(const unsigned char*)(base+0x13b9ab);
 if(call[0]!=0xe8||base+0x13b9b0+*(const int32_t*)(call+1)!=base+0x144df0)return false;
 auto dest=(void*)(base+0x144df0);
 return MH_Initialize()==MH_OK&&MH_CreateHook(dest,(void*)draw_game_frame,(void**)&finish_commands)==MH_OK&&MH_EnableHook(dest)==MH_OK;
}
DWORD WINAPI init(void*){
 wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);fs::path path(exe);
 if(_wcsicmp(path.filename().c_str(),L"nioh2.exe"))return 0;
 base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));auto nt=(IMAGE_NT_HEADERS64*)(base+((IMAGE_DOS_HEADER*)base)->e_lfanew);
 if(nt->FileHeader.TimeDateStamp!=0x63878b94||nt->OptionalHeader.SizeOfImage!=0x34d9000)return 0;
 game=path.parent_path();
 try{discover();}catch(...){log("catalog unavailable");}
 auto sys=(void**)(base+0x16e5aa8),choices=(void**)(base+0x16bf0c0);
 if(sys[4]!=(void*)(base+0xfed0c0)||sys[0x4a]!=(void*)(base+0xfa3240)||
    sys[2]!=(void*)(base+0xf89260)||sys[0xf8/8]!=(void*)(base+0xe2b9c0)||
    sys[0xd8/8]!=(void*)(base+0xe252b0)||sys[0x50/8]!=(void*)(base+0x103d700)||
    sys[0x58/8]!=(void*)(base+0xcd2040)||choices[4]!=(void*)(base+0xf31bf0)){
  log("unsupported native menu layout");return 0;
 }
 if(!attach_graphics()){log("game render registration failed");return 0;}
 if(!replace_slot(choices+4,choice_tick,stock_choices)||!replace_slot(sys+2,root_release,stock_release)||
    !replace_slot(sys+0xf8/8,root_display,stock_display)||!replace_slot(sys+0xd8/8,root_enable,stock_enable)||
    !replace_slot(sys+0x58/8,root_hit,stock_hit)||!replace_slot(sys+0x50/8,root_pointer,stock_pointer)||
    !replace_slot(sys+0x250/8,root_confirm,stock_confirm)||!replace_slot(sys+4,menu_tick,stock_tick)){
  log("native menu registration failed");return 0;
 }
 log("native system row, choice page and counter renderer registered");return 0;
}
}
extern "C" __declspec(dllexport) BOOL WINAPI NMF_RegisterChange(const char* id,nm::ChangeFn fn){
 if(!id||!nm::identifier(id))return FALSE;std::lock_guard<std::mutex> lock(nm::callback_mutex);
 if(fn)nm::callbacks[id]=fn;else nm::callbacks.erase(id);return TRUE;
}
extern "C" __declspec(dllexport) BOOL WINAPI NMF_RegisterApply(const char* id,nm::ApplyFn fn){
 if(!id||!nm::identifier(id))return FALSE;
 std::lock_guard<std::mutex> lock(nm::callback_mutex);
 if(fn)nm::apply_callbacks[id]=fn;else nm::apply_callbacks.erase(id);return TRUE;
}
BOOL WINAPI DllMain(HINSTANCE mod,DWORD reason,LPVOID){
 if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(mod);auto t=CreateThread(nullptr,0,nm::init,nullptr,0,nullptr);if(t)CloseHandle(t);}
 return TRUE;
}
