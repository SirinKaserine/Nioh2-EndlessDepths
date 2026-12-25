#pragma once
namespace endless {
enum class SessionMode { Native=0, Infinite=1, Expedition=2 };
inline bool native_floor_valid(SessionMode mode,int floor){
 return mode==SessionMode::Infinite?floor==134:mode==SessionMode::Expedition&&floor>=134&&floor<=138;
}
inline int display_floor(SessionMode mode,int floor){return mode==SessionMode::Expedition?floor-103:0;}
inline SessionMode selected_mode(int synthetic_floor){
 return synthetic_floor==139?SessionMode::Expedition:synthetic_floor==144?SessionMode::Infinite:SessionMode::Native;
}
}
