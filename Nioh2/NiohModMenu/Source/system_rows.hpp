#pragma once

namespace nm::system_rows {
constexpr int shared = 2;
constexpr int count = 12;
constexpr int visual(int action,bool mod){
 if(action<0||action>=count)return -1;
 return action+(action>shared||(action==shared&&!mod));
}
constexpr int action_for(int row){
 return row<0||row>count?-1:row-(row>shared);
}
constexpr unsigned char opacity(unsigned char group,unsigned char line){
 return static_cast<unsigned char>((unsigned(group)*line+127u)/255u);
}
struct Focus {
 int cursor;
 bool mod;
};
// Native navigation has already handled key repeat, disabled items and wrapping.
// Split only the two transitions across the extra entry.
constexpr Focus navigate(Focus before,int next){
 if(before.cursor==next)return {next,next==shared&&before.mod};
 if(before.cursor==shared){
  if(before.mod&&next==shared+1)return {shared,false};
  if(!before.mod&&next==shared-1)return {shared,true};
 }
 return {next,next==shared&&before.cursor==shared-1};
}
constexpr int hit(float x,float y,float cx,float cy,float pitch){
 if(!(pitch>0&&x>=cx-275&&x<=cx+275))return -1;
 const float row=(y-cy)/pitch+shared+.5f;
 return row>=0&&row<count+1?static_cast<int>(row):-1;
}
}
