#pragma once
#include "boss_catalog.hpp"
#include <string>
namespace endless {
// Syllable boundaries generate initials as well as full pinyin. Built once, on demand.
struct SearchSpelling {uint32_t id;const wchar_t* pinyin;const wchar_t* aliases;};
inline constexpr SearchSpelling search_spellings[]={
 {4321,L"ma tou gui",L""},{5570,L"yan yan luo",L""},{8995,L"ye dao shen",L""},
 {1580,L"lian you",L""},{2124,L"sui xiao",L"崇枭"},{4969,L"huo che",L""},
 {4885,L"liang mian su nuo",L""},{4156,L"chai tian sheng jia",L""},{6158,L"jiu tun tong zi",L""},
 {85,L"da yue wan ben pian",L""},{377,L"tu zhi zhu",L""},{7654,L"bai hu",L""},
 {8243,L"huang quan lei shen",L""},{8588,L"li wu mao zi",L""},{3095,L"huo meng gui",L""},
 {7325,L"yuan ling gui",L""},{8256,L"da ha ma",L""},{3972,L"ye xiao",L""},
 {4697,L"niu tou gui",L""},{3174,L"zhen bing zhi long",L""},{889,L"qian jing chang zheng",L""},
 {8659,L"feng xu he xiao liu",L""},{1972,L"teng ji lang yao guai",L"妖藤吉郎"},
 {4040,L"guo xin ju shi",L""},{6194,L"bian qing",L""},{1538,L"yuan yi jing",L""},
 {9463,L"gu dai nv tian gou",L""},{5691,L"jin chuan yi yuan",L""},{1369,L"zhai teng yi long",L""},
 {8124,L"qian tian li jia",L""},{5869,L"teng ji lang ren xing",L""},{479,L"wei lian",L""},
 {7485,L"yuan lai guang",L""},{833,L"lu wu dao man",L""},{7070,L"qi hei wu shi",L""},
 {1391,L"za he sun yi",L""},{3707,L"zhai teng li san",L""},{7793,L"song yong jiu xiu",L""},
 {1806,L"zhi tian xin chang",L""},{2829,L"ben duo zhong sheng",L""},{4954,L"sun lian",L""},
 {1000001,L"zhong yuan bu chuan wu dao ao chuan",L"武道奥转"},
 {1000002,L"si jian yuan xing xian dao",L""},{1000003,L"zu li yi hui shuang dao",L""},
 {1000004,L"fu bu ban zang qiang",L"fububancangqiang"},{1000005,L"ban tian jin shi fu",L"大斧"},
 {1000006,L"si jian yuan xing xian suo lian",L""},{1000007,L"si jian yuan xing xian da tai dao",L""},
 {1000008,L"fu bu ban zang xuan gun",L"fububancangxuangun"},{1000009,L"ban tian jin shi shou fu",L""},
 {1000010,L"wu ming ti dao lian",L""},{1000011,L"fu bu ban zang ji guan gun",L"fububancangjiguangun"},
 {1000012,L"jia teng duan zang shou jia",L"jiatengduancangshoujia"},{1000013,L"kong hai",L""},
 {1000014,L"ming zhi guang xiu jue bie wang ri",L""},{1000015,L"pu sheng shi xiang",L"蒲生氏乡 浦生氏乡"},
 {1000016,L"da yue wan tai chu zhi gui",L"裤子大岳丸 裤子大舅 kuzi dayuewan"},
 {1000017,L"da yue wan ying yu yan mou",L"迅幻猛大岳丸 引入眼眸 引入眼睛 yinruyanmou"},
 {1000018,L"hai ru dao er jie duan",L""},
 {1000019,L"jia teng duan zang ren dao ao chuan",L"加藤鸢 jiatengyuan jiatengduancangrendaoaochuan"},
 {1000020,L"fu bu ban zang ren shu ao yi",L"忍者半藏 fububancangrenshuaoyi"}
};
static_assert(std::size(search_spellings)==boss_count);
inline std::wstring normalize_search(const wchar_t* text){
 std::wstring out;
 for(;*text;++text){wchar_t c=*text;
  if(c>=0xff01&&c<=0xff5e)c-=0xfee0;
  if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';
  if(c==L'ā'||c==L'á'||c==L'ǎ'||c==L'à')c=L'a';
  else if(c==L'ē'||c==L'é'||c==L'ě'||c==L'è')c=L'e';
  else if(c==L'ī'||c==L'í'||c==L'ǐ'||c==L'ì')c=L'i';
  else if(c==L'ō'||c==L'ó'||c==L'ǒ'||c==L'ò')c=L'o';
  else if(c==L'ū'||c==L'ú'||c==L'ǔ'||c==L'ù')c=L'u';
  else if(c==L'ü'||c==L'ǖ'||c==L'ǘ'||c==L'ǚ'||c==L'ǜ')c=L'v';
  if((c>=L'a'&&c<=L'z')||(c>=L'0'&&c<=L'9')||(c>=0x3400&&c<=0x9fff))out+=c;
 }
 return out;
}
struct BossSearchIndex {
 struct Entry {std::wstring name,pinyin,initials,aliases;};
 std::array<Entry,boss_count> entries;
 BossSearchIndex(){for(size_t i=0;i<boss_count;++i){
  auto& e=entries[i];e.name=normalize_search(bosses[i].name);
  e.pinyin=normalize_search(search_spellings[i].pinyin);e.aliases=normalize_search(search_spellings[i].aliases);
  bool first=true;for(auto p=search_spellings[i].pinyin;*p;++p){if(*p==L' ')first=true;else if(first){e.initials+=*p;first=false;}}
 }}
 bool matches(size_t i,const std::wstring& query)const{
  if(query.empty())return true;if(i>=boss_count)return false;auto& e=entries[i];
  return e.name.find(query)!=std::wstring::npos||e.pinyin.find(query)!=std::wstring::npos||
   e.initials.find(query)!=std::wstring::npos||e.aliases.find(query)!=std::wstring::npos;
 }
};
}
