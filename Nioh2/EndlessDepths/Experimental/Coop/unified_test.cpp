#include <windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <thread>
#include "display_rules.hpp"
static FILE* log_file=nullptr;
#include "async_log.hpp"
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);exit(1);}}while(0)
int main(){
 using namespace endless::coop;
 PanelToggle p;
 CHECK(p.update(true,true,true,false)&&p.open);
 CHECK(!p.update(true,true,true,false)&&p.open); // Hold does not flicker.
 p.update(true,true,false,false);
 CHECK(p.update(true,true,true,false)&&!p.open);
 p.update(true,true,false,false);p.update(true,true,true,false);
 CHECK(p.update(true,true,false,true)&&!p.open);
 p.update(true,true,true,false);CHECK(p.open);
 CHECK(p.update(false,true,false,false)&&!p.open);
 CHECK(!p.update(false,true,true,false)&&!p.open);
 CHECK(!p.update(true,true,true,false)&&!p.open); // Alt-tab with chord held.
 p.update(true,true,false,false);p.update(true,true,true,false);
 CHECK(p.update(true,false,false,false)&&!p.open);
 CHECK(active_ordinal(4,1,1,0)==1);
 CHECK(active_ordinal(4,3,2,1)==8);
 CHECK(active_ordinal(4,1,3,3)==0); // No next boss during spawn delay.
 CHECK(active_ordinal(5,4,2,1)==0); // Retry.
 CHECK(active_ordinal(4,0,1,0)==0);
 log_file=tmpfile();CHECK(log_file);
 for(unsigned i=0;i<600;++i)runtime_log_line("row\n");
 CHECK(runtime_log_size==512&&runtime_log_dropped==88);
 runtime_log_flush();CHECK(runtime_log_size==0&&runtime_log_dropped==0);
 rewind(log_file);char line[1024];unsigned rows=0,dropped=0;
 while(fgets(line,sizeof line,log_file)){if(!strcmp(line,"row\n"))++rows;else sscanf(line,"{\"event\":\"diagnostics_dropped\",\"count\":%u}",&dropped);}
 CHECK(rows==512&&dropped==88);fclose(log_file);
 log_file=tmpfile();CHECK(log_file);std::atomic<unsigned> done{0};
 auto producer=[&](){for(int i=0;i<10000;++i)runtime_log_line("row\n");++done;};
 std::thread a(producer),b(producer);
 while(done<2){runtime_log_flush();std::this_thread::yield();}
 a.join();b.join();runtime_log_flush();rewind(log_file);rows=dropped=0;
 while(fgets(line,sizeof line,log_file)){unsigned n=0;if(!strcmp(line,"row\n"))++rows;else{CHECK(sscanf(line,"{\"event\":\"diagnostics_dropped\",\"count\":%u}",&n)==1);dropped+=n;}}
 CHECK(rows+dropped==20000);CHECK(runtime_log_size==0);fclose(log_file);log_file=nullptr;
 printf("{\"checks\":%u,\"status\":\"passed\",\"queue_messages\":20000}\n",checks);
}
