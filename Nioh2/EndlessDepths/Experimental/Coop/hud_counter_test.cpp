#include "../../Source/hud_counter_rules.hpp"
#include "../../Source/run_record_rules.hpp"
#include "display_rules.hpp"
#include <cstdio>
#include <cstdlib>
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
int main(){
 using namespace endless;
 VisitCounter visit;RunRecord life;
 visit.add();CHECK(visit.total==0);visit.set_inside(true);
 CHECK(solo_boss_ordinal(life.current,true,true)==1);
 for(int i=0;i<7;++i){life.kill();visit.add();}
 CHECK(solo_boss_ordinal(life.current,true,true)==8&&visit.total==7);
 CHECK(solo_boss_ordinal(life.current,true,false)==0);
 CHECK(life.death());CHECK(solo_boss_ordinal(life.current,false,true)==0&&visit.total==7);
 CHECK(!life.death());CHECK(visit.total==7);
 life.revive();CHECK(solo_boss_ordinal(life.current,true,true)==1);
 life.kill();visit.add();CHECK(life.current==1&&visit.total==8);
 visit.set_inside(true);CHECK(visit.total==8); // Scene/batch reload is not a new visit.
 visit.set_inside(false);CHECK(visit.total==0);
 visit.set_inside(true);CHECK(visit.total==0);
 CHECK(visit.confirm(1,1));CHECK(visit.total==1);
 CHECK(!visit.confirm(1,1)&&!visit.confirm(0,1));CHECK(visit.total==1);
 CHECK(visit.confirm(1,3));CHECK(visit.total==3);
 CHECK(!visit.confirm(1,2));CHECK(visit.total==3);
 // A retry changes the round and clears its kills, but not the visit total.
 CHECK(!visit.confirm(2,0));CHECK(visit.total==3);
 CHECK(visit.confirm(2,1));CHECK(visit.total==4);
 CHECK(!visit.confirm(1,4));CHECK(visit.total==4);
 CHECK(coop::active_ordinal(4,1,1,0)==1);
 CHECK(coop::active_ordinal(4,3,2,1)==8);
 CHECK(coop::active_ordinal(4,3,2,2)==0);
 visit.set_inside(false);CHECK(!visit.confirm(2,2)&&visit.total==0);
 visit.set_inside(true);visit.add(VisitCounter::limit);visit.add();CHECK(visit.total==VisitCounter::limit);
 CHECK(solo_boss_ordinal(VisitCounter::limit,true,true)==VisitCounter::limit);
 std::printf("{\"checks\":%u,\"status\":\"passed\",\"scope\":\"life and visit counters\"}\n",checks);
}
