#pragma once
namespace nm {
// Text comes from the native page. Submit only the borders, indicators and
// switch movement to the existing game swapchain.
inline void draw_manager_ink(ImDrawList* draw,float width,float height,ULONGLONG now){
 auto marks=std::atomic_load(&page_marks);if(!marks)return;
 float k=std::min(width/1920.f,height/1080.f),dx=(width-1920*k)/2,dy=(height-1080*k)/2;
 auto xy=[&](float x,float y){return ImVec2(dx+k*x,dy+k*y);};
 const ImU32 gold=IM_COL32(217,183,117,242),line=IM_COL32(167,167,162,123);
 auto paint_mark=[&](const Mark& m){auto a=m.box;ImVec2 lo=xy(a.x,a.y),hi=xy(a.x+a.w,a.y+a.h);
  switch(m.kind){
   case Ink::Frame:draw->AddRectFilled(lo,hi,IM_COL32(108,131,158,38),8*k);draw->AddRect(lo,hi,IM_COL32(155,161,169,135),8*k,0,1.3f*k);break;
   case Ink::Tooltip:draw->AddRect(lo,hi,IM_COL32(223,207,178,240),6*k,0,1.6f*k);break;
   case Ink::Row:draw->AddRectFilled(lo,hi,IM_COL32(135,151,168,19),5*k);draw->AddRect(lo,hi,IM_COL32(137,144,150,144),5*k,0,k);break;
   case Ink::Button:draw->AddRect(lo,hi,line,4*k,0,1.5f*k);break;
   case Ink::Selected:case Ink::Hover:
    draw->AddRectFilled(lo,hi,m.kind==Ink::Hover?IM_COL32(223,192,136,30):IM_COL32(183,200,213,27),4*k);
    draw->AddRect(lo,hi,gold,4*k,0,1.5f*k);
    if(m.kind==Ink::Selected)draw->AddRectFilled(lo,xy(a.x+4,a.y+a.h),gold);
    break;
   case Ink::Rule:case Ink::Accent:case Ink::Bar:
    draw->AddRectFilled(lo,hi,m.kind==Ink::Rule?line:gold);break;
   case Ink::Switch:{
    float t=m.pulse?std::clamp(float(now-m.pulse)/175.f,0.f,1.f):1.f;
    t=t*t*(3.f-2.f*t);if(!m.on)t=1.f-t;
    auto mix=[&](int a,int b){return int(a+(b-a)*t);};
    auto color=IM_COL32(mix(69,172),mix(75,139),mix(81,77),249);
    draw->AddRectFilled(lo,hi,color,a.h*.5f*k);draw->AddRect(lo,hi,IM_COL32(225,218,200,197),a.h*.5f*k,0,1.5f*k);
    float r=a.h*.5f-4,cx=a.x+4+r+(a.w-8-r*2)*t;
    draw->AddCircleFilled(xy(cx+1,a.y+a.h*.5f+1.5f),(r+1)*k,IM_COL32(36,35,31,142));
    draw->AddCircleFilled(xy(cx,a.y+a.h*.5f),r*k,IM_COL32(mix(190,255),mix(193,241),mix(193,210),255));break;
   }
  }
 };
 const Box* tip=nullptr;
 for(const auto& m:*marks)if(m.kind==Ink::Tooltip){tip=&m.box;break;}
 for(const auto& m:*marks){
  auto a=m.box;
  if(!tip||m.kind==Ink::Tooltip||m.kind==Ink::Frame||a.x+a.w<=tip->x||
     a.y+a.h<=tip->y||a.x>=tip->x+tip->w||a.y>=tip->y+tip->h){paint_mark(m);continue;}
  // The game's tooltip is drawn before this pass. Keep controls behind it.
  auto clip=[&](float x,float y,float r,float b){
   if(r<=x||b<=y)return;
   draw->PushClipRect(xy(x,y),xy(r,b),true);paint_mark(m);draw->PopClipRect();
  };
  float l=a.x-2,r=a.x+a.w+2,t=a.y-2,b=a.y+a.h+2;
  clip(l,t,r,std::min(b,tip->y));
  clip(l,std::max(t,tip->y+tip->h),r,b);
  t=std::max(t,tip->y);b=std::min(b,tip->y+tip->h);
  clip(l,t,std::min(r,tip->x),b);
  clip(std::max(l,tip->x+tip->w),t,r,b);
 }
}
}
