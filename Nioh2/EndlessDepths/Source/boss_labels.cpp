#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cwchar>
#include "boss_label_state.hpp"
#include "nioh_hud_style.hpp"
#include "overlay_poll.hpp"
#include "framework_counters.hpp"
static DWORD game_pid;static HANDLE game_process,ready_event,mapping;
static const BossLabelState* state;static HWND game_window,name_window,record_window;
static HFONT name_font,record_font;static int name_height,record_height;
static wchar_t name_text[64]{};static uint32_t record_ordinal=0,record_total=0;
struct LabelSurface{
 HDC dc=nullptr;HBITMAP bitmap=nullptr;HGDIOBJ original=nullptr;int width=0,height=0;
 void close(){if(dc){SelectObject(dc,original);DeleteObject(bitmap);DeleteDC(dc);dc=nullptr;}}
 void resize(HDC target,int w,int h){if(dc&&width==w&&height==h)return;close();dc=CreateCompatibleDC(target);bitmap=CreateCompatibleBitmap(target,w,h);original=SelectObject(dc,bitmap);width=w;height=h;}
};
static LabelSurface name_surface,record_surface;
#include "boss_search_window.hpp"
static BOOL CALLBACK find_game(HWND w,LPARAM){DWORD pid=0;GetWindowThreadProcessId(w,&pid);if(pid==game_pid&&IsWindowVisible(w)&&!GetWindow(w,GW_OWNER)){game_window=w;return FALSE;}return TRUE;}
static void update_font(HFONT& font,int& previous,int height,const wchar_t* family){
 if(height<14)height=14;if(height==previous)return;if(font)DeleteObject(font);previous=height;
 font=CreateFontW(-height,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,family);
}
struct PlacementCache{RECT rect{};bool placed=false,shown=false;};
static PlacementCache name_cache,record_cache;
static unsigned poll_interval=50;
static void polling(bool foreground,bool active){auto ms=endless::overlay_poll_ms(foreground,active);if(ms!=poll_interval){SetTimer(name_window,1,ms,nullptr);poll_interval=ms;}}
static void hide(HWND w,PlacementCache& cache){if(cache.shown){ShowWindow(w,SW_HIDE);cache.shown=false;}}
static void position(HWND w,PlacementCache& cache,const RECT& r,const POINT& origin,int x,int y,int width,int height,bool dirty){
 RECT next{origin.x+MulDiv(x,r.right,1920),origin.y+MulDiv(y,r.bottom,1080),MulDiv(width,r.right,1920),MulDiv(height,r.bottom,1080)};
 bool changed=!cache.placed||memcmp(&next,&cache.rect,sizeof next)!=0;
 if(changed||!cache.shown)SetWindowPos(w,HWND_TOPMOST,next.left,next.top,next.right,next.bottom,SWP_NOACTIVATE|SWP_SHOWWINDOW);
 if(dirty||changed||!cache.shown)InvalidateRect(w,nullptr,FALSE);
 cache.rect=next;cache.placed=true;cache.shown=true;
}
static void tick(){
 if(WaitForSingleObject(game_process,0)==WAIT_OBJECT_0){DestroyWindow(name_window);return;}
 if(!state){wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.BossLabels.State.%lu",game_pid);mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,name);if(mapping){state=static_cast<const BossLabelState*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,sizeof(BossLabelState)));if(!state){CloseHandle(mapping);mapping=nullptr;}}}
 if(!IsWindow(game_window)){game_window=nullptr;EnumWindows(find_game,0);}
 search_tick();
 DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
 bool active=state&&state->version==3&&(state->visible||state->records_visible);
 polling(foreground==game_pid,active||search_window);
 if(!state||state->version!=3||foreground!=game_pid||!game_window||IsIconic(game_window)){hide(name_window,name_cache);hide(record_window,record_cache);return;}
 if(!active){hide(name_window,name_cache);hide(record_window,record_cache);return;}
 RECT r{};POINT origin{};GetClientRect(game_window,&r);ClientToScreen(game_window,&origin);
 if(state->visible){
  wchar_t next[64];memcpy(next,state->text,sizeof next);next[63]=0;bool dirty=wcscmp(next,name_text)!=0;memcpy(name_text,next,sizeof next);
  update_font(name_font,name_height,MulDiv(34,r.bottom,1080),L"KaiTi");
  position(name_window,name_cache,r,origin,568,914,600,48,dirty);
 }else hide(name_window,name_cache);
 long seq=state->record_sequence;MemoryBarrier();
 bool show=state->records_visible&&!framework_counters(game_pid);uint32_t ordinal=state->ordinal,total=state->session_total;
 MemoryBarrier();if((seq&1)||seq!=state->record_sequence)return;
 if(show){
  bool dirty=ordinal!=record_ordinal||total!=record_total;record_ordinal=ordinal;record_total=total;
  update_font(record_font,record_height,MulDiv(28,r.bottom,1080),L"KaiTi");
  position(record_window,record_cache,r,origin,1390,286,480,92,dirty);
 }else hide(record_window,record_cache);
}
static void draw(HDC dc,const wchar_t* text,RECT r,UINT align,COLORREF color){
 RECT shadow=r;OffsetRect(&shadow,2,2);SetTextColor(dc,RGB(10,10,10));DrawTextW(dc,text,-1,&shadow,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
 SetTextColor(dc,color);DrawTextW(dc,text,-1,&r,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
}
static LRESULT CALLBACK window_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_TIMER){tick();return 0;}
 if(msg==WM_PAINT){
  PAINTSTRUCT ps;auto target=BeginPaint(w,&ps);RECT r{};GetClientRect(w,&r);
  auto& surface=w==record_window?record_surface:name_surface;surface.resize(target,r.right,r.bottom);auto dc=surface.dc;
  SetDCBrushColor(dc,RGB(1,2,3));FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));SetBkMode(dc,TRANSPARENT);
  if(w==record_window)draw_visit_counters(dc,r,record_ordinal,record_total,record_font);
  else{auto old=SelectObject(dc,name_font);draw(dc,name_text,r,DT_LEFT,RGB(240,238,228));SelectObject(dc,old);}
  BitBlt(target,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);EndPaint(w,&ps);return 0;
 }
 if(msg==WM_NCHITTEST)return HTTRANSPARENT;if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;if(msg==WM_ERASEBKGND)return 1;
 if(msg==WM_DESTROY&&w==name_window){ResetEvent(ready_event);PostQuitMessage(0);return 0;}return DefWindowProcW(w,msg,wp,lp);
}
static int counter_preview(const wchar_t* path,uint32_t ordinal,uint32_t total){
 const int width=530,height=124;auto dc=CreateCompatibleDC(nullptr);BITMAPINFO info{};
 info.bmiHeader={sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB,0,0,0,0,0};void* pixels=nullptr;
 auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);if(!bitmap)return 6;auto old=SelectObject(dc,bitmap);
 SetDCBrushColor(dc,RGB(30,28,23));RECT bounds{0,0,width,height};FillRect(dc,&bounds,(HBRUSH)GetStockObject(DC_BRUSH));
 update_font(record_font,record_height,28,L"KaiTi");draw_visit_counters(dc,{25,16,505,108},ordinal,total,record_font);
 BITMAPFILEHEADER header{};header.bfType=0x4d42;header.bfOffBits=sizeof header+sizeof(BITMAPINFOHEADER);header.bfSize=header.bfOffBits+width*height*4;
 auto file=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,0,nullptr);DWORD written=0;
 bool ok=file!=INVALID_HANDLE_VALUE&&WriteFile(file,&header,sizeof header,&written,nullptr)&&WriteFile(file,&info.bmiHeader,sizeof info.bmiHeader,&written,nullptr)&&WriteFile(file,pixels,width*height*4,&written,nullptr);
 if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);DeleteObject(record_font);return ok?0:7;
}
int wmain(int argc,wchar_t** argv){
 if(argc>=3&&!wcscmp(argv[1],L"--preview"))return counter_preview(argv[2],argc>3?wcstoul(argv[3],nullptr,10):8,argc>4?wcstoul(argv[4],nullptr,10):27);
 if(argc!=3)return 2;game_pid=wcstoul(argv[1],nullptr,10);
 game_process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,game_pid);if(!game_process)return 3;
 wchar_t path[32768];DWORD length=32768;if(!QueryFullProcessImageNameW(game_process,0,path,&length)||_wcsicmp(path,argv[2]))return 4;
 wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.BossLabels.Lock.%lu",game_pid);auto lock=CreateMutexW(nullptr,FALSE,name);if(GetLastError()==ERROR_ALREADY_EXISTS)return 0;
 swprintf(name,120,L"Local\\EndlessDepths.BossLabels.Ready.%lu",game_pid);ready_event=CreateEventW(nullptr,TRUE,FALSE,name);if(!ready_event)return 5;
 if(auto dpi=GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext"))reinterpret_cast<BOOL(WINAPI*)(HANDLE)>(dpi)((HANDLE)-4);
 WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=window_proc;wc.lpszClassName=L"EndlessDepthsBossLabels";RegisterClassW(&wc);
 auto create=[&](const wchar_t* title){auto w=CreateWindowExW(WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,wc.lpszClassName,title,WS_POPUP,0,0,600,48,nullptr,nullptr,wc.hInstance,nullptr);if(w)SetLayeredWindowAttributes(w,RGB(1,2,3),255,LWA_COLORKEY);return w;};
 name_window=create(L"Endless Depths Boss Labels");record_window=create(L"Endless Depths Run Records");if(!name_window||!record_window)return 6;
 SetEvent(ready_event);SetTimer(name_window,1,50,nullptr);
 MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){if(search_window&&IsDialogMessageW(search_window,&msg))continue;TranslateMessage(&msg);DispatchMessageW(&msg);}
 close_search();ResetEvent(ready_event);DestroyWindow(record_window);name_surface.close();record_surface.close();if(name_font)DeleteObject(name_font);if(record_font)DeleteObject(record_font);if(state)UnmapViewOfFile(state);if(mapping)CloseHandle(mapping);CloseHandle(ready_event);CloseHandle(lock);CloseHandle(game_process);return 0;
}
