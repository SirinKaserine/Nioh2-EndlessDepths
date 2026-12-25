"""Compile the verified native identities and requested extra combat variants."""
import json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
native=json.loads((root/'Research/boss-catalog.json').read_text(encoding='utf-8'))
humans={5691,1369,8124,5869,479,7485,833,7070,1391,3707,7793,1806,2829,4954}
bosses=[dict(id=b['id'],character=b['character'],name=b['name'],human=b['id'] in humans,placement=b['placement']) for b in native]
for b in bosses:
 if b['id']==1972:b['name']='藤吉郎（妖怪）'
 if b['id']==5869:b['name']='藤吉郎（人形）'
 if b['id']==85:b['name']='大岳丸（本篇）'
extras=[
 (62192,'冢原卜传（武道奥传）',True),
 (875159,'司箭院兴仙（刀）',True),
 (491811,'足利义辉（双刀）',True),
 (205343,'服部半藏（枪）',True),
 (429974,'坂田金时（斧）',True),
 (458748,'司箭院兴仙（锁镰）',True),
 (487469,'司箭院兴仙（大太刀）',True),
 (387580,'服部半藏（旋棍）',True),
 (740185,'坂田金时（手斧）',True),
 (763241,'无明（薙刀镰）',True),
 (360226,'服部半藏（机关棍）',True),
 (218777,'加藤段藏（手甲）',True),
 (317495,'空海',True),
 (73402,'明智光秀（诀别往日）',True),
 (860927,'蒲生氏乡',True),
 (304593,'大岳丸（太初之鬼）',False),
 (496029,'大岳丸（映于眼眸）',False),
 (391531,'海入道（二阶段）',False),
 (926343,'加藤段藏（忍道奥传）',True),
 (204476,'服部半藏（忍术奥义）',True),
]
bosses += [dict(id=1000001+i,character=c,name=n,human=h,placement=19824) for i,(c,n,h) in enumerate(extras)]
next(b for b in bosses if b['id']==1000017)['placement']=12986
assert len(bosses)==61 and len({b['id'] for b in bosses})==61
(root/'Research/expanded-boss-catalog.json').write_text(json.dumps(bosses,ensure_ascii=False,indent=2),encoding='utf-8')
lines=['// Native identities from the local character table; extra variants remain under combat validation.',
 '#pragma once','#include <array>','#include <vector>','#include <algorithm>','#include <cstdint>',
 'namespace endless {','struct Boss {uint32_t id,character;const wchar_t* name;bool human;uint32_t placement;};','inline constexpr Boss bosses[]={']
for b in bosses:
 lines.append(' {%u,%u,L%s,%s,%u},'%(b['id'],b['character'],json.dumps(b['name'],ensure_ascii=True),'true' if b['human'] else 'false',b['placement']))
lines += ['};','inline constexpr size_t boss_count=sizeof(bosses)/sizeof(*bosses);',
 'inline const Boss* boss(uint32_t id){for(const auto& b:bosses)if(b.id==id)return &b;return nullptr;}',
 'inline std::vector<uint32_t> preset(int mode){std::vector<uint32_t> result;for(const auto& b:bosses)if(mode==0||(mode==1&&b.human)||(mode==2&&!b.human)||(mode==4&&b.id<1000000)||(mode==5&&b.id>=1000000))result.push_back(b.id);return result;}',
 'struct Alias {uint32_t carrier=0,logical=0,from_character=0,to_character=0;};',
 'struct Batch {std::array<uint32_t,3> native{};std::array<Alias,3> aliases{};bool valid=false;};',
 '// Reuse three distinct native encounter slots. The engine retains its native floor scaling,',
 '// placement and resource lifetime; only the character requested by those slots is remapped.',
 'inline Batch map_batch(const std::vector<uint32_t>& selected){',
 ' Batch out;if(selected.size()!=3)return out;',
 ' constexpr uint32_t carriers[]={8124,1391,7070,2829,1806,479,5691,5869,7485,3707,7793,4954,833,1369};',
 ' std::vector<uint32_t> used;for(auto id:selected){if(!boss(id))return out;if(id<1000000)used.push_back(id);}',
 ' std::vector<uint32_t> assigned;',
 ' for(size_t i=0;i<3;++i){auto id=selected[i];if(id<1000000&&std::find(assigned.begin(),assigned.end(),id)==assigned.end()){out.native[i]=id;assigned.push_back(id);continue;}',
 '  uint32_t slot=0;for(auto candidate:carriers)if(std::find(used.begin(),used.end(),candidate)==used.end()){slot=candidate;break;}',
 '  if(!slot)return Batch{};used.push_back(slot);out.native[i]=slot;out.aliases[i]={slot,id,boss(slot)->character,boss(id)->character};',
 ' }out.valid=true;return out;',
 '}',
 'inline uint32_t logical_id(const std::array<Alias,3>& aliases,uint32_t native){for(const auto& a:aliases)if(a.carrier==native)return a.logical;return native;}',
 'inline uint32_t mapped_character(const std::array<Alias,3>& aliases,uint32_t character){for(const auto& a:aliases)if(a.carrier&&a.from_character==character)return a.to_character;return character;}',
 '}']
(root/'Source/boss_catalog.hpp').write_text('\n'.join(lines)+'\n',encoding='utf-8')
print(json.dumps({'total':len(bosses),'human':sum(b['human'] for b in bosses),'yokai':sum(not b['human'] for b in bosses)}))
