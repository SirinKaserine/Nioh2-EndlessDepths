#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
struct IUnknown;
static HMODULE self,system_input,prior_input;
static INIT_ONCE once=INIT_ONCE_STATIC_INIT;
static bool local_path(wchar_t* path,const wchar_t* name){
 if(!GetModuleFileNameW(self,path,32768))return false;wchar_t* slash=wcsrchr(path,L'\\');if(!slash)return false;slash[1]=0;
 if(wcslen(path)+wcslen(name)>=32768)return false;wcscat(path,name);return true;
}
static void log_line(const char* message,DWORD error=0){
 wchar_t path[32768];if(!local_path(path,L"SirinWeaponBag\\loader.log"))return;
 HANDLE f=CreateFileW(path,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(f==INVALID_HANDLE_VALUE)return;char line[1024];SYSTEMTIME t;GetLocalTime(&t);
 int n=snprintf(line,sizeof line,"%04u-%02u-%02u %02u:%02u:%02u pid=%lu %s (code=%lu)\r\n",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,GetCurrentProcessId(),message,error);
 DWORD written;WriteFile(f,line,(DWORD)n,&written,nullptr);CloseHandle(f);
}
static BOOL CALLBACK initialize(PINIT_ONCE,void*,void**){
 // A basename lookup can return this proxy EVEN WITH SEARCH_SYSTEM32. Always
 // name the absolute system DLL; otherwise a clean install breaks DirectInput.
 wchar_t path[32768];UINT n=GetSystemDirectoryW(path,32768);
 if(!n||n>=32750)return FALSE;wcscat(path,L"\\dinput8.dll");
 system_input=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!system_input||system_input==self||!GetProcAddress(system_input,"DirectInput8Create")){
  log_line("System DirectInput unavailable",GetLastError());return FALSE;
 }
 if(local_path(path,L"dinput8.swb-original.dll")&&GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES){
  DWORD old_mode=0;const bool mode_set=SetThreadErrorMode(SEM_FAILCRITICALERRORS|SEM_NOOPENFILEERRORBOX,&old_mode)!=FALSE;
  HMODULE candidate=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
  const DWORD load_error=GetLastError();if(mode_set)SetThreadErrorMode(old_mode,nullptr);
  // Never chain another copy of this loader. Keep the reference: third-party
  // loaders may have worker threads even when an export cannot be forwarded.
  if(candidate&&candidate!=self&&!GetProcAddress(candidate,"SWB_LoaderVersion")&&GetProcAddress(candidate,"DirectInput8Create"))prior_input=candidate;
  else log_line("Previous proxy unusable; system DirectInput retained",load_error);
 }
 log_line(prior_input?"DirectInput ready with previous loader":"DirectInput ready without external loader");return TRUE;
}
static FARPROC resolve(const char* name){
 if(!InitOnceExecuteOnce(&once,initialize,nullptr,nullptr))return nullptr;
 auto p=prior_input?GetProcAddress(prior_input,name):nullptr;return p?p:GetProcAddress(system_input,name);
}
#include "../../EndlessDepths/Source/autoload.hpp"
static DWORD WINAPI load_mods(void*){
 if(!InitOnceExecuteOnce(&once,initialize,nullptr,nullptr))return 0;
 const auto base=(uintptr_t)GetModuleHandleW(nullptr);const auto* dos=(IMAGE_DOS_HEADER*)base;
 if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return 0;const auto* nt=(IMAGE_NT_HEADERS64*)(base+dos->e_lfanew);
 if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->OptionalHeader.SizeOfImage<0x1e66420)return 0;
 auto endless_thread=CreateThread(nullptr,0,load_endless_depths,nullptr,0,nullptr);if(endless_thread)CloseHandle(endless_thread);
 log_line("Weapon mod waiting for first mission/dojo");
 // Wait for the first player before hooking the scene's swapchain. Intro/movie
 // swapchains may be transient. The mod performs its own exact EXE hash check.
 for(;;){uintptr_t actor=0,save=0;SIZE_T read=0;
  const bool ready=ReadProcessMemory(GetCurrentProcess(),(void*)(base+0x1e661d0),&actor,8,&read)&&read==8&&actor&&
   ReadProcessMemory(GetCurrentProcess(),(void*)(base+0x1e66418),&save,8,&read)&&read==8&&save;
  if(ready)break;Sleep(250);
 }
 Sleep(1000);wchar_t path[32768];if(local_path(path,L"SirinWeaponBag\\Installed\\SirinWeaponBag.dll")){
  HMODULE mod=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
  log_line(mod?"Weapon mod loaded":"Weapon mod load failed; native input remains available",mod?0:GetLastError());
 }
 return 0;
}
extern "C" __declspec(dllexport) DWORD WINAPI SWB_LoaderVersion(){return 0x000603;}
extern "C" __declspec(dllexport) HRESULT WINAPI DirectInput8Create(HINSTANCE instance,DWORD version,REFIID id,LPVOID* out,IUnknown* outer){
 using Fn=HRESULT(WINAPI*)(HINSTANCE,DWORD,REFIID,LPVOID*,IUnknown*);auto f=(Fn)resolve("DirectInput8Create");
 HRESULT hr=f?f(instance,version,id,out,outer):E_FAIL;
 if(FAILED(hr)&&prior_input&&system_input){auto native=(Fn)GetProcAddress(system_input,"DirectInput8Create");if(native)hr=native(instance,version,id,out,outer);}
 return hr;
}
extern "C" __declspec(dllexport) HRESULT WINAPI DllCanUnloadNow(){using Fn=HRESULT(WINAPI*)();auto f=(Fn)resolve("DllCanUnloadNow");return f?f():S_FALSE;}
extern "C" __declspec(dllexport) HRESULT WINAPI DllGetClassObject(REFCLSID cls,REFIID id,LPVOID* out){using Fn=HRESULT(WINAPI*)(REFCLSID,REFIID,LPVOID*);auto f=(Fn)resolve("DllGetClassObject");return f?f(cls,id,out):E_FAIL;}
extern "C" __declspec(dllexport) HRESULT WINAPI DllRegisterServer(){using Fn=HRESULT(WINAPI*)();auto f=(Fn)resolve("DllRegisterServer");return f?f():E_FAIL;}
extern "C" __declspec(dllexport) HRESULT WINAPI DllUnregisterServer(){using Fn=HRESULT(WINAPI*)();auto f=(Fn)resolve("DllUnregisterServer");return f?f():E_FAIL;}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){self=module;DisableThreadLibraryCalls(module);HANDLE t=CreateThread(nullptr,0,load_mods,nullptr,0,nullptr);if(t)CloseHandle(t);}return TRUE;}
