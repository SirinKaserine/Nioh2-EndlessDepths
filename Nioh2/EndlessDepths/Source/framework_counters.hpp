#pragma once
#include <windows.h>
#include <cwchar>
inline bool framework_counters(DWORD pid){
 static HANDLE provider=nullptr;static ULONGLONG next=0;
 if(!provider&&GetTickCount64()>=next){
  next=GetTickCount64()+1500;wchar_t name[96];swprintf(name,96,L"Local\\NiohModMenu.Counters.%lu",pid);
  provider=OpenEventW(SYNCHRONIZE,FALSE,name);
 }
 return provider&&WaitForSingleObject(provider,0)==WAIT_OBJECT_0;
}
