static void start_overlay(const wchar_t* file){
 wchar_t executable[32768],game[32768],command[32768];
 if(swprintf(executable,32768,L"%ls\\%ls",directory,file)<0||!GetModuleFileNameW(nullptr,game,32768))return;
 if(swprintf(command,32768,L"\"%ls\" %lu \"%ls\"",executable,GetCurrentProcessId(),game)<0)return;
 STARTUPINFOW startup{};startup.cb=sizeof startup;startup.dwFlags=STARTF_USESHOWWINDOW;startup.wShowWindow=SW_HIDE;
 PROCESS_INFORMATION process{};
 if(CreateProcessW(executable,command,nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,directory,&startup,&process)){
  CloseHandle(process.hThread);CloseHandle(process.hProcess);
 }else event("overlay_launch_failed",GetLastError());
}
static void start_overlays(){
 start_overlay(L"BossLabels.exe");
}
