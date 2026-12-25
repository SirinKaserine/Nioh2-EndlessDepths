#include "native_retry.hpp"
#include <cstdio>
#include <cstdlib>
using namespace endless::coop;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
int main(){
 NativeRetryGate retry;
 CHECK(!retry.allow_native_branch());CHECK(!retry.select_retry(true,true));
 retry.request(2);CHECK(retry.pending());
 CHECK(!retry.select_retry(false,true)); // Gauge zero / committed alone does not skip native failure delay.
 CHECK(!retry.select_retry(true,false));CHECK(retry.select_retry(true,true));
 CHECK(!retry.preparation(true,false,true,true,-1)); // No fake acknowledgement before real native retry.
 retry.native_reset();CHECK(!retry.select_retry(true,true));CHECK(!retry.allow_native_branch());
 retry.request(2);CHECK(retry.reset_seen); // Duplicate request cannot execute native reset twice.
 CHECK(!retry.preparation(false,false,true,true,-1));
 CHECK(!retry.preparation(true,true,true,true,-1));
 CHECK(!retry.preparation(true,false,false,true,-1));
 CHECK(!retry.preparation(true,false,true,false,-1));
 CHECK(!retry.preparation(true,false,true,true,0));
 CHECK(retry.preparation(true,false,true,true,-1));
 CHECK(!retry.acknowledge(true,false));CHECK(!retry.acknowledge(false,true));
 CHECK(retry.acknowledge(true,true));CHECK(!retry.pending());
 retry.request(3);CHECK(!retry.reset_seen&&retry.pending());
 std::printf("{\"checks\":%u,\"status\":\"passed\",\"native_reset_required\":true}\n",checks);
}
