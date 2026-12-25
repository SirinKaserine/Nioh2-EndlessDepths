// Uses the native eight-choice dialog. All UI and pool mutations run on the game thread.
#include "boss_search.hpp"
struct ChoiceItem{const wchar_t* text;bool marked;uint8_t padding[7];};
using ChoiceCallback=void(__fastcall*)(uintptr_t,unsigned,uintptr_t);
struct ChoiceDescription{ChoiceItem items[8];ChoiceCallback callback;uintptr_t userdata;};
static_assert(sizeof(ChoiceDescription)==0x90);
using UpgradeOpen=void(__fastcall*)(uintptr_t,uintptr_t);static UpgradeOpen original_upgrade_open;
using ResolveCharacter=uint32_t(__fastcall*)(uint32_t);static ResolveCharacter original_resolve_character;
static uint32_t __fastcall resolve_character(uint32_t id){
 ++calls;
 // Native model loading, instantiation and unloading all normalize this ID.
 // Keep the placement ID: its original talk trigger continues to open our menu.
 if(valid(owner()+0x3470)&&!stop_requested){
  if(id==209738){id=528149;event("settings_npc_suzuka",209738,id);}
  else id=endless::mapped_character(boss_aliases,id);
 }
 auto result=original_resolve_character(id);--calls;return result;
}
static bool settings_active=false,settings_pending=false,settings_companion=false;static int settings_page=-1,settings_message=0;
static constexpr wchar_t settings_greeting[]=L"接下来的试炼，由你来决定。";
static bool settings_greeting_visible=false;
static void clear_settings_greeting(){
 if(!settings_greeting_visible)return;settings_greeting_visible=false;
 auto ui=get<uintptr_t>(get<uintptr_t>(base+0x1e66400)+0x328);
 auto text=get<uint64_t>(ui+0xe8)>=8?get<uintptr_t>(ui+0xd0):ui+0xd0;
 wchar_t displayed[32]{};for(unsigned i=0;i<31;++i)displayed[i]=get<wchar_t>(text+2*i);
 if(wcscmp(displayed,settings_greeting)==0)reinterpret_cast<void(__fastcall*)()>(base+0xcab3d0)();
}
static wchar_t settings_text[8][160];static int settings_actions[8];
static constexpr int settings_pages=(endless::boss_count+4)/5;
static constexpr const wchar_t* preset_names[]={L"全部",L"只打人形",L"只打妖怪",L"单独练习",L"原版 Boss",L"新增 Boss",L"玩家预设 1",L"玩家预设 2"};
static int editing_player=0;
static std::vector<uint32_t> editing_draft;
static std::vector<int> settings_indices;
static bool selecting_single=false;
static int settings_filter=0,settings_jump=0;
static std::wstring settings_query;
static wchar_t settings_query_text[64]{};
static ULONGLONG settings_search_resume=0,settings_search_health=0;
static void clear_search_filter(){settings_query.clear();settings_query_text[0]=0;}
static const wchar_t* pool_section(){return session_mode==endless::SessionMode::Expedition?L"ExpeditionPool":L"Pool";}
static bool settings_allowed(){return valid(owner()+0x3470)&&!stop_requested&&(get<int>(owner()+0x21b8)==1||companion_preparation());}
static void open_companion_settings(){
 if(settings_active||!companion_preparation())return;
 settings_companion=true;settings_active=true;settings_pending=true;settings_page=-1;settings_message=0;
 event("suzuka_shrine_settings_requested");
}
using ScriptFollowVoice=uint16_t(__fastcall*)(uintptr_t);static ScriptFollowVoice original_follow_voice;
static uint16_t __fastcall follow_voice(uintptr_t vm){
 ++calls;
 if(settings_allowed()){
  // Dock script 000335: every Ono conversation uses FollowSkip on placement 17856.
  // Read the VM arguments without changing them; all other speakers use the original path.
  alignas(16) unsigned char args[0x110]{};
  reinterpret_cast<void(__fastcall*)(void*,uintptr_t)>(base+0x10f60b0)(args,vm);
  int index=1;auto placement=reinterpret_cast<int(__fastcall*)(void*,const int*)>(base+0x10f6420)(args,&index);
  if(placement==17856){
   index=0;auto voice=reinterpret_cast<int(__fastcall*)(void*,const int*)>(base+0x10f6420)(args,&index);
   // Native subtitle-only UI: no audio event or original facial/voice wait is started.
   reinterpret_cast<void(__fastcall*)(const wchar_t*,float,bool)>(base+0xcaacc0)(settings_greeting,4.0f,false);
   settings_greeting_visible=true;
   event("suzuka_greeting_silent",placement,voice);
   auto result=get<uint16_t>((uintptr_t)args+0x10c);--calls;return result;
  }
 }
 auto result=original_follow_voice(vm);--calls;return result;
}
using ScriptMenuOpen=uint16_t(__fastcall*)(uintptr_t);static ScriptMenuOpen original_script_menu_open;
static uint16_t __fastcall script_menu_open(uintptr_t vm){
 ++calls;uint16_t result;
 if(settings_active&&settings_allowed()){
  alignas(16) unsigned char args[0x110]{};bool yes=true;
  reinterpret_cast<void(__fastcall*)(void*,uintptr_t)>(base+0x10f60b0)(args,vm);
  reinterpret_cast<void(__fastcall*)(void*,const bool*)>(base+0x10f6550)(args,&yes);
  result=get<uint16_t>((uintptr_t)args+0x10c);
 }else result=original_script_menu_open(vm);
 --calls;return result;
}
static uintptr_t choice_menu(){return get<uintptr_t>(get<uintptr_t>(base+0x1e66400)+0xf50);}
static bool write_setting(const wchar_t* section,const wchar_t* key,const wchar_t* value){
 wchar_t path[32768];swprintf(path,32768,L"%ls\\EndlessDepths.ini",directory);
 return WritePrivateProfileStringW(section,key,value,path)!=0;
}
static bool write_pool(int mode,const std::vector<uint32_t>& next,const std::array<std::vector<uint32_t>,2>& slots){
 if(mode<0||mode>7||!endless::valid_pool(next)||!endless::valid_pool(slots[0])||!endless::valid_pool(slots[1]))return false;
 wchar_t path[32768];swprintf(path,32768,L"%ls\\EndlessDepths.ini",directory);
 // Replace the complete section in one call; commit memory only after saving succeeds.
 std::wstring section=L"Version=3";section+=L'\0';section+=L"Preset="+std::to_wstring(mode);section+=L'\0';
 section+=L"BossIds="+endless::pool_text(next);section+=L'\0';
 section+=L"CustomBossIds="+endless::pool_text(slots[0]);section+=L'\0';
 section+=L"Player1BossIds="+endless::pool_text(slots[0]);section+=L'\0';
 section+=L"Player2BossIds="+endless::pool_text(slots[1]);section+=L'\0';
 return WritePrivateProfileSectionW(pool_section(),section.c_str(),path)!=0;
}
static bool load_pool_settings(){
 wchar_t path[32768],mode[16]{},saved_custom[4096]{};swprintf(path,32768,L"%ls\\EndlessDepths.ini",directory);
 GetPrivateProfileStringW(pool_section(),L"Preset",L"",mode,16,path);
 if(!mode[0]){
  // The first preset-enabled run starts fully checked. Subsequent runs retain the choice.
  pool_preset=0;pool=custom_pool=endless::preset(0);player_pools={pool,pool};
  return write_pool(pool_preset,pool,player_pools);
 }
 if(mode[1]||mode[0]<L'0'||mode[0]>L'7')return false;
 int selected=mode[0]-L'0';if(selected==3&&GetPrivateProfileIntW(pool_section(),L"Version",1,path)<3)selected=6;
 std::array<std::vector<uint32_t>,2> slots;
 GetPrivateProfileStringW(pool_section(),L"Player1BossIds",L"",saved_custom,4096,path);
 if(!saved_custom[0])GetPrivateProfileStringW(pool_section(),L"CustomBossIds",L"",saved_custom,4096,path);
 slots[0]=saved_custom[0]?endless::parse_pool(saved_custom):endless::preset(0);
 GetPrivateProfileStringW(pool_section(),L"Player2BossIds",L"",saved_custom,4096,path);
 slots[1]=saved_custom[0]?endless::parse_pool(saved_custom):endless::preset(0);
 if(!endless::valid_pool(slots[0])||!endless::valid_pool(slots[1]))return false;
 auto next=selected>=6?slots[selected-6]:endless::preset(selected);if(selected==3){
  GetPrivateProfileStringW(pool_section(),L"BossIds",L"",saved_custom,4096,path);
  next=endless::parse_pool(saved_custom);if(next.size()!=1)return false;
 }
 if(!endless::valid_pool(next))return false;
 pool_preset=selected;pool=next;player_pools=slots;custom_pool=slots[0];
 event("pool_settings_loaded",pool_preset,pool.size(),custom_pool.size());return true;
}
static bool apply_pool(int mode,const std::vector<uint32_t>& next,const std::array<std::vector<uint32_t>,2>& slots){
 if(!write_pool(mode,next,slots)){settings_message=2;return false;}
 pool_preset=mode;pool=next;player_pools=slots;custom_pool=slots[0];needs_refresh=true;
 event("boss_pool_changed",pool_preset,pool.size(),custom_pool.size());return true;
}
static void settings_filter_indices(){
 static const endless::BossSearchIndex search_index;
 settings_indices.clear();
 for(int i=0;i<(int)endless::boss_count;++i){const auto& b=endless::bosses[i];
  if(!settings_query.empty()&&!search_index.matches(i,settings_query))continue;
  bool included=std::find(editing_draft.begin(),editing_draft.end(),b.id)!=editing_draft.end();
  if(settings_filter==0||(settings_filter==1&&b.human)||(settings_filter==2&&!b.human)||
     (settings_filter==3&&b.id<1000000)||(settings_filter==4&&b.id>=1000000)||(settings_filter==5&&included))settings_indices.push_back(i);
 }
}
static int filtered_pages(){return std::max(1,(int)(settings_indices.size()+4)/5);}
static bool commit_draft(){
 if(editing_draft.empty())return true; // Empty is an editor draft, never an active encounter pool.
 auto slots=player_pools;slots[editing_player]=editing_draft;
 return apply_pool(6+editing_player,editing_draft,slots);
}
static void __fastcall settings_chosen(uintptr_t,unsigned index,uintptr_t){
 ++calls;auto menu=choice_menu();if(menu)reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0xc73150)(menu);
 if(!settings_active||!settings_allowed()){settings_active=false;--calls;return;}
 const int action=index<8?settings_actions[index]:-1;
 event("settings_choice",settings_page,index,action);
 if(action==-1){if(settings_page!=-1||settings_message){settings_page=-1;settings_message=0;settings_pending=true;}else{settings_active=false;clear_settings_greeting();}}
 else if(action==-2){settings_page=-2;settings_pending=true;}
 else if(action==-3){settings_page=(settings_page+filtered_pages()-1)%filtered_pages();settings_pending=true;}
 else if(action==-4){settings_page=(settings_page+1)%filtered_pages();settings_pending=true;}
 else if(action==-5||action==-6){bool& flag=action==-5?supplies:block_loot;
  if(write_setting(L"Mode",action==-5?L"RefillJutsu":L"BlockLoot",flag?L"0":L"1")){flag=!flag;event("setting_changed",action,flag);}else settings_message=2;settings_pending=true;}
 else if(action==-43){settings_message=3;settings_pending=true;}
 else if(action==-8){settings_message=0;settings_pending=true;}
 else if(action==-9){
  if(settings_companion&&companion_invite()){settings_active=false;settings_pending=false;clear_settings_greeting();}
  else{settings_message=4;settings_pending=true;}
 }
 else if(action<=-10&&action>=-17){
  int mode=-action-10;
  if(mode>=6){editing_player=mode-6;editing_draft=player_pools[editing_player];selecting_single=false;clear_search_filter();settings_filter=0;settings_page=-3;}
  else if(mode!=3)apply_pool(mode,endless::preset(mode),player_pools);
  settings_pending=true;
 }
 else if(action==-20||action==-21){
  if(action==-20){if(apply_pool(6+editing_player,player_pools[editing_player],player_pools))settings_page=-1;}
  else{editing_draft=player_pools[editing_player];selecting_single=false;clear_search_filter();settings_page=-4;}
  settings_pending=true;
 }
 else if(action==-22){editing_draft=pool;selecting_single=false;clear_search_filter();settings_page=-4;settings_pending=true;}
 else if(action==-38){if(editing_draft.empty())settings_message=1;else settings_page=-7;settings_pending=true;}
 else if(action==-39){if(commit_draft())settings_page=-1;settings_pending=true;}
 else if(action==-23){settings_page=-3;settings_pending=true;}
 else if(action==-30){editing_draft.clear();selecting_single=false;clear_search_filter();settings_filter=0;settings_page=-4;settings_pending=true;}
 else if(action==-31){editing_draft=endless::preset(0);selecting_single=false;clear_search_filter();settings_filter=0;settings_page=-4;settings_pending=true;}
 else if(action==-32){settings_page=-4;settings_pending=true;}
 else if(action==-33){settings_jump=0;settings_page=-5;settings_pending=true;}
 else if(action==-34){settings_jump=(settings_jump+1)%((filtered_pages()+5)/6);settings_pending=true;}
 else if(action==-35){
  if(request_boss_search(settings_query_text)){settings_pending=false;settings_search_health=GetTickCount64()+1000;event("boss_search_requested",search_request);}
  else{settings_message=5;settings_pending=true;}
 }
 else if(action==-36){settings_page=-6;settings_pending=true;}
 else if(action==-37){clear_search_filter();settings_filter_indices();settings_page=0;settings_pending=true;}
 else if(action==-40){if(settings_page!=-3)editing_player=pool_preset>=6?pool_preset-6:0;editing_draft=pool;selecting_single=true;clear_search_filter();settings_filter=0;settings_page=-4;settings_pending=true;}
 else if(action==-41){
  if(write_setting(L"Mode",L"Revenge",revenge_enabled?L"0":L"1")){revenge_enabled=!revenge_enabled;if(!revenge_enabled)revenge_pending=0;}
  else settings_message=2;settings_pending=true;
 }
 else if(action<=-50&&action>=-55){settings_filter=-action-50;settings_filter_indices();settings_page=0;settings_pending=true;}
 else if(action<=-100&&action>-200){settings_page=-action-100;settings_pending=true;}
 else if(action>=0&&action<(int)endless::boss_count){
  auto id=endless::bosses[action].id;
  if(selecting_single){if(apply_pool(3,{id},player_pools))settings_page=-1;}
  else{auto next=editing_draft;auto it=std::find(next.begin(),next.end(),id);
   if(it==next.end())next.push_back(id);else next.erase(it);
   editing_draft=std::move(next);
   settings_filter_indices();settings_page=std::min(settings_page,filtered_pages()-1);}
  settings_pending=true;
 }
 --calls;
}
static void settings_show(){
 ChoiceDescription desc{};for(int i=0;i<8;++i){settings_actions[i]=-1;settings_text[i][0]=0;}
 auto row=[&](int index,int action,const wchar_t* text){wcsncpy(settings_text[index],text,159);settings_text[index][159]=0;settings_actions[index]=action;};
 if(settings_message){
  row(0,-8,settings_message==1?L"需保留至少 1 名 Boss":settings_message==2?L"保存失败，修改未生效":settings_message==4?L"铃鹿尚未准备好，请稍后再邀请":settings_message==5?L"搜索窗口未就绪，请稍后重试":L"1–5 名允许重复；6–10 名缩短去重；11 名起最近 10 场不重复");
  row(1,-8,L"返回设置");
 }else if(settings_page==-1){
  swprintf(settings_text[0],160,L"%ls  Boss 池：%ls（%u 名）",expedition_mode()?L"31-35":L"∞",preset_names[pool_preset],(unsigned)pool.size());settings_actions[0]=-2;
  row(1,-40,L"单独练习：直接选择一名 Boss");
  int next=2;
  if(infinite_mode()){
   swprintf(settings_text[next],160,L"忍术／阴阳术击败回复：%ls",supplies?L"开":L"关");settings_actions[next++]=-5;
   swprintf(settings_text[next],160,L"禁止装备掉落：%ls",block_loot?L"开":L"关");settings_actions[next++]=-6;
   swprintf(settings_text[next],160,L"复仇：%ls",revenge_enabled?L"开启（死亡重试同一 Boss）":L"关闭");settings_actions[next++]=-41;
  }
  if(settings_companion)row(next++,-9,companion_invited?L"助人：已邀请铃鹿同行":L"助人：邀请铃鹿同行");
  if(infinite_mode())row(next++,-43,L"无限层规则（Esc 或手柄菜单键退出交谈）");row(next,-1,L"结束交谈");
 }else if(settings_page==-2){
  const int modes[]={0,1,2,4,5,6,7};
  for(int row_index=0;row_index<7;++row_index){int mode=modes[row_index];auto count=mode>=6?player_pools[mode-6].size():endless::preset(mode).size();
   swprintf(settings_text[row_index],160,L"%ls  %ls（%u 名）",pool_preset==mode?L"已选":L"选择",preset_names[mode],(unsigned)count);settings_actions[row_index]=-10-mode;}
  row(7,-1,L"返回战斗设置");
 }else if(settings_page==-3){
  swprintf(settings_text[0],160,L"启用玩家预设 %d（%u 名）",editing_player+1,(unsigned)player_pools[editing_player].size());settings_actions[0]=-20;
  row(1,-21,L"编辑已保存的名单");
  swprintf(settings_text[2],160,L"以当前池为编辑起点（%u 名）",(unsigned)pool.size());settings_actions[2]=-22;
  row(3,-31,L"全部勾选，再排除不想打的 Boss");
  row(4,-30,L"清空勾选，再添加想打的 Boss");
  row(5,-40,L"只打一名 Boss：直接选择");row(6,-2,L"返回 Boss 池分类");
 }else if(settings_page==-7){
  swprintf(settings_text[0],160,L"保存 %u 名到玩家预设 %d，并启用",(unsigned)editing_draft.size(),editing_player+1);settings_actions[0]=-39;
  row(1,-32,L"返回，继续编辑");
 }else if(settings_page==-4){
  if(settings_query.empty())row(0,-35,L"搜索 Boss：中文／拼音／首字母");
  else{swprintf(settings_text[0],160,L"修改搜索：%ls",settings_query_text);settings_actions[0]=-35;}
  const wchar_t* labels[]={L"全部 Boss",L"人形 Boss",L"妖怪 Boss",L"原版 Boss",L"新增 Boss"};
  for(int i=0;i<5;++i){swprintf(settings_text[i+1],160,L"%ls · %ls%ls",selecting_single?L"选中即单练":editing_draft.empty()?L"添加到草稿":L"勾选／排除",labels[i],settings_query.empty()?L"":L"（搜索结果）");settings_actions[i+1]=-50-i;}
  settings_filter_indices();row(6,-36,L"仅看已选／跳页／清除搜索");if(selecting_single)row(7,-1,L"返回战斗设置");else row(7,-38,L"完成编辑 · 保存到此预设");
 }else if(settings_page==-6){
  row(0,-55,L"仅查看已勾选（保留搜索条件）");row(1,-33,L"按名字范围跳到指定页");
  row(2,-37,L"清除搜索，返回列表");row(3,-32,L"返回搜索／分类筛选");
 }else if(settings_page==-5){
  int count=0;for(int page=settings_jump*6;page<std::min((settings_jump+1)*6,filtered_pages());++page){
   int lo=page*5,hi=std::min(lo+4,(int)settings_indices.size()-1);
   if(hi<lo)break;
   swprintf(settings_text[count],160,L"第%d页：%ls — %ls",page+1,endless::bosses[settings_indices[lo]].name,endless::bosses[settings_indices[hi]].name);settings_actions[count++]=-100-page;
  }
  row(6,-34,L"更多页码");row(7,-32,L"返回分类筛选");
 }else{
  int count=0;for(int j=0;j<5&&settings_page*5+j<(int)settings_indices.size();++j){int i=settings_indices[settings_page*5+j];bool selected=std::find(editing_draft.begin(),editing_draft.end(),endless::bosses[i].id)!=editing_draft.end();
   swprintf(settings_text[count],160,L"%ls  %ls",selecting_single?L"只打":selected?L"已选":L"未选",endless::bosses[i].name);settings_actions[count++]=i;}
  if(!count)row(count++,-32,L"没有符合条件的 Boss，返回选择");
  row(count++,-3,L"上一页");swprintf(settings_text[count],160,L"下一页（%d / %d）",settings_page+1,filtered_pages());settings_actions[count++]=-4;row(count,-32,L"搜索／分类／跳页／返回");
 }
 for(int i=0;i<8;++i)if(settings_text[i][0])desc.items[i].text=settings_text[i];
 desc.callback=&settings_chosen;
 reinterpret_cast<void(__fastcall*)(uintptr_t,const ChoiceDescription*)>(base+0xeeda30)(0,&desc);
 settings_pending=false;event("settings_opened",settings_page,settings_message,pool.size());
}
#include "settings_exit.hpp"
static void settings_tick(){
 if(settings_greeting_visible&&!settings_allowed())clear_settings_greeting();
 if(!settings_active){if(search_request)cancel_boss_search();return;}
 if(!settings_allowed()){cancel_boss_search();auto menu=choice_menu();if(menu)reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0xc73150)(menu);settings_active=false;settings_pending=false;return;}
 if(search_request){
  if(InterlockedCompareExchange(&search_state->response_id,0,0)==search_request){
   if(search_state->response_status==1){
    memcpy(settings_query_text,search_state->result,sizeof settings_query_text);settings_query_text[63]=0;
    settings_query=endless::normalize_search(settings_query_text);settings_filter=0;settings_filter_indices();settings_page=0;
    event("boss_search_results",settings_indices.size(),selecting_single,editing_player);
   }
   cancel_boss_search();settings_pending=true;settings_search_resume=GetTickCount64()+250;
  }else if(GetTickCount64()>=settings_search_health){
   settings_search_health=GetTickCount64()+1000;
   auto process=OpenProcess(SYNCHRONIZE,FALSE,search_state->renderer_pid);
   bool alive=process&&WaitForSingleObject(process,0)==WAIT_TIMEOUT;if(process)CloseHandle(process);
   if(!alive){cancel_boss_search();settings_message=5;settings_pending=true;}
  }
  return;
 }
 if(settings_exit_pressed()){settings_close_all();return;}
 if(settings_search_resume){if(GetTickCount64()<settings_search_resume||(GetAsyncKeyState(VK_RETURN)&0x8000)||(GetAsyncKeyState('E')&0x8000))return;settings_search_resume=0;}
 if(settings_pending&&!reinterpret_cast<bool(__fastcall*)()>(base+0xebf670)())settings_show();
}
static void __fastcall upgrade_open(uintptr_t menu,uintptr_t argument){
 ++calls;
 if(settings_allowed()){
  if(!settings_active){settings_companion=false;settings_active=true;settings_pending=true;settings_page=-1;settings_message=0;event("infinite_npc_interaction");settings_tick();}
 }else original_upgrade_open(menu,argument);
 --calls;
}

