#pragma once
#include <cstdint>
namespace endless {
struct RunRecord {
 static constexpr uint32_t limit=1000000000;
 uint32_t current=0,best=0,previous=0;
 bool attempted=false,dead=false;
 void start(){if(!dead)attempted=true;}
 bool kill(){if(dead)return false;attempted=true;if(current<limit)++current;if(current>best)best=current;return true;}
 bool finish(){if(!attempted)return false;previous=current;current=0;attempted=false;return true;}
 bool death(){if(dead)return false;bool changed=finish();dead=true;return changed;}
 void revive(){dead=false;}
};
}
