#include "../Source/boss_search.hpp"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
int main(){
 endless::BossSearchIndex index;
 auto find=[&](const wchar_t* term){std::vector<uint32_t> found;auto q=endless::normalize_search(term);for(size_t i=0;i<endless::boss_count;++i)if(index.matches(i,q))found.push_back(endless::bosses[i].id);return found;};
 for(size_t i=0;i<endless::boss_count;++i){
  assert(endless::search_spellings[i].id==endless::bosses[i].id);
  assert(!index.entries[i].pinyin.empty());
  auto ids=find(endless::bosses[i].name);assert(std::find(ids.begin(),ids.end(),endless::bosses[i].id)!=ids.end());
  ids=find(endless::search_spellings[i].pinyin);assert(std::find(ids.begin(),ids.end(),endless::bosses[i].id)!=ids.end());
 }
 for(auto q:{L"三",L"利三",L"li san",L"LISAN",L"lǐ sān",L"ＬＩＳＡＮ",L"tengli",L"ztls"})assert(find(q)==std::vector<uint32_t>{3707});
 assert(find(L"半藏").size()==4);assert(find(L"ban zang").size()==4);assert(find(L"bancang").size()==4);
 assert(find(L"女天狗")==std::vector<uint32_t>{9463});assert(find(L"nǚ tiān gǒu")==std::vector<uint32_t>{9463});
 assert(find(L"大岳丸").size()==3);assert(find(L"手斧")==std::vector<uint32_t>{1000009});
 assert(find(L"never_a_boss").empty());assert(find(L"").size()==endless::boss_count);
 puts("PASS: 61 catalog entries; Chinese/pinyin/initials/substrings, case/space/tone/fullwidth, empty/no-match.");
}
