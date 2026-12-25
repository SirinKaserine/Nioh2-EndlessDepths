#pragma once
// The 1-pixel child is an IME endpoint owned by the game window. The search
// field, text and caret visible to the player use native Nioh menu layouts.
inline HHOOK manager_messages=nullptr;
inline std::atomic<HWND> edit_window{nullptr};
inline std::atomic_bool want_input{false},finish_input{false};
inline std::atomic<int> wheel_moves[2]{};
inline std::mutex query_lock;
inline std::wstring typed_query;
inline std::atomic<unsigned> text_revision{0};
inline UINT_PTR edit_tag=0x4e4d46;
inline void copy_query(HWND h){
 wchar_t buf[128]{};GetWindowTextW(h,buf,128);
 std::lock_guard<std::mutex> lock(query_lock);if(typed_query!=buf){typed_query=buf;text_revision.fetch_add(1);}
}
inline LRESULT CALLBACK input_proc(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR){
 if(msg==WM_GETDLGCODE)return DLGC_WANTALLKEYS|DLGC_WANTCHARS;
 if(msg==WM_KEYDOWN&&(w==VK_RETURN||w==VK_ESCAPE)){
  HIMC im=ImmGetContext(h);bool composing=im&&ImmGetCompositionStringW(im,GCS_COMPSTR,nullptr,0)>0;
  if(im)ImmReleaseContext(h,im);
  if(!composing){copy_query(h);finish_input=true;return 0;}
 }
 if(msg==WM_NCDESTROY){RemoveWindowSubclass(h,input_proc,id);edit_window=nullptr;}
 auto result=DefSubclassProc(h,msg,w,l);
 if(msg==WM_CHAR||msg==WM_SETTEXT||msg==WM_PASTE||msg==WM_CUT||msg==WM_KEYDOWN||msg==WM_CLEAR||msg==WM_IME_COMPOSITION)copy_query(h);
 return result;
}
inline void sync_input(HWND owner){
 HWND edit=edit_window.load();
 if(!want_input.load()){
  if(edit){if(GetFocus()==edit)SetFocus(owner);DestroyWindow(edit);}return;
 }
 if(edit||GetForegroundWindow()!=owner)return;
 RECT rect{};GetClientRect(owner,&rect);float k=std::min(rect.right/1920.f,rect.bottom/1080.f);
 int x=int((rect.right-1920*k)/2+105*k),y=int((rect.bottom-1080*k)/2+198*k);
 edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,x,y,1,1,owner,nullptr,nullptr,nullptr);
 if(!edit||!SetWindowSubclass(edit,input_proc,edit_tag,0)){if(edit)DestroyWindow(edit);finish_input=true;return;}
 edit_window=edit;SendMessageW(edit,EM_SETLIMITTEXT,95,0);
 std::wstring initial;{std::lock_guard<std::mutex> lock(query_lock);initial=typed_query;}
 SetWindowTextW(edit,initial.c_str());SendMessageW(edit,EM_SETSEL,initial.size(),initial.size());
 ImmAssociateContextEx(edit,nullptr,IACE_DEFAULT);SetFocus(edit);
}
inline LRESULT CALLBACK manager_message(int code,WPARAM removed,LPARAM data){
 if(code==HC_ACTION&&removed==PM_REMOVE){
  auto& msg=*reinterpret_cast<MSG*>(data);HWND h=game_window.load();
  if(h&&panel_open.load()){
   if(want_input.load()!=(edit_window.load()!=nullptr))sync_input(h);
   if(msg.message==WM_MOUSEWHEEL&&(msg.hwnd==h||msg.hwnd==edit_window.load())&&foreground()){
    RECT r{};POINT p{short(LOWORD(msg.lParam)),short(HIWORD(msg.lParam))};GetClientRect(h,&r);ScreenToClient(h,&p);
    float k=std::min(r.right/1920.f,r.bottom/1080.f);
    if(k>0){float x=(p.x-(r.right-1920*k)/2)/k,y=(p.y-(r.bottom-1080*k)/2)/k;
     if(x>=55&&x<1865&&y>=146&&y<944){wheel_moves[x>=694].fetch_sub(short(HIWORD(msg.wParam)));msg.message=WM_NULL;}}
   }
  }
 }
 return CallNextHookEx(nullptr,code,removed,data);
}
inline bool start_input_hook(){
 auto thread=GetWindowThreadProcessId(game_window.load(),nullptr);manager_messages=SetWindowsHookExW(WH_GETMESSAGE,manager_message,nullptr,thread);return manager_messages!=nullptr;
}
inline void request_input(bool on,const std::wstring& query){
 if(on){std::lock_guard<std::mutex> lock(query_lock);typed_query=query;}
 want_input=on;finish_input=false;PostMessageW(game_window.load(),WM_NULL,0,0);
}
inline void stop_input_hook(){
 want_input=false;finish_input=false;
 if(auto h=edit_window.load())PostMessageW(h,WM_CLOSE,0,0);
 if(manager_messages){UnhookWindowsHookEx(manager_messages);manager_messages=nullptr;}
 for(auto& w:wheel_moves)w.store(0);
}
