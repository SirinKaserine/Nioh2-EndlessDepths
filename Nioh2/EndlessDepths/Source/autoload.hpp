// Included by the installed DirectInput proxy. No hooks run under loader lock.
// This worker is independent of the weapon bag's first-player wait: the Depths
// floor selector must already be installed on the mission map.
template<class T> static T endless_read(uintptr_t address){
 T value{};SIZE_T count=0;
 return address>=65536&&ReadProcessMemory(GetCurrentProcess(),(void*)address,&value,sizeof value,&count)&&count==sizeof value?value:T{};
}
static DWORD WINAPI load_endless_depths(void*){
 wchar_t config[32768],runtime[128],path[32768];
 if(!local_path(config,L"EndlessDepths\\Build\\Autoload.ini")||!GetPrivateProfileIntW(L"Autoload",L"Enabled",0,config))return 0;
 GetPrivateProfileStringW(L"Autoload",L"Runtime",L"",runtime,128,config);
 const auto n=wcslen(runtime);
 if(n<5||n>100||_wcsicmp(runtime+n-4,L".dll"))return 0;
 for(size_t i=0;i<n;++i)if(!((runtime[i]>=L'A'&&runtime[i]<=L'Z')||(runtime[i]>=L'a'&&runtime[i]<=L'z')||(runtime[i]>=L'0'&&runtime[i]<=L'9')||runtime[i]==L'.'||runtime[i]==L'_'||runtime[i]==L'-'))return 0;
 if(!local_path(path,L"EndlessDepths\\Build\\"))return 0;wcscat(path,runtime);
 if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES){log_line("Endless Depths runtime file missing");return 0;}
 const auto base=(uintptr_t)GetModuleHandleW(nullptr);
 log_line("Endless Depths waiting for native tables");
 // The runtime validates every hook signature again before changing anything.
 for(;;){
  auto owner=endless_read<uintptr_t>(base+0x1e19c90),data=endless_read<uintptr_t>(base+0x1e19c68);
  auto table=endless_read<uintptr_t>(endless_read<uintptr_t>(data+0x1b0)+0x428);
  if(owner&&endless_read<uint32_t>(table+4)==41&&endless_read<int>(owner+0x1d40)==0)break;
  Sleep(250);
 }
 auto mod=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
 log_line(mod?"Endless Depths runtime loaded automatically":"Endless Depths automatic load failed",mod?0:GetLastError());
 return 0;
}
