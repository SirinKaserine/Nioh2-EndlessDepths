// Development only: record a native access violation; never suppress/modify it.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <cstdio>
#include <cstdint>
static HMODULE self;static LONG writing=0;
static LONG CALLBACK on_exception(EXCEPTION_POINTERS* ep){
 if(ep->ExceptionRecord->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION||InterlockedCompareExchange(&writing,1,0))return EXCEPTION_CONTINUE_SEARCH;
 wchar_t path[32768];GetModuleFileNameW(self,path,32768);auto slash=wcsrchr(path,L'\\');if(!slash)return EXCEPTION_CONTINUE_SEARCH;
 swprintf(slash+1,200,L"crash-%lu.txt",GetCurrentProcessId());auto f=_wfopen(path,L"wb");
 if(f){auto c=*ep->ContextRecord;
  fprintf(f,"base=%llx thread=%lu address=%llx operation=%llu target=%llx\nrip=%llx rsp=%llx rcx=%llx rdx=%llx r8=%llx r9=%llx rbx=%llx rsi=%llx rdi=%llx\n",(uint64_t)GetModuleHandleW(nullptr),GetCurrentThreadId(),(uint64_t)ep->ExceptionRecord->ExceptionAddress,ep->ExceptionRecord->ExceptionInformation[0],ep->ExceptionRecord->ExceptionInformation[1],c.Rip,c.Rsp,c.Rcx,c.Rdx,c.R8,c.R9,c.Rbx,c.Rsi,c.Rdi);
  for(int i=0;i<48&&c.Rip;++i){fprintf(f,"frame %02d %llx rsp=%llx\n",i,c.Rip,c.Rsp);DWORD64 image=0;auto fn=RtlLookupFunctionEntry(c.Rip,&image,nullptr);
   if(fn){void* data=nullptr;DWORD64 establisher=0;RtlVirtualUnwind(UNW_FLAG_NHANDLER,image,c.Rip,fn,&c,&data,&establisher,nullptr);}
   else{SIZE_T n=0;DWORD64 ret=0;if(!ReadProcessMemory(GetCurrentProcess(),(void*)c.Rsp,&ret,8,&n)||n!=8)break;c.Rip=ret;c.Rsp+=8;}
  }fclose(f);
 }
 swprintf(slash+1,200,L"crash-%lu.dmp",GetCurrentProcessId());auto out=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(out!=INVALID_HANDLE_VALUE){MINIDUMP_EXCEPTION_INFORMATION info{GetCurrentThreadId(),ep,FALSE};MiniDumpWriteDump(GetCurrentProcess(),GetCurrentProcessId(),out,MiniDumpNormal,&info,nullptr,nullptr);CloseHandle(out);}
 return EXCEPTION_CONTINUE_SEARCH;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){self=h;DisableThreadLibraryCalls(h);AddVectoredExceptionHandler(0,on_exception);}return TRUE;}
