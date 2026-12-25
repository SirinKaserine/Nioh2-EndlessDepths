#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <cmath>
#include <string>
#include "boss_catalog.hpp"
#include "boss_label_state.hpp"

// Separate, read-only comparison HUD. Never writes to or hooks the game.
static HANDLE process,stop_event;static DWORD game_pid;static uintptr_t base;
static HWND game_window;static HFONT title_font,value_font;static int font_scale=0;
struct Snapshot{uintptr_t actor=0;uint32_t character=0;int64_t hp=0,max_hp=0;float ki=0,max_ki=0;};
static Snapshot shown;static std::wstring boss_name;
static HANDLE encounter_mapping;static const BossLabelState* encounter_state;
template<class T>T get(uintptr_t address){T value{};SIZE_T n=0;if(address>65536)ReadProcessMemory(process,(void*)address,&value,sizeof value,&n);return n==sizeof value?value:T{};}
static bool sample(Snapshot& out){
 auto owner=get<uintptr_t>(base+0x1e19c90);if(!owner||get<int>(owner+0x1d40)!=0||get<int>(owner+0x21b8)!=3)return false;
 auto floor=get<int>(owner+0x21b4);if(floor<109||floor>138)return false;
 auto m=owner+0x3470;int started=get<int>(m+0x798);if(started<1||started>3)return false;
 auto b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);if(e-b!=3*0x38)return false;
 unsigned count=0;
 for(int i=0;i<3;++i){auto g=b+i*0x38;if(get<int>(g)!=3)continue;
  auto ent=get<uintptr_t>(g+8);if(get<uintptr_t>(g+16)-ent!=0x28)continue;
  auto actor=get<uintptr_t>(ent+8),stats=get<uintptr_t>(actor+0x270);
  if(!actor||get<uintptr_t>(stats)!=actor||get<uintptr_t>(stats+0x40)!=actor||get<int>(actor)==100||get<int>(stats+0x10)==1)continue;
  Snapshot s{actor,get<uint32_t>(get<uintptr_t>(actor+0x1688)),get<int64_t>(stats+0x20),get<int64_t>(stats+0x18),get<float>(stats+0x48),get<float>(stats+0x4c)};
  if(s.hp<0||s.max_hp<=0||s.hp>s.max_hp||s.max_hp>100000000||!std::isfinite(s.ki)||!std::isfinite(s.max_ki)||s.ki< -1||s.max_ki<=0||s.max_ki>10000000||s.ki>s.max_ki+1)return false;
  if(get<uintptr_t>(ent+8)!=actor||get<uintptr_t>(actor+0x270)!=stats)return false;
  out=s;++count;
 }
 return count==1&&get<uintptr_t>(base+0x1e19c90)==owner;
}
static std::wstring name_for(const Snapshot& s){
 if(!encounter_state){wchar_t key[120];swprintf(key,120,L"Local\\EndlessDepths.BossLabels.State.%lu",game_pid);encounter_mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,key);if(encounter_mapping)encounter_state=static_cast<const BossLabelState*>(MapViewOfFile(encounter_mapping,FILE_MAP_READ,0,0,sizeof(BossLabelState)));}
 if(encounter_state&&encounter_state->version==2){
  auto sequence=encounter_state->encounter_sequence;auto actor=encounter_state->encounter_actor;auto id=encounter_state->encounter_id;
  MemoryBarrier();if(!(sequence&1)&&sequence==encounter_state->encounter_sequence&&actor==s.actor)if(auto boss=endless::boss(id))return boss->name;
 }
 for(const auto& b:endless::bosses)if(b.character==s.character)return b.name;
 // Native difficulty variants may use another character ID; resolve their localized name.
 auto row=get<uintptr_t>(s.actor+0x1688);auto key=get<uint32_t>(row+0x40),sector=key>>22;
 auto manager=get<uintptr_t>(base+0x1e96988);auto lang=get<uint32_t>(manager+0xe98);
 if(sector>=30||lang>=16)return L"当前 Boss";
 auto hash=get<uintptr_t>(base+0x228a510+sector*16),b=get<uintptr_t>(hash+8),e=get<uintptr_t>(hash+16);
 uint32_t index=0xffffffff;if(e<b||e-b>8000000)return L"当前 Boss";
 for(auto p=b;p<e;p+=8)if(get<uint32_t>(p)==key){index=get<uint32_t>(p+4)&0xffff;break;}
 auto table=get<uintptr_t>(get<uintptr_t>(manager+0x10+lang*0xf8+sector*8)+0x428);
 auto block=table+get<uint32_t>(table+4+lang*4);if(index>=get<uint32_t>(block))return L"当前 Boss";
 auto ptr=block+get<uint32_t>(block+4+index*4);std::wstring name;
 for(int i=0;i<70;++i){auto c=get<wchar_t>(ptr+i*2);if(!c)break;name+=c;}
 return name.empty()?L"当前 Boss":name;
}
static BOOL CALLBACK find_game(HWND window,LPARAM){DWORD pid=0;GetWindowThreadProcessId(window,&pid);if(pid==game_pid&&IsWindowVisible(window)&&!GetWindow(window,GW_OWNER)){game_window=window;return FALSE;}return TRUE;}
static void fonts(int height){
 int scale=MulDiv(24,height,1080);if(scale<14)scale=14;if(scale==font_scale)return;font_scale=scale;
 if(title_font)DeleteObject(title_font);if(value_font)DeleteObject(value_font);
 title_font=CreateFontW(-scale,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
 value_font=CreateFontW(-MulDiv(scale,7,6),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
}
static LRESULT CALLBACK window_proc(HWND window,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_TIMER){
  if(WaitForSingleObject(process,0)==WAIT_OBJECT_0||WaitForSingleObject(stop_event,0)==WAIT_OBJECT_0){DestroyWindow(window);return 0;}
  if(!IsWindow(game_window)){game_window=nullptr;EnumWindows(find_game,0);}
  DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);Snapshot next;
  if(foreground!=game_pid||!game_window||IsIconic(game_window)||!sample(next)){ShowWindow(window,SW_HIDE);shown={};return 0;}
  boss_name=name_for(next);
  shown=next;RECT r{};POINT origin{};GetClientRect(game_window,&r);ClientToScreen(game_window,&origin);fonts(r.bottom);
  int width=MulDiv(560,r.right,1920),height=MulDiv(126,r.bottom,1080);
  SetWindowPos(window,HWND_TOPMOST,origin.x+MulDiv(840,r.right,1920),origin.y+MulDiv(72,r.bottom,1080),width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
  InvalidateRect(window,nullptr,FALSE);return 0;
 }
 if(msg==WM_PAINT){
  PAINTSTRUCT ps;HDC target=BeginPaint(window,&ps);RECT r;GetClientRect(window,&r);
  HDC dc=CreateCompatibleDC(target);auto bitmap=CreateCompatibleBitmap(target,r.right,r.bottom);auto old=SelectObject(dc,bitmap);
  HBRUSH bg=CreateSolidBrush(RGB(14,19,26));FillRect(dc,&r,bg);DeleteObject(bg);SetBkMode(dc,TRANSPARENT);
  SelectObject(dc,title_font);SetTextColor(dc,RGB(236,226,199));RECT line=r;line.top=3;line.bottom=r.bottom/3;
  DrawTextW(dc,boss_name.c_str(),-1,&line,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
  SelectObject(dc,value_font);wchar_t text[160];line.top=r.bottom/3;line.bottom=r.bottom*2/3;
  swprintf(text,160,L"血量  %lld / %lld",(long long)shown.hp,(long long)shown.max_hp);SetTextColor(dc,RGB(255,158,153));
  DrawTextW(dc,text,-1,&line,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
  line.top=r.bottom*2/3;line.bottom=r.bottom;swprintf(text,160,L"精力  %.0f / %.0f",std::fmax(0.f,shown.ki),shown.max_ki);SetTextColor(dc,RGB(160,233,196));
  DrawTextW(dc,text,-1,&line,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
  BitBlt(target,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);EndPaint(window,&ps);return 0;
 }
 if(msg==WM_NCHITTEST)return HTTRANSPARENT;
 if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
 if(msg==WM_ERASEBKGND)return 1;
 if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
 return DefWindowProcW(window,msg,wp,lp);
}
int wmain(int argc,wchar_t** argv){
 if(argc!=3)return 2;game_pid=wcstoul(argv[1],nullptr,10);
 process=OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,game_pid);if(!process)return 3;
 wchar_t path[32768];DWORD size=32768;if(!QueryFullProcessImageNameW(process,0,path,&size)||_wcsicmp(path,argv[2]))return 4;
 auto snap=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,game_pid);MODULEENTRY32W entry{};entry.dwSize=sizeof entry;
 if(snap==INVALID_HANDLE_VALUE||!Module32FirstW(snap,&entry))return 5;base=(uintptr_t)entry.modBaseAddr;CloseHandle(snap);
 if(get<uint16_t>(base)!=0x5a4d)return 6;
 wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.BossHUD.%lu",game_pid);auto lock=CreateMutexW(nullptr,FALSE,name);if(GetLastError()==ERROR_ALREADY_EXISTS)return 0;
 swprintf(name,120,L"Local\\EndlessDepths.BossHUD.Stop.%lu",game_pid);stop_event=CreateEventW(nullptr,TRUE,FALSE,name);
 if(auto dpi=GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext"))reinterpret_cast<BOOL(WINAPI*)(HANDLE)>(dpi)((HANDLE)-4);
 WNDCLASSW wc{};wc.lpfnWndProc=window_proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"EndlessDepthsBossNumbers";RegisterClassW(&wc);
 auto window=CreateWindowExW(WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,wc.lpszClassName,L"Endless Depths Boss Numbers",WS_POPUP,0,0,640,126,nullptr,nullptr,wc.hInstance,nullptr);
 if(!window)return 7;SetLayeredWindowAttributes(window,0,230,LWA_ALPHA);SetTimer(window,1,100,nullptr);
 MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
 if(title_font)DeleteObject(title_font);if(value_font)DeleteObject(value_font);CloseHandle(stop_event);CloseHandle(lock);CloseHandle(process);return 0;
}
