// Native identities from the local character table; extra variants remain under combat validation.
#pragma once
#include <array>
#include <vector>
#include <algorithm>
#include <cstdint>
namespace endless {
struct Boss {uint32_t id,character;const wchar_t* name;bool human;uint32_t placement;};
inline constexpr Boss bosses[]={
 {4321,417584,L"\u9a6c\u5934\u9b3c",false,13292},
 {5570,407849,L"\u70df\u70df\u7f57",false,10219},
 {8995,509823,L"\u591c\u5200\u795e",false,10361},
 {1580,938259,L"\u9570\u9f2c",false,11544},
 {2124,880916,L"\u795f\u67ad",false,10045},
 {4969,912680,L"\u706b\u8f66",false,17766},
 {4885,989208,L"\u4e24\u9762\u5bbf\u50a9",false,16802},
 {4156,556938,L"\u67f4\u7530\u80dc\u5bb6",false,17463},
 {6158,84042,L"\u9152\u541e\u7ae5\u5b50",false,19044},
 {85,496029,L"\u5927\u5cb3\u4e38\uff08\u672c\u7bc7\uff09",false,12986},
 {377,211693,L"\u571f\u8718\u86db",false,16986},
 {7654,873632,L"\u767d\u864e",false,11885},
 {8243,841869,L"\u9ec4\u6cc9\u96f7\u795e",false,13361},
 {8588,194646,L"\u7acb\u4e4c\u5e3d\u5b50",false,19793},
 {3095,868755,L"\u7978\u68a6\u9b3c",false,19787},
 {7325,257268,L"\u6028\u7075\u9b3c",false,16307},
 {8256,630596,L"\u5927\u86e4\u87c6",false,14121},
 {3972,390057,L"\u591c\u67ad",false,17937},
 {4697,661251,L"\u725b\u5934\u9b3c",false,15801},
 {3174,921520,L"\u771f\u67c4\u76f4\u9686",false,16590},
 {889,666943,L"\u6d45\u4e95\u957f\u653f",false,14700},
 {8659,267188,L"\u8702\u987b\u8d3a\u5c0f\u516d",false,15037},
 {1972,773536,L"\u85e4\u5409\u90ce\uff08\u5996\u602a\uff09",false,19398},
 {4040,719097,L"\u679c\u5fc3\u5c45\u58eb",false,12071},
 {6194,820583,L"\u5f01\u5e86",false,11162},
 {1538,257396,L"\u6e90\u4e49\u7ecf",false,19443},
 {9463,584805,L"\u53e4\u4ee3\u5973\u5929\u72d7",false,17304},
 {5691,593386,L"\u4eca\u5ddd\u4e49\u5143",true,17477},
 {1369,960060,L"\u658b\u85e4\u4e49\u9f99",true,10073},
 {8124,680342,L"\u524d\u7530\u5229\u5bb6",true,19824},
 {5869,83844,L"\u85e4\u5409\u90ce\uff08\u4eba\u5f62\uff09",true,17329},
 {479,897871,L"\u5a01\u5ec9",true,16411},
 {7485,361473,L"\u6e90\u8d56\u5149",true,18751},
 {833,232966,L"\u82a6\u5c4b\u9053\u6ee1",true,19842},
 {7070,795554,L"\u6f06\u9ed1\u6b66\u58eb",true,11601},
 {1391,179891,L"\u6742\u8d3a\u5b59\u4e00",true,13109},
 {3707,367005,L"\u658b\u85e4\u5229\u4e09",true,12616},
 {7793,185835,L"\u677e\u6c38\u4e45\u79c0",true,18878},
 {1806,368432,L"\u7ec7\u7530\u4fe1\u957f",true,15112},
 {2829,600212,L"\u672c\u591a\u5fe0\u80dc",true,13223},
 {4954,557003,L"\u96bc\u6d9f",true,12832},
 {1000001,62192,L"\u51a2\u539f\u535c\u4f20\uff08\u6b66\u9053\u5965\u4f20\uff09",true,19824},
 {1000002,875159,L"\u53f8\u7bad\u9662\u5174\u4ed9\uff08\u5200\uff09",true,19824},
 {1000003,491811,L"\u8db3\u5229\u4e49\u8f89\uff08\u53cc\u5200\uff09",true,19824},
 {1000004,205343,L"\u670d\u90e8\u534a\u85cf\uff08\u67aa\uff09",true,19824},
 {1000005,429974,L"\u5742\u7530\u91d1\u65f6\uff08\u65a7\uff09",true,19824},
 {1000006,458748,L"\u53f8\u7bad\u9662\u5174\u4ed9\uff08\u9501\u9570\uff09",true,19824},
 {1000007,487469,L"\u53f8\u7bad\u9662\u5174\u4ed9\uff08\u5927\u592a\u5200\uff09",true,19824},
 {1000008,387580,L"\u670d\u90e8\u534a\u85cf\uff08\u65cb\u68cd\uff09",true,19824},
 {1000009,740185,L"\u5742\u7530\u91d1\u65f6\uff08\u624b\u65a7\uff09",true,19824},
 {1000010,763241,L"\u65e0\u660e\uff08\u8599\u5200\u9570\uff09",true,19824},
 {1000011,360226,L"\u670d\u90e8\u534a\u85cf\uff08\u673a\u5173\u68cd\uff09",true,19824},
 {1000012,218777,L"\u52a0\u85e4\u6bb5\u85cf\uff08\u624b\u7532\uff09",true,19824},
 {1000013,317495,L"\u7a7a\u6d77",true,19824},
 {1000014,73402,L"\u660e\u667a\u5149\u79c0\uff08\u8bc0\u522b\u5f80\u65e5\uff09",true,19824},
 {1000015,860927,L"\u84b2\u751f\u6c0f\u4e61",true,19824},
 {1000016,304593,L"\u5927\u5cb3\u4e38\uff08\u592a\u521d\u4e4b\u9b3c\uff09",false,19824},
 {1000017,496029,L"\u5927\u5cb3\u4e38\uff08\u6620\u4e8e\u773c\u7738\uff09",false,12986},
 {1000018,391531,L"\u6d77\u5165\u9053\uff08\u4e8c\u9636\u6bb5\uff09",false,19824},
 {1000019,926343,L"\u52a0\u85e4\u6bb5\u85cf\uff08\u5fcd\u9053\u5965\u4f20\uff09",true,19824},
 {1000020,204476,L"\u670d\u90e8\u534a\u85cf\uff08\u5fcd\u672f\u5965\u4e49\uff09",true,19824},
};
inline constexpr size_t boss_count=sizeof(bosses)/sizeof(*bosses);
inline const Boss* boss(uint32_t id){for(const auto& b:bosses)if(b.id==id)return &b;return nullptr;}
inline std::vector<uint32_t> preset(int mode){std::vector<uint32_t> result;for(const auto& b:bosses)if(mode==0||(mode==1&&b.human)||(mode==2&&!b.human)||(mode==4&&b.id<1000000)||(mode==5&&b.id>=1000000))result.push_back(b.id);return result;}
struct Alias {uint32_t carrier=0,logical=0,from_character=0,to_character=0;};
struct Batch {std::array<uint32_t,3> native{};std::array<Alias,3> aliases{};bool valid=false;};
// Reuse three distinct native encounter slots. The engine retains its native floor scaling,
// placement and resource lifetime; only the character requested by those slots is remapped.
inline Batch map_batch(const std::vector<uint32_t>& selected){
 Batch out;if(selected.size()!=3)return out;
 constexpr uint32_t carriers[]={8124,1391,7070,2829,1806,479,5691,5869,7485,3707,7793,4954,833,1369};
 std::vector<uint32_t> used;for(auto id:selected){if(!boss(id))return out;if(id<1000000)used.push_back(id);}
 std::vector<uint32_t> assigned;
 for(size_t i=0;i<3;++i){auto id=selected[i];if(id<1000000&&std::find(assigned.begin(),assigned.end(),id)==assigned.end()){out.native[i]=id;assigned.push_back(id);continue;}
  uint32_t slot=0;for(auto candidate:carriers)if(std::find(used.begin(),used.end(),candidate)==used.end()){slot=candidate;break;}
  if(!slot)return Batch{};used.push_back(slot);out.native[i]=slot;out.aliases[i]={slot,id,boss(slot)->character,boss(id)->character};
 }out.valid=true;return out;
}
inline uint32_t logical_id(const std::array<Alias,3>& aliases,uint32_t native){for(const auto& a:aliases)if(a.carrier==native)return a.logical;return native;}
inline uint32_t mapped_character(const std::array<Alias,3>& aliases,uint32_t character){for(const auto& a:aliases)if(a.carrier&&a.from_character==character)return a.to_character;return character;}
}
