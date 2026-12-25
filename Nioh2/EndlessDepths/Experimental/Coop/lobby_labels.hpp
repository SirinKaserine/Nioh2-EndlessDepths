// UI strings only. Native room/save/network floor stays 134 (Depths 26).
// Evidence: e4b0a0 controls mission labels; dfeb2a..dfebc8 opens the depth
// selector, c9af30 formats it into layout control 0x14. No synthetic floor
// is ever sent to an unmodified client or written to the save.
static uintptr_t coop_label_menu=0,coop_floor_popup=0;
static bool coop_infinite_label(){
 return !stop_requested&&coop_online()&&coop_public_ready&&!coop_public_halted&&
  get<int>(base+0x224b304)==134&&reinterpret_cast<bool(*)()>(base+0xa2e210)();
}
using CoopLayoutText=uintptr_t(*)(uintptr_t,int,const wchar_t*,int);
static CoopLayoutText coop_original_layout_text=nullptr;
static uintptr_t coop_layout_text(uintptr_t layout,int control,const wchar_t* text,int length){
 ++calls;
 if(control==0x14&&coop_floor_popup&&layout==get<uintptr_t>(coop_floor_popup+0x80)&&
    get<int>(coop_floor_popup+0x78)!=0&&length==3&&text&&text[0]==L'2'&&text[1]==L'6'&&text[2]==0&&coop_infinite_label()){
  text=L"\x221e";length=2;
 }
 auto result=coop_original_layout_text(layout,control,text,length);--calls;return result;
}
using CoopNumberOpen=void(*)(uintptr_t,int,int,uintptr_t,bool,bool);
static CoopNumberOpen coop_original_number_open=nullptr;
static void coop_number_open(uintptr_t parent,int minimum,int maximum,uintptr_t result,bool option,bool depths){
 ++calls;coop_floor_popup=0;
 if(depths&&minimum==1&&maximum<=26&&get<uintptr_t>(parent)==base+0x16afcd0)
  coop_floor_popup=get<uintptr_t>(get<uintptr_t>(base+0x1e66400)+0x610);
 coop_original_number_open(parent,minimum,maximum,result,option,depths);--calls;
}
using CoopMissionLabels=void(*)(uintptr_t,int);
static CoopMissionLabels coop_original_mission_labels=nullptr;
static void coop_paint_labels(uintptr_t menu){
 if(!coop_infinite_label()||get<uintptr_t>(menu)!=base+0x16afcd0)return;
 auto detail=get<uintptr_t>(menu+0xc0),mission=get<uintptr_t>(menu+0xb8);
 if(detail)coop_original_layout_text(detail,3,L"\x221e",2);
 constexpr wchar_t title[]=L"奈落狱 深处 无限";
 if(mission)coop_original_layout_text(mission,0x130,title,int(sizeof(title)/sizeof(wchar_t)));
}
static void coop_mission_labels(uintptr_t menu,int mission){
 ++calls;coop_original_mission_labels(menu,mission);coop_label_menu=menu;coop_paint_labels(menu);--calls;
}
static void coop_labels_tick(uintptr_t menu){
 if(get<uintptr_t>(menu)!=base+0x16afcd0||!get<int>(menu+0x78)||!get<uintptr_t>(menu+0xb8)||!get<uintptr_t>(menu+0xc0))return;
 static uintptr_t previous_menu=0;static bool previous=false;
 bool enabled=coop_infinite_label();
 if(menu!=previous_menu||previous!=enabled){
  previous_menu=menu;previous=enabled;
  // Refresh once when handshake completes/leaves, not every rendered frame.
  coop_mission_labels(menu,get<int>(base+0x224b2f8));
  if(coop_floor_popup&&get<int>(coop_floor_popup+0x78)!=0&&get<int>(coop_floor_popup+0x90)+get<int>(coop_floor_popup+0x94)==26){
   auto layout=get<uintptr_t>(coop_floor_popup+0x80);
   if(layout)coop_original_layout_text(layout,0x14,enabled?L"\x221e":L"26",enabled?2:3);
  }
 }
}
