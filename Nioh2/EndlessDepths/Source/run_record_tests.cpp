#include "run_record_rules.hpp"
#include <cassert>
#include <cstdio>
int main(){
 endless::RunRecord r;
 for(int i=0;i<7;++i)assert(r.kill());
 assert(r.current==7&&r.best==7&&r.previous==0);
 assert(r.death());assert(r.current==0&&r.previous==7&&r.best==7);
 for(int i=0;i<120;++i){assert(!r.death());assert(!r.kill());}
 assert(r.previous==7&&r.current==0);
 r.revive();assert(r.previous==7);r.start();assert(r.death());
 assert(r.previous==0&&r.best==7);
 r.revive();r.kill();r.kill();assert(r.finish());assert(!r.finish());
 assert(r.previous==2&&r.best==7&&r.current==0);
 endless::RunRecord different_save;different_save.kill();different_save.death();
 assert(different_save.best==1&&r.best==7);
 r.current=r.limit;r.best=r.limit;r.revive();r.kill();assert(r.current==r.limit&&r.best==r.limit);
 puts("run record lifecycle tests passed");
}
