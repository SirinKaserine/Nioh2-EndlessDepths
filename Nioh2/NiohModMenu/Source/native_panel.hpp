#pragma once
struct Caption{Box box;std::wstring text;float scale;bool tip=false;};
struct NativeManager{
 std::array<uintptr_t,7> matte{};std::array<uintptr_t,8> labels{};std::array<uintptr_t,2> headings{};
 std::array<Caption,58> previous{};size_t used=0;bool ready=false;
} inline panel;
inline uintptr_t ui_asset(int resource,float layer){
 auto l=native<uintptr_t(*)(float,int,int)>(0x10e1d10)(layer,resource,mem<int>(root_layout+0x5c));
 layout_visible(l,false);return l;
}
inline void place(uintptr_t l,int id,float x,float y){locate(l,id,{x,y,0,1});}
inline void widget_scale(uintptr_t l,int id,float x,float y){const float v[2]={x,y};native<bool(*)(uintptr_t,int,const float*)>(0x10f1fa0)(l,id,v);}
inline void text_box(uintptr_t l,int id,short w,short h){const short v[2]={w,h};native<bool(*)(uintptr_t,int,const short*)>(0x10f2050)(l,id,v);}
inline void prepare_caption(uintptr_t layout,int id,bool heading=false){
 // Equipment fields normally scroll their text after a delay. This page wraps
 // its own lines. Remove the optional marquee from our template instance.
 auto node=node_for(layout,id);if(!node)return;
 auto marquee=method<uintptr_t(*)(uintptr_t)>(node,0x118)(node);
 if(marquee&&method<bool(*)(uintptr_t)>(marquee,0x10)(marquee))
  method<void(*)(uintptr_t)>(marquee,0x08)(marquee);
 if(heading){
  auto style=method<uintptr_t(*)(uintptr_t,int)>(node,0x80)(node,0);
  if(style){auto glyph_scale=reinterpret_cast<float*>(style+0x10);glyph_scale[0]=glyph_scale[1]=1.20f;}
 }
}
inline void destroy_panel(){
 for(auto& l:panel.headings)if(l){layout_visible(l,false);native<void(*)(uintptr_t)>(0x10e20d0)(l);}
 for(auto& l:panel.labels)if(l){layout_visible(l,false);native<void(*)(uintptr_t)>(0x10e20d0)(l);}
 for(auto& l:panel.matte)if(l){layout_visible(l,false);native<void(*)(uintptr_t)>(0x10e20d0)(l);}
 panel={};publish_marks({});
}
inline bool allocate_panel(){
 for(size_t i=0;i<panel.matte.size();++i)if(!(panel.matte[i]=ui_asset(0x7fcaa,i==4?.558f:.550f)))return false;
 for(size_t i=0;i<panel.labels.size();++i)if(!(panel.labels[i]=ui_asset(0x71efe,i==7?.559f:.554f)))return false;
 for(auto& l:panel.headings)if(!(l=ui_asset(0x71efe,.554f)))return false;
 return true;
}
inline bool prepare_panel(){
 if(panel.ready)return true;
 for(auto l:panel.matte)if(!node_for(l,0))return false;
 for(auto l:panel.labels)if(!node_for(l,53))return false;
 for(auto l:panel.headings)if(!node_for(l,57))return false;
 for(auto l:panel.labels){
  native<void(*)(uintptr_t,int)>(0x10f0d00)(l,0);
  for(int id=0;id<=123;++id)show(l,id,id==0||id==1||id==31);
  place(l,0,0,0);widget_scale(l,0,1.20f,1.20f);place(l,1,0,0);place(l,31,0,0);
  for(int id:{32,33,37,41,45,49,53}){
   prepare_caption(l,id);native<bool(*)(uintptr_t,int,uint8_t)>(0x10f25a0)(l,id,0x01);
  }
  layout_visible(l,true);
 }
 for(auto l:panel.headings){
  native<void(*)(uintptr_t,int)>(0x10f0d00)(l,0);
  for(int id=0;id<=123;++id)show(l,id,id==0||id==1||id==31);
  place(l,0,0,0);place(l,1,0,0);place(l,31,0,0);prepare_caption(l,57,true);layout_visible(l,true);
 }
 panel.ready=true;return true;
}
inline void matte(int slot,Box b,uint8_t opacity){
 auto l=panel.matte[slot];layout_visible(l,b.w>0);if(!b.w)return;
 auto node=node_for(l,0);*reinterpret_cast<uint8_t*>(node+0x186)=opacity;*reinterpret_cast<uint8_t*>(node+0x113)=opacity;
 place(l,0,b.x+b.w/2-960,540-b.y-b.h/2);widget_scale(l,0,b.w/1920.f,b.h/1080.f);
}
inline void caption(size_t i,const Caption& v){
 bool heading=i>=56;uintptr_t l;int node;
 if(heading){l=panel.headings[i-56];node=57;}
 else{constexpr int slots[]={32,33,37,41,45,49,53};l=panel.labels[i/7];node=slots[i%7];}
 auto& old=panel.previous[i];bool hidden=old.text.empty();
 if(v.text.empty()){if(!hidden)show(l,node,false);old=v;return;}
 auto a=v.box;bool moved=hidden||old.box.x!=a.x||old.box.y!=a.y||old.box.w!=a.w||old.box.h!=a.h||old.scale!=v.scale;
 if(moved){
  float scale=heading?1.f:v.scale,parent_scale=heading?1.f:1.20f;
  place(l,node,(a.x-960)/parent_scale,(540-a.y-a.h/2)/parent_scale);widget_scale(l,node,scale,scale);
  text_box(l,node,short(a.w/scale/parent_scale),short(a.h/scale/parent_scale));
 }
 if(hidden||old.text!=v.text)label(l,node,v.text);
 if(hidden)show(l,node,true);old=v;
}
inline void paint_manager(){
 if(!panel.ready)return;auto& s=manager;detail_layout();s.hits.clear();Marks marks;std::vector<Caption> labels,tips;
 auto txt=[&](float x,float y,float w,float h,std::wstring value,float size=1.f){labels.push_back({{x,y,w,h},std::move(value),size});};
 auto mark=[&](Ink i,Box b){marks.push_back({i,b});};
 auto hit=[&](Act a,int n,Box b,std::wstring tip=L""){s.hits.push_back({a,n,b,std::move(tip)});};
 constexpr Box left{54,126,616,804},right{690,126,1176,804},title{54,36,445,75},foot{55,957,1810,79};
 matte(0,left,242);matte(1,right,244);matte(5,left,192);matte(6,right,194);matte(2,title,183);matte(3,foot,196);
 mark(Ink::Frame,left);mark(Ink::Frame,right);mark(Ink::Accent,{71,52,6,47});
 txt(99,39,390,65,L"模组管理",1.58f);
 Box search{77,157,570,61};mark(s.search?Ink::Selected:Ink::Row,search);hit(Act::Search,0,search);
 txt(94,164,538,45,s.query.empty()&&!s.search?L"搜索模组名称或简介":clipped(s.query,27)+(s.search?L"│":L""),.95f);
 for(int i=0;i<5;++i){Box b{76.f+i*114,235,112,54};hit(Act::Filter,i,b);txt(b.x+19,b.y,91,47,group_titles[i],.94f);
  if(s.filter==i)mark(Ink::Accent,{b.x,b.y+b.h-3,b.w,3});}
 mark(Ink::Rule,{76,290,570,1});txt(83,302,285,41,L"已安装　"+std::to_wstring(s.result.size()),.91f);txt(475,302,168,41,L"启用优先",.84f);
 for(int j=0;j<nav_rows&&s.left+j<int(s.result.size());++j){
  int idx=s.result[s.left+j];auto& m=mods[idx];Box b{75,356.f+j*76,572,70};
  mark(idx==s.selection?Ink::Selected:Ink::Rule,idx==s.selection?b:Box{b.x,b.y+b.h,b.w,1});
  hit(Act::Nav,idx,b);txt(b.x+17,b.y+8,382,52,clipped(m.name,16.5f),.99f);
  auto r=rank(m);txt(490,b.y+12,148,43,r==0?L"● 已启用":r==1?L"○ 未启用":L"已识别",.80f);
 }
 if(s.result.empty())txt(92,374,530,55,L"没有匹配的 Mod",1.f);
 auto bar=[&](float x,float y,float h,float position,float length,float view){
  if(length<=view)return;float thumb=std::max(25.f,h*view/length);
  mark(Ink::Rule,{x,y,2,h});mark(Ink::Bar,{x,y+(h-thumb)*position/(length-view),3,thumb});};
 bar(655,357,527,float(s.left),float(s.result.size()),float(nav_rows));
 auto row=[&](Act a,int index,Box b,const std::wstring& name,const Option* o,bool focus){
  mark(focus&&s.right?Ink::Selected:Ink::Row,b);
  std::wstring tip=o?help_for(mods[s.selection],*o):L"在庵堂 → 整理仪容 → 复制样貌中切换，或按原 Mod 提供的方式管理。";
  hit(a,index,b,tip);txt(b.x+17,b.y+8,b.w-324,b.h-14,clipped(name,30),1.f);
  if(!o){txt(b.x+b.w-267,b.y+7,262,b.h-12,L"由原 Mod 管理",.8f);return;}
  bool toggle=o->values.size()==2&&(o->key=="Enabled"||(o->values[0]==L"关"&&o->values[1]==L"开"));
  if(toggle){
   txt(b.x+b.w-217,b.y+8,82,b.h-14,o->value?L"开":L"关",.92f);
   marks.push_back({Ink::Switch,{b.x+b.w-122,b.y+(b.h-36)/2,98,36},o->value!=0,s.pulse_mod==mods[s.selection].id&&s.pulse_key==o->key?s.pulse:0});
  }else{
   auto value=o->action==FileAction::Preset?L"选择方案":o->display();
   txt(b.x+b.w-267,b.y+8,255,b.h-14,o->action==FileAction::Info?value:L"〈 "+clipped(value,8)+L" 〉",.9f);
  }
 };
 if(s.selection>=0){
  auto& m=mods[s.selection];int e=master(m);txt(730,143,870,62,clipped(m.name,26),1.48f);
  txt(1635,158,205,42,detail_category(m.category),.82f);mark(Ink::Rule,{730,212,1091,1});
  row(Act::Master,e,{729,230,1094,69},L"启用此 Mod",e<0?nullptr:&m.options[e],s.detail_focus==0);
  auto visible=[&](float local,float h){float y=detail_y+local-s.scroll;return y>=detail_y-1&&y+h<=detail_bottom+1;};
  auto content=[&](float local,float h,std::wstring value,float size){if(visible(local,h))txt(743,detail_y+local-s.scroll,1050,h,std::move(value),size);};
  if(s.picker<0){
   content(8,42,L"模组简介",1.11f);auto lines=wrap_text(m.description,39.f);
   int count=s.expanded?int(lines.size()):std::min(2,int(lines.size()));
   for(int i=0;i<count;++i)content(52+i*line_height,line_height,lines[i]+(i==1&&!s.expanded&&int(lines.size())>2?L"…":L""),.91f);
   float start=52+count*line_height+(lines.size()>2?51:0);content(start+8,43,L"模组设置",1.1f);
   if(m.options.size()==size_t(e>=0?1:0))content(start+65,45,L"此 Mod 没有其他设置。",.89f);
  }
  for(int j=0;j<int(s.details.size());++j){auto& d=s.details[j];if(!visible(d.y,d.height))continue;
   Box b{729,detail_y+d.y-s.scroll,1094,d.height};bool focus=s.detail_focus==j+1&&s.right;
   if(d.action==Act::Option){auto& o=m.options[d.index];row(d.action,d.index,b,o.title,&o,focus);}
   else{std::wstring t=d.action==Act::Back?L"‹ 返回 Mod 设置":d.action==Act::Expand?(s.expanded?L"收起全文":L"展开全文"):m.options[s.picker].values[d.index];
    if(d.action==Act::Choice&&m.options[s.picker].value==d.index)t=L"◆　"+t;
    hit(d.action,d.index,b);mark(focus?Ink::Selected:Ink::Row,b);txt(b.x+18,b.y+4,b.w-35,b.h-8,clipped(t,46),.93f);}
  }
  bar(1845,detail_y,detail_bottom-detail_y,s.scroll,s.total,detail_bottom-detail_y);
 }else txt(742,157,1050,65,L"尝试其他搜索词或分类",1.22f);
 auto now=GetTickCount64();int candidate=-1;for(int j=0;j<int(s.hits.size());++j)if(s.hits[j].box.hit(s.mouse_x,s.mouse_y)){candidate=j;break;}
 if(candidate!=s.hover){s.hover=candidate;s.hover_since=now;}
 const Control* tip=nullptr;
 if(s.mouse_mode&&candidate>=0){auto& c=s.hits[candidate];if(c.action==Act::Option||c.action==Act::Master){mark(Ink::Hover,c.box);if(now-s.hover_since>=190)tip=&c;}}
 if(!s.mouse_mode&&s.right&&s.selection>=0&&s.detail_focus>0){
  auto& d=s.details[s.detail_focus-1];for(auto& h:s.hits)if(h.action==d.action&&h.n==d.index&&!h.tip.empty())tip=&h;
 }
 if(tip&&!tip->tip.empty()){
  auto lines=wrap_text(tip->tip,25.f);if(lines.size()>5){lines.resize(5);lines.back()+=L"…";}
  float height=29+34*lines.size();auto a=tip->box;
  Box b{a.x+a.w-650,a.y+a.h+7,650,height};if(b.y+b.h>930)b.y=a.y-b.h-7;
  matte(4,b,249);mark(Ink::Tooltip,b);
  for(size_t i=0;i<lines.size();++i)tips.push_back({{b.x+18,b.y+11+i*34,b.w-35,35},lines[i],.87f,true});
 }else matte(4,{},0);
 mark(Ink::Rule,{56,958,1808,1});
 if(!s.status.empty()&&now<s.status_end)txt(72,962,644,67,clipped(s.status,30),.81f);
 txt(1078,960,765,37,L"键鼠　Ctrl+F 搜索　1–5 分类　Tab 切栏　E 确定　R 刷新　Esc 返回",.79f);
 txt(1078,996,765,36,L"手柄　LB / RB 分类　方向键选择或调整　A 确定　Y 刷新　B 返回",.79f);
 Caption titles[2]{};int title_count=0;
 for(auto& entry:labels)if(entry.scale>1.25f&&title_count<2){titles[title_count++]=entry;entry={};}
 for(size_t i=0;i<49;++i)caption(i,i<labels.size()?labels[i]:Caption{});
 caption(56,titles[0]);caption(57,titles[1]);
 for(size_t i=49;i<56;++i)caption(i,i-49<tips.size()?tips[i-49]:Caption{});
 publish_marks(std::move(marks));s.dirty=false;
}
