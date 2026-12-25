#define NOMINMAX
#include "registry.hpp"
#include <cassert>
#include <iostream>
namespace nm {
#include "skin_state.hpp"
#include "manager_model.hpp"
}
using namespace nm;
static void put(const fs::path& p,const std::string& s){fs::create_directories(p.parent_path());std::ofstream(p,std::ios::binary)<<s;}
static Mod& lookup(const std::string& id){for(auto& m:mods)if(m.id==id)return m;assert(false);std::abort();}
static Option& setting(Mod& m,FileAction a){for(auto& o:m.options)if(o.action==a)return o;assert(false);std::abort();}
static Option& field(Mod& m,const char* key){for(auto& o:m.options)if(o.field==key)return o;assert(false);std::abort();}
static std::string sample(const std::string& text){return "[TextureOverrideBody]\r\nhash = 11223344\r\n; "+text+"\r\n";}
int main(int argc,char** argv){
 assert(argc==3);game=fs::absolute(fs::u8path(argv[2])).lexically_normal();
 if(std::string(argv[1])=="list"){
  auto start=GetTickCount64();discover();std::cout<<"scan ms "<<GetTickCount64()-start<<"\n";
  for(auto& m:mods){std::cout<<m.id<<" "<<m.category<<" "<<fs::path(m.name).u8string()<<" controls "<<m.options.size()<<"\n";}
  return 0;
 }
 assert(game.parent_path()==fs::temp_directory_path()&&game.filename().wstring().rfind(L"nmf-auto-",0)==0);
 auto root=game/L"Mods";auto asset=root/L"Costume";auto target=asset/L"main.ini";
 auto vdir=game/L"NiohModMenu/Variants/Mods/Costume/main.ini";auto loose=root/L"NightMap.ini";
 put(game/L"d3dx.ini","[Include]\ninclude_recursive = Mods\nexclude_recursive=DISABLED*\n");
 put(target,sample("user original"));put(asset/L"DISABLED Options/Blue.ini",sample("blue"));
 put(asset/L"DISABLED Options/Unrelated.ini","[TextureOverrideOther]\nhash=99");
 put(asset/L"face.vb","mesh");put(vdir/L"green.ini",sample("green"));put(loose,sample("night"));
 put(root/L"HDR 4.0 Outfit/ignore.ini",sample("no"));put(root/L"mixed-shader/a.ini",sample("mixed"));put(root/L"mixed-shader/helper.dll","fixture");
 auto cfg=root/L"DropRate.cfg";const std::string before="\xef\xbb\xbf[Loot]\r\nEnabled = ON ; user\r\nRatio = 1.25 ; precise\r\nDuplicate=4\r\nduplicate=5\r\n[Memory]\r\nPlayerRootRVA=0x02\r\n";
 put(cfg,before);auto cfgChoices=game/L"NiohModMenu/Variants/Mods/DropRate.cfg";put(cfgChoices/L"low.cfg","[Loot]\nEnabled=off\nRate=3\n");
 discover();auto id=autos::auto_id(asset);auto& m=lookup(id);assert(m.category=="materials");
 for(auto& x:mods)assert(x.category!="model"&&x.name.find(L"HDR")==std::wstring::npos);
 auto& preset=setting(m,FileAction::Preset);assert(preset.values.size()==3&&preset.value==0);
 int blue=0;for(int i=1;i<int(preset.values.size());++i)if(preset.values[i]==L"Blue")blue=i;assert(blue);
 assert(save(m,preset,blue)&&autos::contents(target)==sample("blue"));assert(autos::contents(preset.alternatives[0])==sample("user original"));
 auto& enabled=setting(m,FileAction::Package);assert(save(m,enabled,0)&&!fs::exists(asset));assert(fs::exists(m.disabled_dir/L"face.vb"));
 assert(save(m,preset,0)&&autos::contents(m.disabled_dir/L"main.ini")==sample("user original"));
 discover();auto& off=lookup(id);assert(setting(off,FileAction::Package).value==0);assert(save(off,setting(off,FileAction::Package),1));
 auto& again=setting(off,FileAction::Preset);assert(again.value==0);put(target,sample("external"));assert(!save(off,again,blue)&&autos::contents(target)==sample("external"));
 discover();auto& modified=lookup(id);auto& variants=setting(modified,FileAction::Preset);assert(variants.alternatives.back().empty());assert(save(modified,variants,blue));assert(save(modified,variants,int(variants.values.size()-1)));assert(autos::contents(target)==sample("external"));
 discover();auto& mm=lookup(autos::auto_id(root/L"mixed-shader"));for(auto& o:mm.options)assert(o.action!=FileAction::Package);
 auto& lm=lookup(autos::auto_id(loose));assert(save(lm,setting(lm,FileAction::Package),0));assert(fs::exists(fs::path(loose.wstring()+L".off")));
 assert(save(lm,setting(lm,FileAction::Package),1));
 auto& cm=lookup(autos::auto_id(cfg));assert(cm.category=="loot"&&cm.options.size()==3);
 assert(field(cm,"Enabled").key=="Enabled"&&save(cm,field(cm,"Enabled"),0));
 auto& ratio=field(cm,"Ratio");assert(ratio.display()==L"1.25"&&save(cm,ratio,126));
 auto expected=before;expected.replace(expected.find("= ON"),4,"= OFF");expected.replace(expected.find("1.25"),4,"1.26");assert(autos::contents(cfg)==expected);
 auto& cv=setting(cm,FileAction::Preset);assert(save(cm,cv,1));discover();auto& replaced=lookup(autos::auto_id(cfg));assert(field(replaced,"Rate").value==3);
 assert(save(replaced,setting(replaced,FileAction::Preset),0)&&autos::contents(cfg)==expected);
 std::wstring sample16=L"[Main]\r\nEnabled=True ; 中文\r\n";auto utf16=root/L"SampleUTF16.cfg";
 put(utf16,std::string("\xff\xfe",2)+std::string((char*)sample16.data(),sample16.size()*2));discover();auto& um=lookup(autos::auto_id(utf16));
 assert(save(um,field(um,"Enabled"),0));auto encoded=autos::contents(utf16);assert(encoded&&encoded->substr(0,2)=="\xff\xfe"&&autos::IniText(*encoded).text.find("False")!=std::string::npos);
 auto host=game/L"TeaHouseCharacters";put(host/L"Build/menu-build.json",R"({"dll":"menu.dll","sources":{"Source\\lenko_renderer.cpp":"x","Source\\acheron_bridge.cpp":"x"}})");
 put(host/L"Build/menu.dll","x");put(host/L"Assets/Lenko/GPU/manifest.json",R"({"files":{"vertices.bin":"x","indices.bin":"x"}})");
 put(host/L"Assets/Lenko/GPU/vertices.bin","v");discover();for(auto& x:mods)assert(x.category!="model");
 put(host/L"Assets/Lenko/GPU/indices.bin","i");discover();assert(lookup("appearance-lenko").category=="model");
 auto declared=json::parse(R"({"copyAppearance":{"entryId":123456,"renderer":"TeaHouseCharacters/Build/menu.dll","vertices":"TeaHouseCharacters/Assets/Lenko/GPU/vertices.bin","indices":"TeaHouseCharacters/Assets/Lenko/GPU/indices.bin"}})");
 assert(autos::import_record(declared));declared["copyAppearance"]["renderer"]="../outside.dll";assert(!autos::import_record(declared));
 mods.clear();
 for(auto id:{"weapon-bag","jiehuo-icon","endless-depths"}){
  Mod m;m.id=id;m.category=m.id=="jiehuo-icon"?"ui":"gameplay";m.name=wide(id);
  m.description=L"彩色显示";Option o;o.key="Enabled";o.values={L"关",L"开"};o.value=m.id!="weapon-bag";m.options.push_back(o);mods.push_back(m);
 }
 assert((filtered(L"彩色",1)==std::vector<int>{2,0}));
 assert((filtered(L"彩色",2)==std::vector<int>{1}));assert(filtered(L"WEAPON",1)==std::vector<int>{0});assert(filtered(L"WEAPON",2).empty());
 manager={};rebuild_list(false);assert(manager.selection==1);
 mods[1].description=std::wstring(360,L'雪');detail_layout();assert(manager.details.front().action==Act::Expand);
 auto selected=manager.selection;manager.expanded=true;detail_layout();assert(manager.total>300&&manager.selection==selected);
 mods[1].description=L"短简介";detail_layout();assert(manager.details.empty());
 puts("PASS: folder and loose switches, variants, originals and independent edits, INI scalars/UTF16, exclusions and positive model discovery");
}
