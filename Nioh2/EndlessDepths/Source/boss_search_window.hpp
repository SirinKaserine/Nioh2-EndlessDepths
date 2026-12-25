#include <imm.h>
#include "boss_search_state.hpp"
static HANDLE search_mapping;
static BossSearchState* search_state;
static HWND search_window,search_edit;
static HFONT search_font;
static WNDPROC original_edit_proc;
static long shown_search;
static ULONGLONG next_search_map_try,ime_commit_time;
static bool ime_composing,ime_enter;
static void end_search(bool submit,bool return_focus=true){
 if(!search_window)return;
 bool owned_focus=GetForegroundWindow()==search_window;
 if(search_state&&shown_search&&search_state->request_id==shown_search){
  wchar_t query[64]{};GetWindowTextW(GetDlgItem(search_window,10),query,64);
  memcpy(search_state->result,query,sizeof query);
  InterlockedExchange(&search_state->response_status,submit?1:2);
  InterlockedExchange(&search_state->response_id,shown_search);
 }
 auto old=search_window;search_window=nullptr;search_edit=nullptr;DestroyWindow(old);
 if(return_focus&&owned_focus&&IsWindow(game_window))SetForegroundWindow(game_window);
}
static LRESULT CALLBACK search_edit_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_IME_STARTCOMPOSITION)ime_composing=true;
 if(msg==WM_IME_ENDCOMPOSITION)ime_composing=false;
 if(msg==WM_IME_COMPOSITION&&(lp&GCS_RESULTSTR))ime_commit_time=GetTickCount64();
 if(msg==WM_GETDLGCODE&&lp){auto key=reinterpret_cast<MSG*>(lp);if(key->wParam==VK_RETURN||key->wParam==VK_ESCAPE)return DLGC_WANTALLKEYS;}
 if(msg==WM_KEYDOWN){
  if(wp=='A'&&(GetKeyState(VK_CONTROL)&0x8000)){SendMessageW(w,EM_SETSEL,0,-1);return 0;}
  if(wp==VK_RETURN||wp==VK_ESCAPE){
   auto imc=ImmGetContext(w);bool composition=ime_composing||(imc&&ImmGetCompositionStringW(imc,GCS_COMPSTR,nullptr,0)>0);if(imc)ImmReleaseContext(w,imc);
   if(composition){ime_enter=true;return CallWindowProcW(original_edit_proc,w,msg,wp,lp);}
   if(ime_enter||(wp==VK_RETURN&&GetTickCount64()-ime_commit_time<160))return 0;
   end_search(wp==VK_RETURN);return 0;
  }
 }
 if(msg==WM_KEYUP&&(wp==VK_RETURN||wp==VK_ESCAPE))ime_enter=false;
 if(msg==WM_CHAR&&(wp==VK_RETURN||wp==VK_ESCAPE))return 0;
 return CallWindowProcW(original_edit_proc,w,msg,wp,lp);
}
static LRESULT CALLBACK search_window_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_COMMAND){if(LOWORD(wp)==1){end_search(true);return 0;}if(LOWORD(wp)==2){end_search(false);return 0;}}
 if(msg==WM_CLOSE){end_search(false);return 0;}
 if(msg==WM_SETFOCUS&&search_edit){SetFocus(search_edit);return 0;}
 return DefWindowProcW(w,msg,wp,lp);
}
static void open_search(long request){
 WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=search_window_proc;
 wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);wc.lpszClassName=L"EndlessDepthsBossSearch";
 RegisterClassW(&wc);
 if(!search_font)search_font=CreateFontW(-20,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
 RECT game{};GetWindowRect(game_window,&game);RECT rect{0,0,600,192};
 AdjustWindowRectEx(&rect,WS_POPUP|WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_TOPMOST|WS_EX_TOOLWINDOW);
 auto w=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,wc.lpszClassName,L"搜索 Boss",WS_POPUP|WS_CAPTION|WS_SYSMENU,
  (game.left+game.right-(rect.right-rect.left))/2,(game.top+game.bottom-(rect.bottom-rect.top))/2,
  rect.right-rect.left,rect.bottom-rect.top,game_window,nullptr,wc.hInstance,nullptr);
 if(!w){InterlockedExchange(&search_state->response_status,2);InterlockedExchange(&search_state->response_id,request);shown_search=request;return;}
 search_window=w;shown_search=request;ime_composing=ime_enter=false;ime_commit_time=0;
 auto control=[&](const wchar_t* type,const wchar_t* text,DWORD style,int x,int y,int width,int height,int id){
  auto child=CreateWindowExW(0,type,text,WS_CHILD|WS_VISIBLE|style,x,y,width,height,w,(HMENU)(INT_PTR)id,wc.hInstance,nullptr);
  SendMessageW(child,WM_SETFONT,(WPARAM)search_font,TRUE);return child;};
 control(L"STATIC",L"中文、拼音或首字母，支持名字中间的词",0,20,16,560,28,0);
 search_edit=control(L"EDIT",search_state->initial,WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL,20,54,560,34,10);
 SendMessageW(search_edit,EM_SETLIMITTEXT,63,0);
 original_edit_proc=(WNDPROC)SetWindowLongPtrW(search_edit,GWLP_WNDPROC,(LONG_PTR)search_edit_proc);
 control(L"STATIC",L"例：三 / li san / ztls　　留空可取消搜索筛选",0,20,98,560,26,0);
 control(L"BUTTON",L"搜索",WS_TABSTOP|BS_DEFPUSHBUTTON,360,142,104,34,1);
 control(L"BUTTON",L"取消",WS_TABSTOP|BS_PUSHBUTTON,476,142,104,34,2);
 ShowWindow(w,SW_SHOW);SetForegroundWindow(w);SetFocus(search_edit);SendMessageW(search_edit,EM_SETSEL,0,-1);
}
static void search_tick(){
 if(!search_state&&GetTickCount64()>=next_search_map_try){
  next_search_map_try=GetTickCount64()+1000;wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.BossSearch.State.%lu",game_pid);
  search_mapping=OpenFileMappingW(FILE_MAP_READ|FILE_MAP_WRITE,FALSE,name);
  if(search_mapping){search_state=static_cast<BossSearchState*>(MapViewOfFile(search_mapping,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof(BossSearchState)));
   if(!search_state){CloseHandle(search_mapping);search_mapping=nullptr;}
   else if(search_state->version==1)InterlockedExchange(&search_state->renderer_pid,GetCurrentProcessId());}
 }
 if(!search_state||search_state->version!=1)return;
 long request=search_state->request_id;MemoryBarrier();
 if(search_window&&request!=shown_search)end_search(false,false);
 if(request&&request!=shown_search&&IsWindow(game_window)){DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);if(foreground==game_pid)open_search(request);}
}
static void close_search(){
 end_search(false,false);
 if(search_state){InterlockedCompareExchange(&search_state->renderer_pid,0,GetCurrentProcessId());UnmapViewOfFile(search_state);}
 if(search_mapping)CloseHandle(search_mapping);if(search_font)DeleteObject(search_font);
}
