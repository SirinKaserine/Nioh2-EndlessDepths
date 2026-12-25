#pragma once
inline const wchar_t* group_titles[]={L"全部",L"战斗",L"界面",L"玩法",L"外观"};
inline int master(const Mod& m){for(size_t i=0;i<m.options.size();++i)if(m.options[i].key=="Enabled")return int(i);return -1;}
inline int rank(const Mod& m){auto n=master(m);return n<0?2:m.options[n].value?0:1;}
inline const wchar_t* detail_category(const std::string& c){
 if(c=="model")return L"复制样貌模型";if(c=="materials"||c=="character")return L"服装素材";
 if(c=="ui")return L"界面";if(c=="weapon")return L"武器外观";if(c=="map")return L"地图";
 if(c=="affix")return L"装备词条";if(c=="loot")return L"装备掉落";if(c=="stats")return L"数值";
 if(c=="graphics")return L"画面特效";if(c=="gameplay")return L"游戏机制";return L"其他";
}
inline bool matches_group(const Mod& m,int filter){
 auto& c=m.category;
 if(filter==1)return c=="stats"||c=="affix"||m.id=="weapon-bag"||m.id=="endless-depths"||c=="combat";
 if(filter==2)return c=="ui"||m.id=="jiehuo-icon";
 if(filter==3)return c=="gameplay"||c=="loot"||c=="stats"||c=="affix"||c=="map";
 if(filter==4)return c=="character"||c=="materials"||c=="model"||c=="weapon"||c=="graphics"||c=="map";
 return true;
}
inline std::vector<int> filtered(const std::wstring& query,int filter){
 std::vector<int> result;auto q=autos::lower(query);
 for(int i=0;i<int(mods.size());++i){auto& m=mods[i];if(!matches_group(m,filter))continue;
  if(q.empty()||autos::lower(m.name).find(q)!=q.npos||autos::lower(m.description).find(q)!=q.npos)result.push_back(i);
 }
 std::stable_sort(result.begin(),result.end(),[](int a,int b){return rank(mods[a])<rank(mods[b]);});return result;
}
inline float glyph_width(wchar_t c){return c<128?(c==' '?0.32f:wcschr(L"ilI1.,!'",c)?0.33f:0.57f):1.f;}
inline std::vector<std::wstring> wrap_text(const std::wstring& text,float units){
 std::vector<std::wstring> lines;std::wstring line;float width=0;
 for(wchar_t c:text){if(c=='\r')continue;
  if(c=='\n'||(!line.empty()&&width+glyph_width(c)>units)){lines.push_back(line);line.clear();width=0;if(c=='\n')continue;}
  line+=c;width+=glyph_width(c);
 }
 if(!line.empty())lines.push_back(line);return lines;
}
inline std::wstring clipped(const std::wstring& text,float units){
 float used=0;for(size_t i=0;i<text.size();++i){used+=glyph_width(text[i]);if(used>units)return text.substr(0,i>1?i-1:i)+L"…";}return text;
}
inline std::wstring help_for(const Mod& m,const Option& o){
 if(!m.automatic){
  auto text=o.description;
  for(const wchar_t* cue:{L"关闭",L"较小",L"较大",L"调大",L"调小"}){
   auto at=text.find(cue);if(at!=text.npos&&at&&text[at-1]==L'。')text.insert(at,1,L'\n');
  }
  return text;
 }
 if(o.action==FileAction::Package)return L"开启后加载此素材包，关闭后从加载列表中移除。切换时请求 3DMigoto 重载。";
 if(o.action==FileAction::Preset)return L"选择要使用的 INI 文件。可以随时切回最初保存的版本。";
 if(o.action==FileAction::Info)return o.description;
 if(o.key=="Enabled"||(!o.numeric&&o.values==std::vector<std::wstring>{L"关",L"开"}))return L"开启时启用「"+o.title+L"」，关闭时停用。"+o.description;
 return o.description;
}
enum class Act{None,Search,Filter,Nav,Master,Option,Choice,Expand,Refresh,Close,Back};
struct Control{Act action=Act::None;int n=-1;Box box{};std::wstring tip;};
struct Detail{Act action;int index;float y,height;};
struct ManagerState{
 std::wstring query,status;std::string pulse_mod,pulse_key;std::vector<int> result;
 int filter=0,selection=-1,left=0,detail_focus=0,picker=-1,hover=-1,remainder[2]{};
 bool right=true,expanded=false,search=false,dirty=true,mouse_mode=false;
 float scroll=0,total=0,mouse_x=-1,mouse_y=-1;ULONGLONG pulse=0,status_end=0,hover_since=0;
 std::vector<Detail> details;std::vector<Control> hits;
} inline manager;
constexpr int nav_rows=7;
constexpr float line_height=38,detail_y=312,detail_bottom=916;
inline void reset_detail(){auto& s=manager;s.expanded=false;s.picker=-1;s.scroll=0;s.detail_focus=0;s.hover=-1;s.dirty=true;}
inline void reveal_nav(){auto& s=manager;auto it=std::find(s.result.begin(),s.result.end(),s.selection);if(it==s.result.end())return;
 int row=int(it-s.result.begin());s.left=std::clamp(s.left,std::max(0,row-nav_rows+1),row);s.left=std::min(s.left,std::max(0,int(s.result.size())-nav_rows));}
inline void rebuild_list(bool preserve){
 auto& s=manager;int prior=s.selection;s.result=filtered(s.query,s.filter);
 if(!preserve||std::find(s.result.begin(),s.result.end(),prior)==s.result.end())s.selection=s.result.empty()?-1:s.result.front();
 if(s.selection!=prior||!preserve)reset_detail();reveal_nav();s.dirty=true;
}
inline void pick_mod(int n){
 if(n==manager.selection)return;manager.selection=n;manager.status.clear();reset_detail();reveal_nav();
}
inline void detail_layout(){
 auto& s=manager;s.details.clear();s.total=0;if(s.selection<0)return;
 auto& m=mods[s.selection];float y=8;
 if(s.picker>=0){
  s.details.push_back({Act::Back,-1,y,54});y+=72;
  for(int i=0;i<int(m.options[s.picker].values.size());++i){s.details.push_back({Act::Choice,i,y,62});y+=72;}
 }else{
  auto lines=wrap_text(m.description,39.f);auto n=s.expanded?lines.size():std::min<size_t>(2,lines.size());
  y+=44+line_height*n;
  if(lines.size()>2){s.details.push_back({Act::Expand,-1,y,43});y+=51;}
  y+=61;
  for(int i=0;i<int(m.options.size());++i)if(i!=master(m)){s.details.push_back({Act::Option,i,y,65});y+=77;}
 }
 s.total=y;s.scroll=std::clamp(s.scroll,0.f,std::max(0.f,y-(detail_bottom-detail_y)));
 s.detail_focus=std::clamp(s.detail_focus,0,int(s.details.size()));
}
inline void reveal_detail(){
 auto& s=manager;if(s.detail_focus<=0){s.scroll=0;return;}auto& row=s.details[s.detail_focus-1];
 float viewport=detail_bottom-detail_y;
 if(row.y<s.scroll)s.scroll=row.y;
 if(row.y+row.height>s.scroll+viewport)s.scroll=row.y+row.height-viewport;s.dirty=true;
}

