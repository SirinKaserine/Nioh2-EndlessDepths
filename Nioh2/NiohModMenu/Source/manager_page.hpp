#pragma once
#include "skin_state.hpp"
#include "manager_model.hpp"
#include "manager_search.hpp"
#include "native_panel.hpp"

inline bool manager_confirm=false,manager_cancel=false;
inline ULONGLONG next_confirm=0,hover_wake=0;
inline std::array<bool,256> held_keys{};
inline WORD pad_before=0;
inline WORD read_pad(){
 static DWORD slot=XUSER_MAX_COUNT;static ULONGLONG retry=0;XINPUT_STATE state{};
 if(slot<XUSER_MAX_COUNT){if(XInputGetState(slot,&state)==ERROR_SUCCESS)return state.Gamepad.wButtons;slot=XUSER_MAX_COUNT;}
 auto now=GetTickCount64();if(now<retry)return 0;retry=now+1100;
 for(DWORD i=0;i<XUSER_MAX_COUNT;++i)if(XInputGetState(i,&state)==ERROR_SUCCESS){slot=i;return state.Gamepad.wButtons;}return 0;
}
inline void notice(std::wstring text){manager.status=std::move(text);manager.status_end=GetTickCount64()+2250;manager.dirty=true;}
inline void close_native(){
 if(dialog&&!closing){closing=true;request_input(false,L"");native<void(*)(uintptr_t)>(0xc73150)(dialog);}
}
inline void chosen(uintptr_t page,unsigned index,uintptr_t){
 if(page!=dialog||closing||manager.search)return;
 if(index==unsigned(-1))manager_cancel=true;else manager_confirm=true;
}
inline void refresh_catalog(){
 auto& s=manager;std::string id=s.selection<0?"":mods[s.selection].id;discover();
 s.selection=-1;for(int i=0;i<int(mods.size());++i)if(mods[i].id==id){s.selection=i;break;}
 reset_detail();rebuild_list(true);notice(L"已重新读取 "+std::to_wstring(mods.size())+L" 个 Mod");
}
inline void change_value(int option,int value){
 auto& s=manager;if(s.selection<0||option<0)return;auto& m=mods[s.selection];auto& o=m.options[option];
 if(o.value==value||o.action==FileAction::Info)return;
 error.clear();if(!save(m,o,value)){notice(error.empty()?L"设置未能应用":error);return;}
 s.pulse_mod=m.id;s.pulse_key=o.key;s.pulse=GetTickCount64();
 auto changed=o.action==FileAction::Preset;auto title=o.key=="Enabled"?m.name:o.title;
 notice(error.empty()?title+L"　"+o.display():error);
 if(changed&&!m.graphics_pack&&m.automatic){
  auto path=o.target;if(auto bytes=autos::contents(path)){m.options.clear();autos::config_fields(m,path,*bytes);}
  reset_detail();
 }
 if(!changed&&option==master(m))rebuild_list(true);
 s.dirty=true;
}
inline void begin_search(){
 auto& s=manager;if(s.search)return;
 if(!manager_messages){notice(L"当前无法启用文字输入");return;}
 request_input(true,s.query);s.search=true;s.dirty=true;
}
inline void end_search(){
 auto& s=manager;request_input(false,s.query);s.search=false;s.dirty=true;
 next_confirm=GetTickCount64()+240;manager_confirm=manager_cancel=false;
}
inline void activate(Act action,int n,int dir,bool choose){
 auto& s=manager;
 if(action==Act::Filter){s.filter=n;s.left=0;rebuild_list(true);return;}
 if(action==Act::Search){begin_search();return;}
 if(action==Act::Nav){pick_mod(n);s.right=true;s.detail_focus=0;s.dirty=true;return;}
 if(action==Act::Refresh){refresh_catalog();return;}
 if(action==Act::Close){close_native();return;}
 if(s.selection<0)return;auto& m=mods[s.selection];
 if(action==Act::Expand){s.expanded=!s.expanded;s.dirty=true;detail_layout();if(!s.expanded)reveal_detail();return;}
 if(action==Act::Back){reset_detail();return;}
 if(action==Act::Choice){if(s.picker>=0)change_value(s.picker,n);return;}
 if(action!=Act::Master&&action!=Act::Option)return;
 if(n<0){notice(L"请使用此 Mod 的原生管理入口");return;}
 auto& o=m.options[n];if(o.action==FileAction::Info){notice(o.description);return;}
 if(o.action==FileAction::Preset&&choose){s.picker=n;s.scroll=0;s.detail_focus=o.value+2;s.dirty=true;detail_layout();reveal_detail();return;}
 int value=o.numeric?int(std::clamp<int64_t>(int64_t(o.value)+dir*int64_t(o.step),o.minimum,o.maximum)):
  (o.value+int(o.values.size())+dir)%int(o.values.size());
 change_value(n,value);
}
inline void key_activate(int dir,bool choose){
 auto& s=manager;if(s.selection<0)return;
 if(!s.right){s.right=true;s.detail_focus=0;s.dirty=true;return;}
 if(!s.detail_focus){activate(Act::Master,master(mods[s.selection]),dir,choose);return;}
 if(s.detail_focus>int(s.details.size()))return;auto d=s.details[s.detail_focus-1];activate(d.action,d.index,dir,choose);
}
inline void advance(int dy){
 auto& s=manager;if(s.selection<0)return;
 if(s.right){detail_layout();s.detail_focus=std::clamp(s.detail_focus+dy,0,int(s.details.size()));reveal_detail();}
 else{auto i=std::find(s.result.begin(),s.result.end(),s.selection)-s.result.begin();
  pick_mod(s.result[std::clamp(int(i)+dy,0,int(s.result.size()-1))]);}
 s.mouse_mode=false;s.dirty=true;
}
inline void start_page(uintptr_t menu){
 auto c=ui_object(0xf50);if(!c||mem<int>(c+0x78)!=0||!aux)return;
 discover();manager={};rebuild_list(false);if(!allocate_panel()){log("native panel allocation unavailable");destroy_panel();return;}
 ChoiceDescription desc{};for(auto& row:desc.item)row.text=L" ";desc.callback=chosen;
 manager_confirm=manager_cancel=false;
 for(int i=0;i<256;++i)held_keys[i]=key(i);
 pad_before=read_pad();
 next_confirm=GetTickCount64()+250;dialog=c;parent_page=menu;closing=false;
 native<void(*)(uintptr_t,const ChoiceDescription*)>(0xeeda30)(menu,&desc);
 if(!mem<int>(c+0x78)){log("native choice page not entered");dialog=parent_page=0;destroy_panel();return;}
 panel_open=true;start_input_hook();layout_visible(root_layout,false);display_aux(false);show(mem<uintptr_t>(c+0x80),1,false);
 log("native mod manager opened");
}
inline void finish_page(){
 auto p=dialog;dialog=0;closing=false;panel_open=false;stop_input_hook();
 if(auto c=ui_object(0xf50);p==c&&c)show(mem<uintptr_t>(c+0x80),1,true);
 destroy_panel();display_aux(false);
 if(parent_page&&parent_page==ui_object(0x168)&&mem<uintptr_t>(parent_page+0x98)==root_layout){
  decorate_root(parent_page,true);
  if(mem<int>(parent_page+0x78)==2){layout_visible(root_layout,true);display_aux(aux_ready);}
 }
 parent_page=0;log("native mod manager closed");
}
inline void manager_inputs(){
 auto& s=manager;auto now=GetTickCount64();
 std::array<bool,256> edge{};
 for(int k:std::initializer_list<int>{VK_ESCAPE,VK_TAB,VK_RETURN,VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,'E','Q','R','F','1','2','3','4','5',VK_LBUTTON}){
  bool on=key(k);edge[k]=on&&!held_keys[k];held_keys[k]=on;
 }
 WORD pad=read_pad();
 WORD pe=pad&~pad_before;pad_before=pad;
 if(s.search){
  std::wstring q;{std::lock_guard<std::mutex> lock(query_lock);q=typed_query;}
  if(s.query!=q){s.query=std::move(q);s.left=0;rebuild_list(true);}
  if(finish_input.exchange(false)||(pe&(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B))){end_search();return;}
 }
 HWND h=game_window.load();RECT rect{};POINT p{};GetClientRect(h,&rect);GetCursorPos(&p);ScreenToClient(h,&p);
 float k=std::min(rect.right/1920.f,rect.bottom/1080.f);if(k<=0)return;
 float x=(p.x-(rect.right-1920*k)/2)/k,y=(p.y-(rect.bottom-1080*k)/2)/k;
 bool moved=std::abs(x-s.mouse_x)>.4f||std::abs(y-s.mouse_y)>.4f;
 if(moved||edge[VK_LBUTTON]){
  auto old=s.hover;s.mouse_x=x;s.mouse_y=y;s.mouse_mode=true;int target=-1;
  for(int j=0;j<int(s.hits.size());++j)if(s.hits[j].box.hit(x,y)){target=j;break;}
  if(target!=old){s.hover=target;s.hover_since=now;hover_wake=now+200;s.dirty=true;}
  if(edge[VK_LBUTTON]&&now>=next_confirm){
   manager_confirm=manager_cancel=false;next_confirm=now+155;
   if(s.search&&(target<0||s.hits[target].action!=Act::Search))end_search();
   if(target>=0){auto c=s.hits[target];
    if(c.action==Act::Option||c.action==Act::Master||c.action==Act::Expand||c.action==Act::Choice||c.action==Act::Back){
     s.right=true;s.detail_focus=0;for(int j=0;j<int(s.details.size());++j)if(s.details[j].action==c.action&&s.details[j].index==c.n)s.detail_focus=j+1;
    }
    bool minus=(c.action==Act::Option&&x>c.box.x+c.box.w-285&&x<c.box.x+c.box.w-202);
    activate(c.action,c.n,minus?-1:1,!minus);s.dirty=true;
   }
  }
 }
 if(s.search){manager_confirm=manager_cancel=false;return;}
 for(int col=0;col<2;++col){
  s.remainder[col]+=wheel_moves[col].exchange(0);int steps=s.remainder[col]/WHEEL_DELTA;s.remainder[col]%=WHEEL_DELTA;
  if(!steps)continue;
  if(!col)s.left=std::clamp(s.left+steps,0,std::max(0,int(s.result.size())-nav_rows));
  else s.scroll=std::clamp(s.scroll+steps*63.f,0.f,std::max(0.f,s.total-(detail_bottom-detail_y)));
  s.mouse_mode=true;s.hover=-1;s.dirty=true;hover_wake=now+205;
 }
 if(edge[VK_ESCAPE]||edge['Q']||manager_cancel||(pe&XINPUT_GAMEPAD_B)){manager_cancel=false;
  if(now>=next_confirm){if(s.picker>=0&&!edge[VK_ESCAPE])reset_detail();else close_native();}return;}
 if((key(VK_CONTROL)&&edge['F'])||(pe&XINPUT_GAMEPAD_X)){begin_search();return;}
 if(edge['R']||(pe&XINPUT_GAMEPAD_Y)){refresh_catalog();return;}
 for(int i=0;i<5;++i)if(edge['1'+i]){activate(Act::Filter,i,1,true);return;}
 if(pe&(XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_RIGHT_SHOULDER)){
  activate(Act::Filter,(s.filter+((pe&XINPUT_GAMEPAD_LEFT_SHOULDER)?4:1))%5,1,true);s.mouse_mode=false;return;
 }
 if(edge[VK_TAB]||(pe&XINPUT_GAMEPAD_BACK)){s.right=!s.right;s.mouse_mode=false;s.dirty=true;if(!s.right)reveal_nav();}
 int dy=int(edge[VK_DOWN]||bool(pe&XINPUT_GAMEPAD_DPAD_DOWN))-int(edge[VK_UP]||bool(pe&XINPUT_GAMEPAD_DPAD_UP));
 int dx=int(edge[VK_RIGHT]||bool(pe&XINPUT_GAMEPAD_DPAD_RIGHT))-int(edge[VK_LEFT]||bool(pe&XINPUT_GAMEPAD_DPAD_LEFT));
 if(dy)advance(dy);
 if(dx){s.mouse_mode=false;if(!s.right&&dx>0){s.right=true;s.dirty=true;}
  else if(s.right&&dx<0&&s.detail_focus==0){s.right=false;reveal_nav();s.dirty=true;}
  else if(s.right)key_activate(dx,false);}
 bool confirm=edge['E']||edge[VK_RETURN]||(pe&XINPUT_GAMEPAD_A)||manager_confirm;manager_confirm=false;
 if(confirm&&!key(VK_LBUTTON)&&now>=next_confirm){s.mouse_mode=false;key_activate(1,true);s.dirty=true;next_confirm=now+155;}
}
inline uintptr_t choice_tick(uintptr_t menu,uintptr_t ctx){
 if(menu!=dialog)return stock_choices(menu,ctx);
 release_reload_key();
 auto result=stock_choices(menu,ctx);int state=mem<int>(menu+0x78);if(!state){finish_page();return result;}
 if(state!=2||closing)return result;
 auto now=GetTickCount64();
 if(!panel.ready){if(!prepare_panel())return result;show(mem<uintptr_t>(menu+0x80),1,false);manager.dirty=true;}
 if(foreground())manager_inputs();
 if(!manager.status.empty()&&now>=manager.status_end){manager.status.clear();manager.dirty=true;}
 if(hover_wake&&now>=hover_wake){hover_wake=0;manager.dirty=true;}
 if(manager.dirty&&!closing)paint_manager();return result;
}
