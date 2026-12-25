#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <mutex>
#include <string>
#include <vector>
#include <optional>
#include <cwctype>
#include <sstream>
#include "../ThirdParty/json.hpp"
namespace nm {
namespace fs=std::filesystem;
using json=nlohmann::json;
inline bool identifier(const std::string& s){
 return !s.empty()&&s.size()<=64&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")==s.npos;
}
inline std::wstring wide(const std::string& s){
 if(s.empty())return {};
 int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
 if(!n)throw std::runtime_error("invalid UTF-8");
 std::wstring w(n,0);MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),w.data(),n);return w;
}
inline std::wstring field(const json& j,const char* k,size_t max){
 auto w=wide(j.at(k).get<std::string>());if(w.empty()||w.size()>max||w.find_first_of(L"\r\n")!=w.npos||w.find(L'\0')!=w.npos)throw std::runtime_error(k);return w;
}
enum class FileAction {None, Package, Preset, Scalar, Info};
struct Option {std::string key;std::wstring title,description;std::vector<std::wstring> values;int value=0,initial=0,minimum=0,maximum=0,step=1;bool numeric=false,live=false;
 FileAction action=FileAction::None;fs::path target;std::vector<fs::path> alternatives;
 std::string section,field,lexeme;std::vector<std::string> tokens;int precision=0;uint64_t observed=0;
 bool accepts(int n)const{return numeric?(n>=minimum&&n<=maximum&&(n-minimum)%step==0):(n>=0&&size_t(n)<values.size());}
 std::wstring display()const{
  if(!numeric)return values.at(value);
  if(!precision)return std::to_wstring(value);
  auto s=std::to_wstring(std::abs(value));s.insert(0,std::max(0,precision+1-int(s.size())),L'0');
  s.insert(s.size()-precision,1,L'.');return value<0?L"-"+s:s;
 }};
