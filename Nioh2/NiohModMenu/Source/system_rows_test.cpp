#include "system_rows.hpp"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>

using namespace nm::system_rows;
static void traverse(int length,int direction){
 Focus f{0,false};
 for(int step=1;step<=length+1;++step){
  const int stock=(f.cursor+length+direction)%length;
  f=navigate(f,stock);
  const int expected=(length+1+direction*step)%(length+1);
  assert(f.mod==(expected==shared));
  assert(f.cursor==expected-(expected>shared));
  const auto idle=navigate(f,f.cursor);
  assert(idle.cursor==f.cursor&&idle.mod==f.mod);
 }
}
int main(){
 for(int length=11;length<=12;++length){
  traverse(length,1);traverse(length,-1);
 }
 assert(hit(430,271,430,299,56)==2);
 assert(hit(430,327,430,299,56)==3);
 assert(hit(430,383,430,299,56)==4);
 assert(hit(430,270,430,299,56)==1);
 assert(hit(430,158,430,299,56)==-1);
 assert(hit(430,887,430,299,56)==-1);
 assert(hit(430,299,430,299,0)==-1);
 for(int row=0;row<=count;++row){
  int action=row-(row>shared);
  assert(action_for(row)==action);
  assert(visual(action,row==shared)==row);
  for(int y=-28;y<28;++y)
   assert(hit(430,187+56*row+y,430,299,56)==row);
 }
 for(int n=0;n<=255;++n){
  assert(opacity(n,255)==n&&opacity(255,n)==n);
  assert(opacity(n,0)==0&&opacity(0,n)==0);
 }
 assert(opacity(128,128)==64);
 assert(action_for(-1)==-1&&action_for(count+1)==-1);
 assert(hit(155,299,430,299,56)==2&&hit(705,299,430,299,56)==2);
 assert(visual(7,false)!=9&&visual(9,false)!=9);
 assert(visual(-1,false)==-1&&visual(count,false)==-1);
 assert(hit(100,299,430,299,56)==-1);
 assert(hit(900,355,430,299,56)==-1);
 std::puts("PASS system row movement, wrap, disabled slot, mouse boundaries and both native fades");
}
