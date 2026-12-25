#include "../Source/known_hook_chain.hpp"
#include <cassert>
#include <cstdio>
int main(){
 unsigned char memory[256]{};const uintptr_t start=0x100000;
 const unsigned char original[]={0x44,0x8b,0xc2,0x8b,0x91,0x98,0x0e,0,0,0xe9,2,0,0,0};
 memcpy(memory+100,original,sizeof original);memory[100]=0xe9;
 int32_t back=-85;memcpy(memory+101,&back,4);
 const unsigned char relay[]={0xff,0x25,0,0,0,0};memcpy(memory+20,relay,6);
 uintptr_t target=0x123456789;memcpy(memory+26,&target,8);
 auto read=[&](uintptr_t p,void* out,size_t n){if(p<start||p-start>sizeof memory||n>sizeof memory-(p-start))return false;memcpy(out,memory+(p-start),n);return true;};
 auto resolve=[&](){return endless::known_hook_destination(start+100,original,sizeof original,read);};
 assert(resolve()==target);
 memory[105]^=1;assert(resolve()==0);memory[105]^=1;
 memory[22]=1;assert(resolve()==0);memory[22]=0;
 memory[100]=0x90;assert(resolve()==0);memory[100]=0xe9;
 int32_t outside=4096;memcpy(memory+101,&outside,4);assert(resolve()==0);
 puts("known hook chain: validated relay, negative displacement, changed tail, wrong relay, unknown opcode and unreadable target passed");
}