struct Mod {std::string id,category;bool migoto=false;std::wstring name,description;std::vector<Option> options;
 fs::path active_dir,disabled_dir;bool automatic=false,graphics_pack=false;
};
struct Binding{fs::path path;std::wstring section,key;};
inline fs::path game;
inline std::vector<Mod> mods;
inline std::wstring error;
inline std::atomic<int> hud_flags{0}, hud_percent{100};
inline bool legacy_installed(const std::string& id){
 if(id=="endless-depths")return fs::is_regular_file(game/L"EndlessDepths/Build/Autoload.ini");
 if(id=="weapon-bag")return fs::is_regular_file(game/L"SirinWeaponBag/Installed/SirinWeaponBag.dll");
 if(id=="jiehuo-icon")return fs::is_regular_file(game/L"JiehuoNative.ini");
 return true;
}
inline Binding binding(const Mod& m,const Option& o){
 if(m.id=="weapon-bag"){
  auto installed=game/L"SirinWeaponBag/Installed/SirinWeaponBag.ini";
  if(o.key=="Enabled")return {installed,L"Main",L"Enabled"};
  wchar_t p[32768]{};GetPrivateProfileStringW(L"UI",L"PreferencesFile",installed.c_str(),p,32768,installed.c_str());
  if(o.key=="DeadzonePreset")return {p,L"Controller",L"DeadzonePreset"};
  if(o.key=="Invert")return {p,L"Controls",L"InvertPrimarySecondary"};
 }
 if(m.id=="jiehuo-icon"&&o.key=="Enabled")return {game/L"JiehuoNative.ini",L"Features",L"hud"};
 return {game/L"NiohModMenu/Config"/(m.id+".ini"),L"Settings",wide(o.key)};
}
// An opt-in asset pack keeps its textures in place. Only its one entry INI
// changes extension before asking 3DMigoto to reload its configuration.
inline fs::path asset_entry(const Mod& m){
 auto dir=game/L"Mods"/m.id;
 for(const auto& p:{game/L"Mods",dir,dir/L"NiohModMenu.id"}){
  DWORD a=GetFileAttributesW(p.c_str());if(a==INVALID_FILE_ATTRIBUTES||(a&FILE_ATTRIBUTE_REPARSE_POINT))return {};
 }
 std::ifstream mark(dir/L"NiohModMenu.id");std::string id;std::getline(mark,id);if(!id.empty()&&id.back()=='\r')id.pop_back();
 if(id!=m.id)return {};
 return dir/L"mod.ini";
}
inline int asset_state(const fs::path& on){
 if(on.empty())return -1;
 auto state=[](const fs::path& p){DWORD a=GetFileAttributesW(p.c_str());if(a==INVALID_FILE_ATTRIBUTES)return 0;return a&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)?-1:1;};
 auto a=state(on),b=state(on.wstring()+L".off");return a==1&&b==0?1:a==0&&b==1?0:-1;
}
// This community pack has 17 independent entry INIs. Rename its single
// verified folder atomically, so a crash cannot leave half a map enabled.
inline bool sha256_matches(const fs::path&,const char*);
inline fs::path room_path(bool enabled){return game/L"Mods"/(enabled?L"ROOM":L"DISABLED_ROOM");}
inline int room_state(){
 auto on=room_path(true),off=room_path(false);std::error_code ec;
 bool a=fs::exists(on,ec),b=fs::exists(off,ec);if(ec||a==b)return -1;auto dir=a?on:off;
 if(!fs::is_directory(dir,ec))return -1;
 for(auto path:{game,game/L"Mods",dir}){auto flags=GetFileAttributesW(path.c_str());if(flags==INVALID_FILE_ATTRIBUTES||(flags&FILE_ATTRIBUTE_REPARSE_POINT))return -1;}
 const std::pair<const char*,const char*> entries[]={
#include "room_pack.inc"
 };
 std::set<std::wstring> expected;
 for(auto [name,digest]:entries){auto path=dir/name;
  for(auto part:{path.parent_path(),path})if(GetFileAttributesW(part.c_str())&FILE_ATTRIBUTE_REPARSE_POINT)return -1;
  if(!sha256_matches(path,digest))return -1;expected.insert(path.lexically_normal().wstring());
 }
 for(fs::recursive_directory_iterator it(dir,ec),end;it!=end&&!ec;it.increment(ec)){
  auto path=it->path();if(GetFileAttributesW(path.c_str())&FILE_ATTRIBUTE_REPARSE_POINT)return -1;
  auto ext=path.extension().wstring();
  if(!_wcsicmp(ext.c_str(),L".ini")&&!expected.count(path.lexically_normal().wstring()))return -1;
  if(!_wcsicmp(ext.c_str(),L".dll")||!_wcsicmp(ext.c_str(),L".asi")||!_wcsicmp(ext.c_str(),L".exe"))return -1;
 }
 return ec?-1:int(a);
}
inline bool room_exclusion_configured(){
 std::ifstream profile(game/L"d3dx.ini");std::string line;bool include=false,excluded=false,reads_mods=false;
 while(std::getline(profile,line)){
  line=line.substr(0,line.find(';'));
  line.erase(std::remove_if(line.begin(),line.end(),[](char c){return c==' '||c=='\t'||c=='\r';}),line.end());
  for(char& c:line)if(c>='A'&&c<='Z')c+=32;
  if(line.empty())continue;if(line[0]=='[')include=line=="[include]";
  else if(include){if(line=="exclude_recursive=disabled*")excluded=true;if(line=="include_recursive=mods")reads_mods=true;}
 }
 return excluded&&reads_mods;
}
inline int value(const Mod& m,const Option& o){
 if(m.migoto&&o.key=="Enabled"){int v=m.id=="ROOM"?room_state():asset_state(asset_entry(m));return v<0?0:v;}
 auto b=binding(m,o);int v=GetPrivateProfileIntW(b.section.c_str(),b.key.c_str(),o.initial,b.path.c_str());
 return o.accepts(v)?v:o.initial;
}
inline void update_hud(){
 int flags=0;bool enabled=true;for(auto& m:mods)if(m.id=="endless-depths")for(auto& o:m.options){
  if(o.key=="Enabled")enabled=o.value!=0;
  if(o.key=="CounterSize")hud_percent=o.value;
  if(!o.value)continue;
  if(o.key=="Counter")flags|=1;if(o.key=="RoomBest")flags|=2;if(o.key=="AccountBest")flags|=4;
 }
 hud_flags.store(enabled?flags:0);
}
#include "auto_mods.hpp"
inline Mod parse(const json& j){
 if(j.at("schema")!=1)throw std::runtime_error("schema");
 Mod m; m.id=j.at("id");auto backend=j.value("backend",std::string("settings"));if(backend!="settings"&&backend!="3dmigoto")throw std::runtime_error("backend");m.migoto=backend=="3dmigoto";m.category=j.at("category");m.name=field(j,"name",56);m.description=field(j,"description",2048);
 static const std::set<std::string> categories={"gameplay","character","materials","model","weapon","map","loot","affix","stats","ui","graphics","other"};
 if(!identifier(m.id)||!categories.count(m.category))throw std::runtime_error("id/category");
 if(m.category=="model"&&(m.migoto||!autos::import_record(j)))throw std::runtime_error("copy appearance resources");
 auto& rows=j.at("settings");if(!rows.is_array()||rows.empty()||rows.size()>96)throw std::runtime_error("settings");
 std::set<std::string> keys;
 for(auto& r:rows){Option o;o.key=r.at("key");o.title=field(r,"label",54);o.description=field(r,"description",220);
  if(!identifier(o.key)||!keys.insert(o.key).second)throw std::runtime_error("setting key");
  auto type=r.value("type",std::string("choice"));if(type!="integer"&&type!="choice")throw std::runtime_error("type");o.numeric=type=="integer";
  if(o.numeric){o.minimum=r.at("min").get<int>();o.maximum=r.at("max").get<int>();o.step=r.value("step",1);
   if(o.minimum< -1000000||o.maximum>1000000||o.minimum>=o.maximum||o.step<=0||(o.maximum-o.minimum)%o.step)throw std::runtime_error("numeric range");
  }else{auto& choices=r.at("values");if(!choices.is_array()||choices.size()<2||choices.size()>32)throw std::runtime_error("values");
  for(auto& v:choices){auto w=wide(v.get<std::string>());if(w.empty()||w.size()>48||w.find_first_of(L"\r\n")!=w.npos||w.find(L'\0')!=w.npos)throw std::runtime_error("value label");o.values.push_back(w);}}
  o.initial=r.at("default").get<int>();auto apply=r.at("apply").get<std::string>();if(apply!="live"||!o.accepts(o.initial))throw std::runtime_error("apply/default");
  o.live=apply=="live";o.value=value(m,o);m.options.push_back(std::move(o));
 }
 if(m.migoto&&std::none_of(m.options.begin(),m.options.end(),[](const Option& o){return o.key=="Enabled"&&o.values.size()==2;}))throw std::runtime_error("missing pack switch");
 return m;
}
inline void discover(){
 std::vector<Mod> result;std::error_code ec;std::vector<fs::path> paths;auto dir=game/L"NiohModMenu/Manifests";
 for(auto& e:fs::directory_iterator(dir,ec))if(e.path().extension()==L".json"&&e.is_regular_file(ec))paths.push_back(e.path());
 std::sort(paths.begin(),paths.end());error.clear();
 for(auto& p:paths){try{
  if(fs::file_size(p)>256*1024)throw std::runtime_error("size");
  std::ifstream in(p);auto m=parse(json::parse(in));if(p.stem()!=fs::path(m.id))throw std::runtime_error("filename");
  if(m.migoto&&m.id=="ROOM"){
   if(!fs::exists(room_path(true))&&!fs::exists(room_path(false)))continue;
   if(room_state()<0)throw std::runtime_error("ROOM version");
  }else if(m.migoto&&asset_state(asset_entry(m))<0)throw std::runtime_error("asset entry");
  if(!legacy_installed(m.id))continue;
  if(m.id=="endless-depths"){
   std::ifstream build(game/L"EndlessDepths/Build/unified-manifest.json");auto info=json::parse(build,nullptr,false);
   if(!info.is_object()||info.value("menu_api",0)<1){
    m.description=L"已检测到旧版无尽深层。安装配套的 1.2 预览版后可在此设置。";m.options.clear();
   }
  }
  result.push_back(std::move(m));
 }catch(const std::exception&){error=L"有清单无法读取："+p.filename().wstring();}}
 try{autos::discover_files(result);}catch(const std::exception&){error=L"部分 Mod 文件暂时无法读取。";}
 mods.swap(result);update_hud();
}
using ChangeFn=void(WINAPI*)(const char*,int);
inline std::map<std::string,ChangeFn> callbacks;
inline std::mutex callback_mutex;
using ApplyFn=int(WINAPI*)(const char*,int);
inline std::map<std::string,ApplyFn> apply_callbacks;
inline bool sha256_matches(const fs::path& path,const char* expected){
 std::ifstream file(path,std::ios::binary);if(!file)return false;
 BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
 bool ok=BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)>=0;
 std::array<unsigned char,16384> chunk{};unsigned char digest[32]{};
 while(ok&&file){file.read((char*)chunk.data(),chunk.size());if(file.gcount())ok=BCryptHashData(hash,chunk.data(),ULONG(file.gcount()),0)>=0;}
 ok=ok&&file.eof()&&BCryptFinishHash(hash,digest,32,0)>=0;
 if(hash)BCryptDestroyHash(hash);BCryptCloseAlgorithmProvider(alg,0);
 char result[65]{};for(int i=0;i<32;++i)snprintf(result+i*2,3,"%02x",digest[i]);
 return ok&&strcmp(result,expected)==0;
}
inline int jiehuo_hud(int value){
 HMODULE mod=GetModuleHandleW(L"JiehuoNative.dll");if(!mod)return 0;
 // Adapter for our published HUD 1.0.1. Touch only its original Features.hud
 // boolean. Leave Features.weapon and shared renderer resources intact.
 static bool verified=[&]{wchar_t path[32768];if(!GetModuleFileNameW(mod,path,32768))return false;
  return sha256_matches(path,"1c80b66ca488e6d53f9463df12cd8a11f1d2d9b7809fb4010778d51b8aea4d16");}();
 if(!verified)return 0;
 auto flag=reinterpret_cast<volatile char*>(reinterpret_cast<uintptr_t>(mod)+0x6e4a0);
 __atomic_store_n(flag,static_cast<char>(value),__ATOMIC_RELEASE);return *flag==value;
}
inline int apply_setting(const Mod& m,const Option& o,int v){
 if(m.id=="endless-depths"&&o.key!="Enabled")return 1;
 ApplyFn fn=nullptr;ChangeFn notify=nullptr;
 {std::lock_guard<std::mutex> lock(callback_mutex);auto i=apply_callbacks.find(m.id);if(i!=apply_callbacks.end())fn=i->second;
  auto n=callbacks.find(m.id);if(n!=callbacks.end())notify=n->second;}
 if(fn)return fn(o.key.c_str(),v);
 auto name=m.id=="weapon-bag"?L"SirinWeaponBag.dll":m.id=="endless-depths"?L"EndlessRuntime.dll":nullptr;
 if(name){auto h=GetModuleHandleW(name);fn=h?(ApplyFn)GetProcAddress(h,"NMF_ApplySetting"):nullptr;if(fn)return fn(o.key.c_str(),v);}
 if(m.id=="jiehuo-icon"&&o.key=="Enabled")return jiehuo_hud(v);
 if(notify){notify(o.key.c_str(),v);return 1;}return 0;
}
inline ULONGLONG reload_key_until=0;
inline void release_reload_key(){
 if(reload_key_until&&GetTickCount64()>=reload_key_until){
  INPUT up{};up.type=INPUT_KEYBOARD;up.ki.wVk=VK_F10;up.ki.dwFlags=KEYEVENTF_KEYUP;
  if(SendInput(1,&up,sizeof(up)))reload_key_until=0;
 }
}
inline bool can_reload_assets(){
 wchar_t key[100]{};auto ini=game/L"d3dx.ini";GetPrivateProfileStringW(L"Hunting",L"reload_config",L"",key,100,ini.c_str());
 auto fg=GetForegroundWindow();DWORD pid=0;GetWindowThreadProcessId(fg,&pid);
 if(!GetModuleHandleW(L"d3d11.dll")||_wcsicmp(key,L"no_modifiers VK_F10")||pid!=GetCurrentProcessId()||reload_key_until)return false;
 for(int v:{VK_SHIFT,VK_CONTROL,VK_MENU,VK_LWIN,VK_RWIN,VK_F10})if(GetAsyncKeyState(v)&0x8000)return false;
 return true;
}
inline bool save(Mod& m,Option& o,int v){
 if(!o.accepts(v))return false;
 if(m.automatic){
  if(m.category=="map"&&m.graphics_pack){
   auto module=GetModuleHandleW(L"EndlessRuntime.dll");
   using Allowed=BOOL(WINAPI*)();auto allowed=module?(Allowed)GetProcAddress(module,"NMF_MapReloadAllowed"):nullptr;
   if(module&&(!allowed||!allowed())){error=L"请在退出同行房间后切换地图。";return false;}
  }
  if(!autos::write_setting(m,o,v))return false;
  if(m.graphics_pack&&room_exclusion_configured()&&can_reload_assets()){
   INPUT down{};down.type=INPUT_KEYBOARD;down.ki.wVk=VK_F10;
   if(SendInput(1,&down,sizeof(down))){reload_key_until=GetTickCount64()+90;error=L"已保存，已请求 3DMigoto 重载。";}
  }
  return true;
 }
 if(m.migoto&&o.key=="Enabled"){
  const bool room=m.id=="ROOM";
  auto on=room?room_path(true):asset_entry(m);int current=room?room_state():asset_state(on);if(current<0||v<0||v>1)return false;
  auto off=room?room_path(false):fs::path(on.wstring()+L".off");
  if(m.category=="map"){
   auto module=GetModuleHandleW(L"EndlessRuntime.dll");
   using Allowed=BOOL(WINAPI*)();auto allowed=module?(Allowed)GetProcAddress(module,"NMF_MapReloadAllowed"):nullptr;
   if(module&&(!allowed||!allowed())){error=L"请在退出同行房间后切换地图。";return false;}
  }
  if(room&&!room_exclusion_configured()){error=L"地图加载器缺少 Mods 目录或 DISABLED 目录排除规则。";return false;}
  if(current!=v){
   if(!can_reload_assets()){error=L"请确认地图加载器使用默认 F10 重载键，并松开修饰键。";return false;}
   auto from=v?off:on,to=v?on:off;if(!MoveFileW(from.c_str(),to.c_str()))return false;
   INPUT down{};down.type=INPUT_KEYBOARD;down.ki.wVk=VK_F10;
   if(!SendInput(1,&down,sizeof(down))){MoveFileW(to.c_str(),from.c_str());return false;}
   reload_key_until=GetTickCount64()+90;
  }
  o.value=v;return true;
 }
 auto b=binding(m,o);std::error_code ec;fs::create_directories(b.path.parent_path(),ec);
 if(ec||!WritePrivateProfileStringW(b.section.c_str(),b.key.c_str(),std::to_wstring(v).c_str(),b.path.c_str()))return false;
 int result=apply_setting(m,o,v);
 if(result!=1){
  bool restored=WritePrivateProfileStringW(b.section.c_str(),b.key.c_str(),std::to_wstring(o.value).c_str(),b.path.c_str())!=0;
  error=!restored?L"设置恢复失败，请检查配置文件。":result==-2?L"同行队伍已连接，请离开房间后切换。":L"此版本未接入实时设置，请安装适配版。";return false;
 }
 o.value=v;update_hud();return true;
}
}
