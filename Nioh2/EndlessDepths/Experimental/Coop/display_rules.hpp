#pragma once
#include <cstdint>
namespace endless::coop {
struct PanelToggle {
 bool open=false,held=false,escape_held=false;
 bool update(bool foreground,bool visible,bool chord,bool escape){
  bool before=open;
  if(!foreground||!visible)open=false;
  else {if(chord&&!held)open=!open;if(escape&&!escape_held)open=false;}
  held=chord;escape_held=escape;return before!=open;
 }
};
inline unsigned active_ordinal(unsigned phase,unsigned batch,unsigned encounter,unsigned batch_kills){
 return phase==4&&batch&&encounter>=1&&encounter<=3&&encounter>batch_kills?(batch-1)*3+encounter:0;
}
}
