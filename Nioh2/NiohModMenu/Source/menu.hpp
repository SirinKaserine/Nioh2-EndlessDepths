#pragma once
#include <cmath>
#include <memory>
#include <commctrl.h>
#include <imm.h>
#include <xinput.h>
#include "system_rows.hpp"

namespace nm {
inline uintptr_t base;
inline std::atomic_bool panel_open{false};
inline std::atomic<HWND> game_window{nullptr};
template<class T>T mem(uintptr_t address){return *reinterpret_cast<const T*>(address);}
template<class F>F native(uintptr_t offset){return reinterpret_cast<F>(base+offset);}
template<class F>F method(uintptr_t object,unsigned slot){return reinterpret_cast<F>(mem<uintptr_t>(mem<uintptr_t>(object)+slot));}
using Tick=uintptr_t(*)(uintptr_t,uintptr_t);
using Confirm=void(*)(uintptr_t);
using Visible=void(*)(uintptr_t,bool);
inline Tick stock_tick,stock_choices;
inline Confirm stock_confirm,stock_release;
inline Visible stock_display,stock_enable;
inline uintptr_t ui_object(unsigned field){auto ui=mem<uintptr_t>(base+0x1e66400);return ui?mem<uintptr_t>(ui+field):0;}

struct alignas(16) Point {float x=0,y=0,z=0,w=1;};
inline uintptr_t node_for(uintptr_t layout,int id){return native<uintptr_t(*)(uintptr_t,int)>(0x10e5860)(layout,id);}
inline void show(uintptr_t l,int id,bool on){native<bool(*)(uintptr_t,int,bool)>(0x10f2d20)(l,id,on);}
inline void label(uintptr_t l,int id,const std::wstring& s){native<bool(*)(uintptr_t,int,const wchar_t*,int)>(0x10f2390)(l,id,s.c_str(),int(s.size()+1));}
inline bool position(uintptr_t l,int id,Point& out){
 auto node=node_for(l,id),ui=mem<uintptr_t>(base+0x1f21850);if(!node||!ui)return false;
 auto t=mem<uintptr_t>(node+0xe8);float w=mem<float>(ui+0x288),h=mem<float>(ui+0x28c);
 if(!t||w<=0||h<=0)return false;
 out={mem<float>(t+0x30)*1920.f/w,mem<float>(t+0x34)*1080.f/h,mem<float>(t+0x38),1};
 return std::isfinite(out.x)&&std::isfinite(out.y);
}
inline void locate(uintptr_t l,int id,const Point& p){native<bool(*)(uintptr_t,int,const Point*,bool)>(0x10f1970)(l,id,&p,false);}
inline void layout_visible(uintptr_t l,bool on){if(l){native<Visible>(0x10f0cf0)(l,on);native<Visible>(0x10f3620)(l,on);}}
inline int group(int action){return mem<int>(base+0x16dd6a4+12*action);}
inline int selected(uintptr_t cursor){return method<int(*)(uintptr_t)>(cursor,0x50)(cursor);}
inline void select(uintptr_t cursor,int i){method<void(*)(uintptr_t,int)>(cursor,0x58)(cursor,i);}
inline bool key(int vk){return (GetAsyncKeyState(vk)&0x8000)!=0;}
inline bool foreground(){return game_window.load()==GetForegroundWindow();}
inline void log(const char*);
inline uintptr_t root_layout=0,aux=0,dialog=0,parent_page=0;
inline bool aux_on=false,aux_ready=false,root_ready=false,closing=false;
inline Point original[system_rows::count]{};
inline bool mod_focus=false;
inline bool click_ready=false;
inline int pointer_row=-1;
inline system_rows::Focus before_keys{-1,false};
using PointerTick=void(*)(uintptr_t,uintptr_t);
using HitTest=void(*)(uintptr_t,uintptr_t,int*,int*);
inline PointerTick stock_pointer;
inline HitTest stock_hit;

inline void sync_row_fade(){
 if(!aux_ready||!root_layout)return;
 // Opening a child page fades group 9. Entering/leaving System fades the
 // individual rows instead. The text getter stays opaque in both cases,
 // so use the row divider's local fade and the group's inherited fade.
 const auto alpha=native<bool(*)(uintptr_t,uint8_t*,int)>(0x10e5940);
 uint8_t container=0,line=0;
 if(alpha(root_layout,&container,9)&&alpha(root_layout,&line,20))
  native<bool(*)(uintptr_t,int,uint8_t)>(0x10f11d0)(aux,9,system_rows::opacity(container,line));
}
inline void display_aux(bool on){
 if(aux&&on!=aux_on){if(on)sync_row_fade();layout_visible(aux,on);aux_on=on;}
}
inline void release_aux(){
 if(aux){native<void(*)(uintptr_t)>(0x10e20d0)(aux);aux=0;}
 aux_on=aux_ready=mod_focus=root_ready=click_ready=false;
 pointer_row=-1;before_keys={-1,false};
}
inline void decorate_root(uintptr_t menu,bool opening=false){
 auto l=mem<uintptr_t>(menu+0x98);
 if(!l)return;
 if(l!=root_layout){release_aux();root_layout=l;}
 if(!aux){aux=native<uintptr_t(*)(float,int,int)>(0x10e1d10)(mem<float>(l+0x58),0x4e69b,mem<int>(l+0x5c));if(!aux)return;layout_visible(aux,false);}
 if(!root_ready){
  if(!node_for(l,21)||!node_for(aux,21))return;
  for(int i=0;i<system_rows::count;++i)if(!position(l,group(i),original[i]))return;
  const float step=original[1].y-original[2].y;
  if(step<15||step>100)return;
  // Only MOD is extra. All stock actions keep their native caption, hit
  // area, enabled state and child-page transition.
  for(int id=0;id<=54;++id)show(aux,id,id==9||id==12||id==19||id==20||id==21);
  locate(aux,19,original[2]);label(aux,21,L"MOD 设置");
  aux_ready=root_ready=true;
  opening=true;
 }
 if(opening){
  for(int i=2;i<system_rows::count;++i){
   Point pt=original[i];pt.y+=original[2].y-original[1].y;
   locate(l,group(i),pt);
  }
  show(l,51,false);
 }
}
inline bool anchor(uintptr_t layout,int id,Point& pt){
 return layout&&native<bool(*)(uintptr_t,Point*,int)>(0x10e68b0)(layout,&pt,id)
  &&std::isfinite(pt.x)&&std::isfinite(pt.y);
}
inline bool focus_position(uintptr_t menu,Point& pt){
 // The action ID skips the unavailable language row in a mission. It is
 // not a visual index, and the last three group IDs are not consecutive.
 int action=mem<int>(menu+0x90);
 if(action<0||action>=system_rows::count)return false;
 return anchor(action==2&&mod_focus?aux:root_layout,group(action),pt);
}
inline void place_root_highlight(uintptr_t menu){
 Point pt,actual;
 if(!focus_position(menu,pt))return;
 // The stock selection animation still uses the original twelve Y values.
 if(!position(root_layout,49,actual)||std::abs(actual.y-pt.y)>.25f||std::abs(actual.x-pt.x)>.25f)
  locate(root_layout,49,pt);
}
inline void root_hit(uintptr_t menu,uintptr_t ctx,int* x,int* y){
 pointer_row=-1;
 if(root_ready&&!dialog&&x&&y&&mem<int>(menu+0x78)==2&&mem<uintptr_t>(menu+0x98)==root_layout){
  Point pt;
  if(anchor(aux,19,pt)){
   const float sx=native<float(*)()>(0x10e7130)(),sy=native<float(*)()>(0x10e7160)();
   const float pitch=original[1].y-original[2].y;
   if(sx>0&&sy>0)pointer_row=system_rows::hit(*x/sx,*y/sy,960+pt.x,540-pt.y,pitch);
   const int action=system_rows::action_for(pointer_row);
   if(action>=0&&anchor(root_layout,group(action),pt)){
    // Query the centre of the actual row, including when the pointer is
    // between caption and divider. Only the MOD entry shares a target.
    int probe=int(std::lround((540-pt.y)*sy));
    stock_hit(menu,ctx,x,&probe);return;
   }
  }
 }
 stock_hit(menu,ctx,x,y);
}
inline void root_pointer(uintptr_t menu,uintptr_t ctx){
 pointer_row=-1;
 stock_pointer(menu,ctx);
 if(!root_ready||dialog||mem<int>(menu+0x78)!=2||mem<uintptr_t>(menu+0x98)!=root_layout)return;
 auto cursor=mem<uintptr_t>(menu+0x80);if(!cursor)return;
 int i=selected(cursor);
 if(i!=2)mod_focus=false;
 else if(pointer_row==2||pointer_row==3)mod_focus=pointer_row==2;
 // Snapshot after native mouse hover but before key / pad autorepeat.
 before_keys={i,mod_focus};
}
inline void finish_navigation(uintptr_t menu,uintptr_t cursor){
 const int current=selected(cursor);
 if(current!=before_keys.cursor&&before_keys.cursor>=0){
  const auto next=system_rows::navigate(before_keys,current);
  mod_focus=next.mod;
  if(next.cursor!=current){
   select(cursor,next.cursor);
   native<void(*)(uintptr_t,bool)>(0xff7970)(menu,false);
  }
  if(next.mod||next.cursor!=current){
   Point pt;auto pointer=mem<uintptr_t>(menu+0x20);
   if(pointer&&focus_position(menu,pt))
    method<void(*)(uintptr_t,int,int)>(pointer,0xa0)(pointer,int(pt.x),int(pt.y));
  }
 }
 place_root_highlight(menu);
}

struct ChoiceItem{const wchar_t* text;bool marked;unsigned char pad[7];};
using Callback=void(*)(uintptr_t,unsigned,uintptr_t);
struct ChoiceDescription{ChoiceItem item[8];Callback callback;uintptr_t user;};
static_assert(sizeof(ChoiceDescription)==0x90);
#include "manager_page.hpp"
inline void root_confirm(uintptr_t menu){
 click_ready=false;
 if(root_ready&&!dialog&&mem<int>(menu+0x78)==2&&mem<uintptr_t>(menu+0x98)==root_layout){
  auto cursor=mem<uintptr_t>(menu+0x80);
  if(cursor&&selected(cursor)==2&&mod_focus){start_page(menu);return;}
  show(root_layout,51,true);
 }
 stock_confirm(menu);
}
inline void finish_click(uintptr_t menu){
 // Some bindings use the mouse only for hover. Accept one press on the
 // focused row if native handling did not already open a page. Never turn
 // a click on a disabled item or a drag into confirmation of the last row.
 if(!key(VK_LBUTTON)){click_ready=true;return;}
 if(!click_ready)return;
 click_ready=false;
 HWND h=game_window.load();RECT rect{};POINT p{};Point pt;
 if(!h||h!=GetForegroundWindow()||!GetClientRect(h,&rect)||
    !GetCursorPos(&p)||!ScreenToClient(h,&p)||!anchor(aux,19,pt))return;
 const float k=std::min(rect.right/1920.f,rect.bottom/1080.f);
 if(!(k>0))return;
 const float x=(p.x-rect.right*.5f)/k,y=(rect.bottom*.5f-p.y)/k;
 const int row=system_rows::hit(x,-y,pt.x,-pt.y,original[1].y-original[2].y);
 if(row>=0&&row==system_rows::visual(mem<int>(menu+0x90),mod_focus))
  root_confirm(menu);
}
inline void root_visibility(uintptr_t menu,bool on){
 if(!on||dialog){click_ready=false;display_aux(false);return;}
 decorate_root(menu,true);display_aux(aux_ready);
}
inline void root_display(uintptr_t menu,bool on){stock_display(menu,on);root_visibility(menu,on);}
inline void root_enable(uintptr_t menu,bool on){stock_enable(menu,on);root_visibility(menu,on);}
inline void root_release(uintptr_t menu){
 panel_open=false;stop_input_hook();destroy_panel();release_aux();root_layout=dialog=parent_page=0;stock_release(menu);
}
inline uintptr_t menu_tick(uintptr_t menu,uintptr_t context){
 release_reload_key();
 const int state=mem<int>(menu+0x78);
 if(state!=2||dialog)click_ready=false;
 if(dialog)return stock_tick(menu,context);
 if(state==2){
  decorate_root(menu);
  auto cursor=mem<uintptr_t>(menu+0x80);
  if(root_ready&&cursor)before_keys={selected(cursor),mod_focus};
 }
 auto result=stock_tick(menu,context);
 if(dialog)return result;
 const int next=mem<int>(menu+0x78);
 if(next==1||next==2){
  decorate_root(menu,next!=state);
  if(!root_ready)return result;
  if(next==1||next!=state)sync_row_fade();
  display_aux(aux_ready);
  auto cursor=mem<uintptr_t>(menu+0x80);
  if(next==2&&state==2&&cursor){
   finish_navigation(menu,cursor);
   finish_click(menu);
  }
  else place_root_highlight(menu);
 }else if(next&&next!=5&&aux_on)sync_row_fade();
 else display_aux(false);
 return result;
}
}
