#define DIRECTINPUT_VERSION 0x0800
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dinput.h>
#include <cstdio>
int wmain(int argc,wchar_t** argv){
 if(argc!=2)return 2;
 auto dll=LoadLibraryW(argv[1]);if(!dll){printf("Load failed %lu\n",GetLastError());return 3;}
 using Version=DWORD(WINAPI*)();auto version=(Version)GetProcAddress(dll,"EndlessLoaderVersion");
 if(!version||version()!=0x010000)return 4;
 const char* names[]={"DirectInput8Create","DllCanUnloadNow","DllGetClassObject","DllRegisterServer","DllUnregisterServer"};
 for(auto name:names)if(!GetProcAddress(dll,name))return 5;
 using Create=HRESULT(WINAPI*)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN);
 IDirectInput8W* input=nullptr;
 auto result=((Create)GetProcAddress(dll,names[0]))(GetModuleHandleW(nullptr),0x0800,IID_IDirectInput8W,(void**)&input,nullptr);
 if(FAILED(result)||!input){printf("DirectInput failed %lx\n",(unsigned long)result);return 6;}
 input->Release();Sleep(100);puts("PASS standalone proxy exports and real system DirectInput8 creation");return 0;
}
