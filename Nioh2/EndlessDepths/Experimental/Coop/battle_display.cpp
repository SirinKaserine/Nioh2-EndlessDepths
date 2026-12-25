#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cwchar>
#include <cstring>
#include <algorithm>
#include "battle_display_state.hpp"
#include "display_rules.hpp"
#include "../../Source/nioh_hud_style.hpp"
#include "../../Source/overlay_poll.hpp"
#include "../../Source/framework_counters.hpp"
static DWORD game_pid;
static HANDLE game_process,mapping;
static const CoopDisplayState* state;
static CoopDisplayState snapshot{};
static HWND game_window,window;
static HFONT font,title_font;static int font_height=0;
static HDC surface;static HBITMAP bitmap;static HGDIOBJ original_bitmap;
static int surface_width=0,surface_height=0;
static bool shown=false;static RECT last_position{};
static unsigned poll_interval=50;
static void polling(bool foreground,bool active){auto ms=endless::overlay_poll_ms(foreground,active);if(ms!=poll_interval){SetTimer(window,1,ms,nullptr);poll_interval=ms;}}
static endless::coop::PanelToggle panel;
static BOOL CALLBACK find_game(HWND w,LPARAM){DWORD pid=0;GetWindowThreadProcessId(w,&pid);if(pid==game_pid&&IsWindowVisible(w)&&!GetWindow(w,GW_OWNER)){game_window=w;return FALSE;}return TRUE;}
static void fonts(int height){
 if(font_height==height)return;
 if(font)DeleteObject(font);if(title_font)DeleteObject(title_font);font_height=height;
 font=CreateFontW(-height,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"KaiTi");
 title_font=CreateFontW(-height*3/2,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"KaiTi");
}
static void fill(HDC dc,RECT r,COLORREF color){auto b=CreateSolidBrush(color);FillRect(dc,&r,b);DeleteObject(b);}
static void text(HDC dc,const wchar_t* value,RECT r,UINT flags=DT_LEFT,COLORREF color=RGB(229,226,215)){
 SetTextColor(dc,color);DrawTextW(dc,value,-1,&r,flags|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
}
static void render(HDC dc,int width,int height,const CoopDisplayState& data,bool expanded){
 RECT bounds{0,0,width,height};SetBkMode(dc,TRANSPARENT);auto old=SelectObject(dc,font);
 if(!expanded){
  fill(dc,bounds,RGB(1,2,3));
  if(data.halted){
   text(dc,L"同行同步已中止",{0,0,width,height/2},DT_RIGHT,RGB(213,197,148));
   text(dc,L"神篱离开后重新组房",{0,height/2,width,height},DT_RIGHT);
  }else draw_visit_counters(dc,bounds,data.encounter,data.session_total,font);
  SelectObject(dc,old);return;
 }
 fill(dc,bounds,RGB(16,17,15));int margin=width/26,top=height/8,row=height/9;
 auto pen=CreatePen(PS_SOLID,1,RGB(126,107,53));auto old_pen=SelectObject(dc,pen);auto old_brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
 Rectangle(dc,4,4,width-4,height-4);Rectangle(dc,9,9,width-9,height-9);
 for(int x:{14,width-14})for(int y:{14,height-14}){MoveToEx(dc,x-5,y,nullptr);LineTo(dc,x,y-5);LineTo(dc,x+5,y);LineTo(dc,x,y+5);LineTo(dc,x-5,y);}
 SelectObject(dc,title_font);text(dc,L"常世同行 · 无尽战绩",{margin,12,width-margin,top},DT_CENTER);
 SelectObject(dc,font);wchar_t line[128];
 swprintf(line,128,L"本轮击破  %u    本房最高  %u",data.kills,data.room_best);
 text(dc,line,{margin,top,width-margin,top+row},DT_LEFT,RGB(213,197,148));
 int cols[]={margin,width*46/100,width*64/100,width*81/100,width-margin};
 const wchar_t* headers[]={L"同行者",L"最高击破",L"完成轮数",L"往返延迟"};
 int y=top+row;fill(dc,{margin,y,width-margin,y+row},RGB(39,39,35));
 for(int i=0;i<4;++i)text(dc,headers[i],{cols[i]+8,y,cols[i+1]-8,y+row},i?DT_CENTER:DT_LEFT,RGB(188,175,139));
 y+=row;
 for(int i=0;i<3;++i){
  if(i%2==0)fill(dc,{margin,y,width-margin,y+row},RGB(28,29,25));
  if(data.steam[i]){
   wchar_t name[64];memcpy(name,data.names[i],sizeof name);name[63]=0;
   text(dc,name,{cols[0]+8,y,cols[1]-8,y+row});
   swprintf(line,128,L"%u",data.best[i]);text(dc,line,{cols[1],y,cols[2],y+row},DT_CENTER);
   swprintf(line,128,L"%u",data.runs[i]);text(dc,line,{cols[2],y,cols[3],y+row},DT_CENTER);
   if(data.steam[i]==data.local_account)wcscpy(line,L"本机");
   else if(data.rtt[i])swprintf(line,128,L"%u ms",data.rtt[i]);else wcscpy(line,L"—");
   text(dc,line,{cols[3],y,cols[4],y+row},DT_CENTER);
  }else text(dc,L"—",{cols[0]+8,y,cols[4],y+row});
  y+=row;
 }
 const wchar_t* status=data.halted?L"同步已中止 · 请用神篱离开后重新组房":data.phase==5?L"等待全队返回准备区":data.encounter?L"战斗仍在继续":L"奈落狱 深处  ∞";
 text(dc,status,{margin,y,width-margin,y+row},DT_CENTER,RGB(193,177,128));
 text(dc,L"Ctrl + V 查看 / 收起    Esc 关闭    联机不会暂停",{margin,height-row-8,width-margin,height-12},DT_CENTER,RGB(169,168,158));
 SelectObject(dc,old);SelectObject(dc,old_pen);SelectObject(dc,old_brush);DeleteObject(pen);
}
static void resize_surface(HDC reference,int width,int height){
 if(surface&&surface_width==width&&surface_height==height)return;
 if(surface){SelectObject(surface,original_bitmap);DeleteObject(bitmap);DeleteDC(surface);}
 surface=CreateCompatibleDC(reference);bitmap=CreateCompatibleBitmap(reference,width,height);original_bitmap=SelectObject(surface,bitmap);surface_width=width;surface_height=height;
}
static void tick(){
 if(WaitForSingleObject(game_process,0)==WAIT_OBJECT_0){DestroyWindow(window);return;}
 if(!state){wchar_t name[128];swprintf(name,128,L"Local\\EndlessDepths.CoopDisplay.%lu",game_pid);mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,name);if(mapping){state=static_cast<const CoopDisplayState*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,sizeof(CoopDisplayState)));if(!state){CloseHandle(mapping);mapping=nullptr;}}}
 if(!IsWindow(game_window)){game_window=nullptr;EnumWindows(find_game,0);}
 DWORD front=0;GetWindowThreadProcessId(GetForegroundWindow(),&front);
 bool foreground=front==game_pid&&game_window&&!IsIconic(game_window);
 bool visible=state&&state->version==3&&state->visible;
 polling(foreground,visible);
 bool dirty=panel.update(foreground,visible,foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState('V')&0x8000),foreground&&(GetAsyncKeyState(VK_ESCAPE)&0x8000));
 if(!foreground||!visible){if(shown){ShowWindow(window,SW_HIDE);shown=false;}return;}
 long seq=state->sequence;MemoryBarrier();CoopDisplayState copy;memcpy(&copy,state,sizeof copy);MemoryBarrier();if((seq&1)||seq!=state->sequence)return;
 // Collapsed HUD ignores all records, names and RTT changes: no redraw on pings.
 if(panel.open){auto previous=snapshot;previous.sequence=copy.sequence;dirty|=memcmp(&previous,&copy,sizeof copy)!=0;}
 else dirty|=snapshot.encounter!=copy.encounter||snapshot.session_total!=copy.session_total||snapshot.halted!=copy.halted;
 snapshot=copy;
 if(!panel.open&&(!copy.in_depth||framework_counters(game_pid))){if(shown){ShowWindow(window,SW_HIDE);shown=false;}return;}
 RECT r{};POINT origin{};GetClientRect(game_window,&r);ClientToScreen(game_window,&origin);
 int height=std::max(14,MulDiv(panel.open?26:28,r.bottom,1080));dirty|=height!=font_height;fonts(height);
 RECT pos=panel.open?RECT{origin.x+MulDiv(480,r.right,1920),origin.y+MulDiv(220,r.bottom,1080),MulDiv(960,r.right,1920),MulDiv(630,r.bottom,1080)}:
  RECT{origin.x+MulDiv(1390,r.right,1920),origin.y+MulDiv(286,r.bottom,1080),MulDiv(480,r.right,1920),MulDiv(92,r.bottom,1080)};
 bool moved=memcmp(&pos,&last_position,sizeof pos)!=0;
 if(moved||!shown)SetWindowPos(window,HWND_TOPMOST,pos.left,pos.top,pos.right,pos.bottom,SWP_NOACTIVATE|SWP_SHOWWINDOW);
 if(dirty||moved||!shown)InvalidateRect(window,nullptr,FALSE);
 last_position=pos;shown=true;
}
static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_TIMER){tick();return 0;}
 if(msg==WM_PAINT){
  PAINTSTRUCT ps;auto dc=BeginPaint(w,&ps);RECT r{};GetClientRect(w,&r);resize_surface(dc,r.right,r.bottom);
  render(surface,r.right,r.bottom,snapshot,panel.open);BitBlt(dc,0,0,r.right,r.bottom,surface,0,0,SRCCOPY);EndPaint(w,&ps);return 0;
 }
 if(msg==WM_NCHITTEST)return HTTRANSPARENT;if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;if(msg==WM_ERASEBKGND)return 1;
 if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}return DefWindowProcW(w,msg,wp,lp);
}
static int preview(const wchar_t* path){
 auto dc=CreateCompatibleDC(nullptr);BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),960,-630,1,32,BI_RGB,0,0,0,0,0};void* pixels=nullptr;
 auto dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);if(!dib)return 6;auto old=SelectObject(dc,dib);fonts(26);
 CoopDisplayState demo;demo.encounter=8;demo.kills=7;demo.session_total=27;demo.in_depth=1;demo.room_best=16;demo.local_account=1;
 for(int i=0;i<3;++i){demo.steam[i]=i+1;demo.best[i]=16+i*7;demo.runs[i]=3+i;demo.rtt[i]=38+i*12;}
 wcscpy(demo.names[0],L"阿秀");wcscpy(demo.names[1],L"同行者 · 长名字显示测试");wcscpy(demo.names[2],L"Suzuka");
 render(dc,960,630,demo,true);
 BITMAPFILEHEADER header{};header.bfType=0x4d42;header.bfOffBits=sizeof header+sizeof(BITMAPINFOHEADER);header.bfSize=header.bfOffBits+960*630*4;
 auto file=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,0,nullptr);DWORD n=0;
 bool ok=file!=INVALID_HANDLE_VALUE&&WriteFile(file,&header,sizeof header,&n,nullptr)&&WriteFile(file,&info.bmiHeader,sizeof info.bmiHeader,&n,nullptr)&&WriteFile(file,pixels,960*630*4,&n,nullptr);
 if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);SelectObject(dc,old);DeleteObject(dib);DeleteDC(dc);return ok?0:7;
}
int wmain(int argc,wchar_t** argv){
 if(argc==3&&!wcscmp(argv[1],L"--preview"))return preview(argv[2]);
 if(argc!=3)return 2;game_pid=wcstoul(argv[1],nullptr,10);
 game_process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,game_pid);if(!game_process)return 3;
 wchar_t path[32768];DWORD length=32768;if(!QueryFullProcessImageNameW(game_process,0,path,&length)||_wcsicmp(path,argv[2]))return 4;
 wchar_t name[128];swprintf(name,128,L"Local\\EndlessDepths.CoopDisplay.Lock.%lu",game_pid);auto lock=CreateMutexW(nullptr,FALSE,name);if(GetLastError()==ERROR_ALREADY_EXISTS)return 0;
 if(auto dpi=GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext"))reinterpret_cast<BOOL(WINAPI*)(HANDLE)>(dpi)((HANDLE)-4);
 WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=proc;wc.lpszClassName=L"EndlessDepthsCoopDisplay";RegisterClassW(&wc);
 window=CreateWindowExW(WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,wc.lpszClassName,L"Endless Co-op Records",WS_POPUP,0,0,480,280,nullptr,nullptr,wc.hInstance,nullptr);
 if(!window)return 5;SetLayeredWindowAttributes(window,RGB(1,2,3),255,LWA_COLORKEY);SetTimer(window,1,50,nullptr);
 MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
 if(surface){SelectObject(surface,original_bitmap);DeleteObject(bitmap);DeleteDC(surface);}
 if(font)DeleteObject(font);if(title_font)DeleteObject(title_font);if(state)UnmapViewOfFile(state);if(mapping)CloseHandle(mapping);CloseHandle(lock);CloseHandle(game_process);return 0;
}
