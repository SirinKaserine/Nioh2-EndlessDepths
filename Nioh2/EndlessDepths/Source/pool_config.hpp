#pragma once
#include "boss_catalog.hpp"
#include <cwchar>
#include <cwctype>
#include <string>
namespace endless {
inline bool valid_pool(const std::vector<uint32_t>& ids){
 if(ids.empty()||ids.size()>boss_count)return false;
 for(size_t i=0;i<ids.size();++i){if(!boss(ids[i]))return false;for(size_t j=0;j<i;++j)if(ids[i]==ids[j])return false;}
 return true;
}
inline std::vector<uint32_t> parse_pool(const wchar_t* text){
 std::vector<uint32_t> ids;auto p=text;
 while(*p){
  while(iswspace(*p))++p;
  if(*p<L'0'||*p>L'9')return {};
  uint64_t value=0;
  while(*p>=L'0'&&*p<=L'9'){value=value*10+(*p++-L'0');if(value>UINT32_MAX)return {};}
  ids.push_back(static_cast<uint32_t>(value));while(iswspace(*p))++p;
  if(!*p)break;if(*p++!=L','||!*p)return {};
 }
 return valid_pool(ids)?ids:std::vector<uint32_t>{};
}
inline std::wstring pool_text(const std::vector<uint32_t>& ids){
 std::wstring text;for(auto id:ids){if(!text.empty())text+=L',';text+=std::to_wstring(id);}return text;
}
}
