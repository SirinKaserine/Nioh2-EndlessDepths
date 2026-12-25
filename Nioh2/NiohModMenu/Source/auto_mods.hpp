#pragma once
namespace autos {
#include "auto_ini.hpp"

inline std::string auto_id(const fs::path& logical){
 return "auto-"+std::to_string(fingerprint(fs::path(lower(relative_to(logical,game).generic_wstring())).u8string()));
}
inline std::string classify(std::wstring s){
 s=lower(s);
 if(contains(s,{L"affix",L"temper",L"词条",L"重炼"}))return "affix";
 if(contains(s,{L"drop rate",L"droprate",L"drop_rate",L"droptable",L"loot",L"掉落",L"drop rules"}))return "loot";
 if(contains(s,{L"hud",L"界面",L"iconhud",L"acheronui"}))return "ui";
 if(contains(s,{L"arena",L" stage",L"map",L"room",L"地图",L"场景",L"新宿"}))return "map";
 if(contains(s,{L"weapon",L"bokken",L"blade",L"sword",L"katana",L"武器",L"手甲",L"刀身"}))return "weapon";
 if(contains(s,{L"skin",L"outfit",L"costume",L"body",L"kimono",L"dress",L"shirt",L"decoration",L"hair",L"armor",L"服装",L"皮肤",L"角色",L"头饰"}))return "materials";
 if(contains(s,{L"refill",L"damage",L"health",L"stamina",L"stats",L"数值",L"伤害",L"精力"}))return "stats";
 if(contains(s,{L"shader",L"toon",L"glow",L"lighting",L"graphic",L"特效",L"光照"}))return "graphics";
 if(contains(s,{L"gameplay",L"rule",L"mechanic",L"机制",L"规则"}))return "gameplay";
 return "other";
}
inline std::wstring short_name(std::wstring s,size_t max){
 if(s.size()<=max)return s;return s.substr(0,max/2)+L"…"+s.substr(s.size()-(max-1-max/2));
}
inline std::vector<fs::path> children(const fs::path& dir){
 std::vector<fs::path> v;std::error_code ec;if(!safe_path(dir))return v;
 for(fs::directory_iterator it(dir,ec),end;!ec&&it!=end;it.increment(ec)){
  auto p=it->path();auto a=GetFileAttributesW(p.c_str());
  if(a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_REPARSE_POINT))v.push_back(std::move(p));
 }
 std::sort(v.begin(),v.end());return v;
}
inline bool is_dir(const fs::path& p){auto a=GetFileAttributesW(p.c_str());return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT);}
inline fs::path logical_file(const Mod& m,const fs::path& file){
 if(file==m.disabled_dir)return m.active_dir;
 if(!m.disabled_dir.empty()){
  auto rel=relative_to(file,m.disabled_dir);
  if(!rel.empty()&&*rel.begin()!=L"..")return m.active_dir/rel;
 }
 return file;
}
inline fs::path original(const Mod& m,const fs::path& target){
 auto p=game/L"NiohModMenu/OriginalIni"/relative_to(logical_file(m,target),game);p+=L".original";return p;
}
inline std::vector<fs::path> custom_variants(const Mod& m,const fs::path& p){
 auto dir=game/L"NiohModMenu/Variants"/relative_to(logical_file(m,p),game);std::vector<fs::path> out;
 for(auto& path:children(dir))if(regular(path)&&(lower(path.extension())==L".ini"||lower(path.extension())==L".cfg"))out.push_back(path);
 return out;
}
// Common optional files share an author prefix such as "B - ...".
inline std::wstring family(const fs::path& p){
 auto n=lower(p.stem());auto first=n.find_first_not_of(L" \t");if(first==n.npos)return {};
 size_t i=first;std::wstring prefix;
 auto start=i;while(i<n.size()&&n[i]>='a'&&n[i]<='z')++i;
 if(i==start||i-start>2||i==n.size())return {};
 if(n[i]!=' '&&n[i]!='-'&&(n[i]<'0'||n[i]>'9'))return {};
 return prefix+n.substr(start,i-start);
}
inline void add_preset(Mod& m,const fs::path& target,std::vector<fs::path> choices){
 auto extra=custom_variants(m,target);choices.insert(choices.end(),extra.begin(),extra.end());
 auto backup=original(m,target);if(choices.empty()&&!regular(backup))return;
 auto bytes=contents(target);if(!bytes)return;
 auto base=contents(backup);
 Option o;o.action=FileAction::Preset;o.target=target;o.observed=fingerprint(*bytes);o.key="variant-"+auto_id(logical_file(m,target));
 o.title=L"方案 · "+short_name(target.stem(),30);o.description=target.filename().wstring();
 o.values={L"原始配置"};o.alternatives={backup};
 if(base)for(auto& p:children(backup.parent_path()))if(regular(p)&&p.filename().wstring().rfind(backup.filename().wstring()+L".edit-",0)==0)choices.push_back(p);
 std::sort(choices.begin(),choices.end());choices.erase(std::unique(choices.begin(),choices.end()),choices.end());
 std::map<std::wstring,int> counts;for(auto& p:choices)++counts[lower(p.stem())];
 bool found=!base||*base==*bytes;
 for(auto& p:choices){
  auto label=p.stem().wstring();
  if(counts[lower(label)]>1)label=p.parent_path().filename().wstring()+L" / "+label;
  if(p.parent_path()==backup.parent_path())label=L"已保存的自定义 "+p.extension().wstring().substr(6);
  o.values.push_back(label);o.alternatives.push_back(p);
  std::error_code ec;
  if(!found&&fs::file_size(p,ec)==bytes->size()&&!ec){auto b=contents(p);if(b&&*b==*bytes){o.value=int(o.values.size())-1;found=true;}}
 }
 if(!found){o.value=int(o.values.size());o.values.push_back(L"当前自定义");o.alternatives.push_back({});}
 if(o.values.size()>1)m.options.push_back(std::move(o));
}
inline void config_fields(Mod& m,const fs::path& p,const std::string& bytes){
 IniText doc(bytes);if(!doc.valid)return;
 std::map<std::pair<std::string,std::string>,int> counts;
 for(auto& f:doc.fields)++counts[{fold(f.section),fold(f.name)}];
 for(auto& f:doc.fields){
  if(counts[{fold(f.section),fold(f.name)}]!=1)continue;Option o;if(!scalar(f,o))continue;
  o.action=FileAction::Scalar;o.target=p;o.section=f.section;o.field=f.name;o.lexeme=f.token;
  o.key="ini-"+std::to_string(fingerprint(p.u8string()+"\n"+f.section+"\n"+f.name));
  o.title=short_name(readable(f.section+" / "+f.name),40);
  o.description=short_name((f.comment.empty()?p.filename().wstring():readable(f.comment))+L" · 按原 Mod 的读取时机生效",100);
  std::replace(o.description.begin(),o.description.end(),L'\n',L' ');
  m.options.push_back(std::move(o));
 }
 Option* master=nullptr;
 for(auto& o:m.options)if(o.action==FileAction::Scalar&&fold(o.field)=="enabled"&&o.values.size()==2){
  if(master){master=nullptr;break;}master=&o;
 }
 if(master)master->key="Enabled";
 add_preset(m,p,{});
}
struct PackFiles{
 std::vector<fs::path> entries,configs;
 std::map<fs::path,std::vector<fs::path>> candidates;
 bool native_parts=false,partial=false;
};
inline void inventory(const fs::path& dir,PackFiles& files){
 std::error_code ec;
 for(fs::recursive_directory_iterator it(dir,ec),end;!ec&&it!=end;it.increment(ec)){
  auto path=it->path();auto flags=GetFileAttributesW(path.c_str());
  if(flags==INVALID_FILE_ATTRIBUTES||(flags&FILE_ATTRIBUTE_REPARSE_POINT)){it.disable_recursion_pending();files.partial=true;continue;}
  if(flags&FILE_ATTRIBUTE_DIRECTORY){
   // Binary resources do not need to be opened. Walk the directories to find authors' nested INIs.
   continue;
  }
  auto ext=lower(path.extension());if(ext==L".dll"||ext==L".asi"||ext==L".exe"){files.native_parts=true;continue;}
  if(ext!=L".ini"&&ext!=L".cfg")continue;
  fs::path owner=dir;bool ignored=false;
  for(const auto& part:relative_to(path,dir)){if(lower(part.wstring()).rfind(L"disabled",0)==0){ignored=true;break;}owner/=part;}
  if(ignored){if(ext==L".ini")files.candidates[owner].push_back(path);continue;}
  auto b=contents(path);if(!b){files.partial=true;continue;}
  if(ext==L".ini"&&looks_migoto(*b))files.entries.push_back(path);else files.configs.push_back(path);
 }
 if(ec)files.partial=true;std::sort(files.entries.begin(),files.entries.end());std::sort(files.configs.begin(),files.configs.end());
}
inline void add_graphics(Mod& m,const PackFiles& f){
 auto sections=[](const fs::path& path){
  std::set<std::string> names;auto bytes=contents(path);if(!bytes)return names;
  std::istringstream lines(*bytes);std::string line;
  while(std::getline(lines,line)){
   auto s=fold(trim(line));if(s.rfind("[textureoverride",0)==0||s.rfind("[shaderoverride",0)==0||
    s.rfind("[customshader",0)==0||s.rfind("namespace",0)==0)names.insert(s);
  }
  return names;
 };
 std::map<fs::path,std::set<std::string>> signatures;
 std::map<fs::path,std::vector<fs::path>> linked;
 for(auto& group:f.candidates){
  std::vector<fs::path> local;for(auto& p:f.entries)if(p.parent_path()==group.first)local.push_back(p);
  for(auto& option:group.second){
   const auto id=family(option);std::vector<fs::path> matches;
   for(auto& p:local){
    if(lower(p.filename())==lower(option.filename())){matches={p};break;}
    if(!id.empty()&&family(p)==id)matches.push_back(p);
   }
   if(matches.empty()&&id.empty()&&local.size()==1&&family(local.front()).empty())matches=local;
   if(matches.size()!=1)continue;
   const auto target=matches.front();
   if(lower(target.filename())!=lower(option.filename())){
    auto known=signatures.find(target);
    if(known==signatures.end())known=signatures.emplace(target,sections(target)).first;
    auto possible=sections(option);
    if(std::none_of(possible.begin(),possible.end(),[&](auto& s){return known->second.count(s);}))continue;
   }
   linked[target].push_back(option);
  }
 }
 for(auto& p:f.entries)add_preset(m,p,std::move(linked[p]));
}
inline void single_config(std::vector<Mod>& out,const fs::path& p){
 auto b=contents(p);if(!b||looks_migoto(*b))return;
 Mod m;m.automatic=true;m.id=auto_id(p);m.name=p.stem().wstring();
 if(contains(lower(m.name),{L"settings",L"config"})&&p.parent_path()!=game)m.name=p.parent_path().filename().wstring();
 m.category=classify(m.name);m.description=L"读取 "+relative_to(p,game).wstring()+L"。保存后由原 Mod 读取。";
 config_fields(m,p,*b);if(m.options.empty())return;
 if(m.category=="other")for(auto& o:m.options){auto c=classify(o.title);if(c!="other"){m.category=c;break;}}
 out.push_back(std::move(m));
}
inline void loose_file(std::vector<Mod>& out,const fs::path& p,const std::set<std::wstring>& claimed){
 auto name=lower(p.filename());if(name.rfind(L"disabled",0)==0)return;
 bool off=name.size()>8&&name.compare(name.size()-8,8,L".ini.off")==0;
 auto ext=lower(p.extension());if(!off&&ext!=L".ini"&&ext!=L".cfg")return;
 auto active=p;if(off)active.replace_extension();auto inactive=fs::path(active.wstring()+L".off");
 if(claimed.count(lower(active.stem()))||fs::exists(off?active:inactive))return;
 auto bytes=contents(p);if(!bytes)return;
 if(ext==L".cfg"||!looks_migoto(*bytes)){if(!off)single_config(out,p);return;}
 Mod m;m.id=auto_id(active);m.active_dir=active;m.disabled_dir=inactive;m.name=active.stem();m.category=classify(m.name);
 m.automatic=m.graphics_pack=true;m.description=L"3DMigoto · 独立入口 "+active.filename().wstring();
 Option o;o.key="Enabled";o.action=FileAction::Package;o.title=L"启用入口";o.values={L"关",L"开"};o.value=!off;
 m.options.push_back(std::move(o));add_preset(m,p,{});out.push_back(std::move(m));
}
inline void inspect_pack(std::vector<Mod>& out,const fs::path& dir,const std::set<std::wstring>& claimed){
 auto actual=dir.filename().wstring();auto name=actual;bool off=lower(name).rfind(L"disabled_",0)==0;
 if(off)name.erase(0,9);
 if(name.empty()||lower(name).rfind(L"disabled",0)==0||claimed.count(lower(name))||lower(name)==L"room"||fs::exists(dir/L"NiohModMenu.id"))return;
 if(contains(lower(name),{L"hdr ",L"hdr_",L"_hdr",L"hdr4",L"hdrm",L"hidebodydefinitionreplacer"}))return;
 Mod m;m.active_dir=dir.parent_path()/name;m.disabled_dir=dir.parent_path()/(L"DISABLED_"+name);
 if(fs::exists(off?m.active_dir:m.disabled_dir))return;
 PackFiles f;inventory(dir,f);
 if(f.entries.empty()){
  if(!off)for(auto& p:f.configs)single_config(out,p);
  return;
 }
 m.automatic=m.graphics_pack=true;m.id=auto_id(m.active_dir);m.name=name;m.category=classify(name);
 if(m.category=="other")for(auto& p:f.entries){auto c=classify(p.stem());if(c!="other"){m.category=c;break;}}
 m.description=L"3DMigoto · "+std::to_wstring(f.entries.size())+L" 个活动入口";
 if(!f.partial&&!f.native_parts&&f.configs.empty()){
  Option o;o.key="Enabled";o.action=FileAction::Package;o.title=L"启用整包";o.values={L"关",L"开"};o.value=!off;
  o.description=L"切换整个目录并请求重载。";m.options.push_back(std::move(o));
 }else m.description+=L" · 混合包，仅管理已识别的配置";
 add_graphics(m,f);if(!m.options.empty()||f.configs.empty())out.push_back(std::move(m));
 if(!off)for(auto& p:f.configs)single_config(out,p);
}
inline json record(const fs::path& file){
 auto bytes=contents(file);if(!bytes)return {};return json::parse(*bytes,nullptr,false);
}
// A future author's import receipt belongs to their installer and identifies
// the registered copy-appearance entry and its installed render resources.
inline bool import_record(const json& manifest){
 const auto item=manifest.find("copyAppearance");if(item==manifest.end()||!item->is_object())return false;
 auto entry=item->find("entryId");if(entry==item->end()||!entry->is_number_unsigned()||entry->get<uint64_t>()<=100||entry->get<uint64_t>()>0x7fffffff)return false;
 auto resource=[&](const char* key,std::initializer_list<const wchar_t*> suffixes){
  auto f=item->find(key);if(f==item->end()||!f->is_string())return false;
  auto rel=fs::u8path(f->get<std::string>());if(rel.empty()||rel.has_root_path())return false;
  for(const auto& part:rel)if(part==L".."||part==L".")return false;
  auto path=game/rel;auto ext=lower(path.extension());
  return std::find(suffixes.begin(),suffixes.end(),ext)!=suffixes.end()&&safe_path(path)&&regular(path);
 };
 return resource("renderer",{L".dll",L".asi"})&&resource("vertices",{L".bin",L".vb",L".buf"})&&resource("indices",{L".bin",L".ib",L".buf"});
}
inline void imported_appearances(std::vector<Mod>& out){
 auto host=game/L"TeaHouseCharacters";auto build=host/L"Build";auto receipt=record(build/L"menu-build.json");
 if(!receipt.is_object()||!receipt.contains("dll")||!receipt["dll"].is_string())return;
 auto dll=fs::u8path(receipt["dll"].get<std::string>());
 if(dll!=dll.filename()||lower(dll.extension())!=L".dll"||!safe_path(build/dll)||!regular(build/dll))return;
 auto sources=receipt.find("sources");if(sources==receipt.end()||!sources->is_object())return;
 auto add=[&](std::string id,std::wstring name,const wchar_t* stateKey){
  if(std::any_of(out.begin(),out.end(),[&](auto& m){return m.id==id;}))return;
  Mod m;m.id=std::move(id);m.name=std::move(name);m.category="model";m.automatic=true;
  m.description=L"已安装的独立复制样貌模型。在庵堂的「整理仪容 → 复制样貌」中选择并确认。";
  Option o;o.key="Appearance";o.title=L"复制样貌";o.action=FileAction::Info;
  o.values={GetPrivateProfileIntW(L"Appearance",stateKey,0,(build/L"appearance-state.ini").c_str())?L"上次已选":L"已导入"};
  o.description=L"由复制样貌菜单管理，可在那里切换回「原本的样貌」。";m.options.push_back(std::move(o));out.push_back(std::move(m));
 };
 auto pkg=host/L"Assets/Lenko";auto lenko=record(pkg/L"GPU/manifest.json");
 if(sources->contains("Source\\lenko_renderer.cpp")&&lenko.is_object()&&lenko.contains("files")&&lenko["files"].is_object()&&
   lenko["files"].contains("vertices.bin")&&lenko["files"].contains("indices.bin")&&
   regular(pkg/L"GPU/vertices.bin")&&regular(pkg/L"GPU/indices.bin")&&safe_path(pkg/L"GPU/vertices.bin")&&safe_path(pkg/L"GPU/indices.bin"))
  add("appearance-lenko",L"Lenko",L"Lenko");
 auto ach=game/L"AcheronAppearance";auto manifest=record(ach/L"Assets/manifest.json");
 if(sources->contains("Source\\acheron_bridge.cpp")&&manifest.is_object()&&manifest.contains("files")&&manifest["files"].is_object()&&
   manifest["files"].contains("Assets\\normal\\meshes\\DBBatch0.vb")&&safe_path(ach/L"Build/AcheronAppearance.dll")&&regular(ach/L"Build/AcheronAppearance.dll")&&
   safe_path(ach/L"Assets/normal/meshes/DBBatch0.vb")&&regular(ach/L"Assets/normal/meshes/DBBatch0.vb")&&regular(ach/L"Assets/normal/meshes/DBBatch0.ib"))
  add("appearance-acheron",L"黄泉",L"Acheron");
}
inline void discover_files(std::vector<Mod>& out){
 std::set<std::wstring> claimed;
 for(auto& m:out)claimed.insert(lower(wide(m.id)));
 size_t first=out.size();auto modsdir=game/L"Mods";imported_appearances(out);
 for(auto& p:children(modsdir)){
  if(is_dir(p))inspect_pack(out,p,claimed);
  else loose_file(out,p,claimed);
 }
 for(auto& parent:{game,game/L"scripts",game/L"plugins"}){
  for(auto& p:children(parent)){
   if(is_dir(p)){
    if(parent!=game||p==modsdir||lower(p.filename())==L"niohmodmenu")continue;
    for(auto n:{L"settings.ini",L"config.ini"})if(regular(p/n))single_config(out,p/n);
   }else if(lower(p.extension())==L".ini"||lower(p.extension())==L".cfg"){
    auto stem=lower(p.stem());if(stem==L"d3dx"||stem==L"d3dx_user"||stem==L"jiehuonative")continue;
    auto dll=p,asi=p;dll.replace_extension(L".dll");asi.replace_extension(L".asi");
    if(parent!=game||regular(dll)||regular(asi))single_config(out,p);
   }
  }
 }
 std::sort(out.begin()+first,out.end(),[](auto& a,auto& b){return a.name==b.name?a.id<b.id:a.name<b.name;});
}
inline bool write_setting(Mod& m,Option& o,int v){
 error=L"文件已变动或无法写入，请刷新设置。";
 if(!o.accepts(v))return false;
 if(o.action==FileAction::Package){
  if(!room_exclusion_configured()){error=L"加载器需要递归读取 Mods 并排除 DISABLED*。";return false;}
  auto from=v?m.disabled_dir:m.active_dir,to=v?m.active_dir:m.disabled_dir;
  if(!safe_path(from)||!safe_path(to)||fs::exists(to))return false;
  if(is_dir(from)){
   PackFiles now;inventory(from,now);
   if(now.native_parts||now.partial||!now.configs.empty()||now.entries.empty()){error=L"目录内容已改变，请刷新。";return false;}
  }else{auto bytes=contents(from);if(!bytes||!looks_migoto(*bytes))return false;}
  if(!MoveFileW(from.c_str(),to.c_str()))return false;
  auto rebase=[&](fs::path& path){
   if(path.empty())return;if(path==from){path=to;return;}auto rel=relative_to(path,from);
   if(!rel.empty()&&*rel.begin()!=L"..")path=to/rel;
  };
  for(auto& option:m.options){rebase(option.target);for(auto& path:option.alternatives)rebase(path);}
 }else{
  auto data=contents(o.target);if(!data)return false;std::string next;
  if(o.action==FileAction::Preset){
   if(fingerprint(*data)!=o.observed)return false;
   auto p=o.alternatives.at(v);if(p.empty()){error=L"当前自定义项仅表示文件状态。";return false;}
   auto dest=contents(p);if(!dest)return false;
   if(m.graphics_pack&&!looks_migoto(*dest)){error=L"该方案没有可识别的 3DMigoto 入口。";return false;}
   const auto backup=original(m,o.target);
   if(!regular(backup)&&!place_bytes(backup,*data,false))return false;
   // Preserve independent edits, including changes made after the first switch.
   if(o.alternatives[o.value].empty()){
    auto archive=backup;auto tag=std::to_wstring(fingerprint(*data));archive+=L".edit-"+tag;
    if(!regular(archive)&&!place_bytes(archive,*data,false))return false;
    o.alternatives[o.value]=archive;o.values[o.value]=L"已保存的自定义 "+tag;
   }
   next=std::move(*dest);
  }else if(o.action==FileAction::Scalar){
   IniText doc(*data);if(!doc.valid)return false;
   const IniField* found=nullptr;for(auto& f:doc.fields)if(fold(f.section)==fold(o.section)&&fold(f.name)==fold(o.field)){if(found)return false;found=&f;}
   if(!found||found->token!=o.lexeme)return false;
   std::string token,off,on;
   if(!o.tokens.empty())token=o.tokens.at(v);
   else if(binary_token(o.lexeme,o.field,off,on))token=v?on:off;
   else{auto temp=o;temp.value=v;auto value=temp.display();token.assign(value.begin(),value.end());}
   doc.text.replace(found->start,found->length,token);next=doc.encode();
  }else return false;
  if(contents(o.target)!=data||!place_bytes(o.target,next,true))return false;
  if(o.action==FileAction::Scalar){
   IniText doc(next);for(auto& f:doc.fields)if(f.section==o.section&&f.name==o.field){o.lexeme=f.token;break;}
   for(auto& option:m.options)if(option.target==o.target&&option.action==FileAction::Preset){
    option.observed=fingerprint(next);
    if(regular(original(m,o.target))){
     if(!option.alternatives.back().empty()){option.alternatives.push_back({});option.values.push_back(L"当前自定义");}
     option.value=int(option.values.size())-1;
    }
   }
  }
  o.observed=fingerprint(next);
 }
 o.value=v;
 error=m.graphics_pack?L"已保存，按加载器重载键后生效。":L"已保存，按原 Mod 的重载或重启方式生效。";
 return true;
}
} // namespace autos
