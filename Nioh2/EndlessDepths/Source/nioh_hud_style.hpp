#pragma once
#include <windows.h>
#include <cwchar>
#include <cstdint>
// Shared counters. The caller caches fonts and only repaints when
// the count/placement changes; no animation, game-memory scan or frame hook.
static void draw_counter_row(HDC dc,RECT bounds,const wchar_t* label,const wchar_t* number,HFONT font){
 auto old=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);
 SIZE label_size{},number_size{};
 GetTextExtentPoint32W(dc,label,(int)wcslen(label),&label_size);
 GetTextExtentPoint32W(dc,number,(int)wcslen(number),&number_size);
 int unit=(bounds.bottom-bounds.top)/24;if(unit<1)unit=1;
 int right=bounds.right-6*unit,gap=10*unit;
 int left=right-number_size.cx-gap-label_size.cx;
 RECT text_rect{left,bounds.top,right,bounds.bottom-6*unit};
 auto draw=[&](const wchar_t* value,RECT area,COLORREF color){
  RECT shadow=area;OffsetRect(&shadow,unit,unit);SetTextColor(dc,RGB(13,12,10));
  DrawTextW(dc,value,-1,&shadow,DT_LEFT|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
  SetTextColor(dc,color);DrawTextW(dc,value,-1,&area,DT_LEFT|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
 };
 RECT label_rect=text_rect;label_rect.right=left+label_size.cx+unit;
 draw(label,label_rect,RGB(236,230,215));
 RECT value_rect=text_rect;value_rect.left=right-number_size.cx;
 draw(number,value_rect,RGB(220,201,151));
 auto pen=CreatePen(PS_SOLID,unit,RGB(117,100,60));auto old_pen=SelectObject(dc,pen);
 int y=bounds.bottom-5*unit;
 MoveToEx(dc,left,y,nullptr);LineTo(dc,right,y);
 int x=left-5*unit;
 MoveToEx(dc,x-2*unit,y,nullptr);LineTo(dc,x,y-2*unit);LineTo(dc,x+2*unit,y);LineTo(dc,x,y+2*unit);LineTo(dc,x-2*unit,y);
 SelectObject(dc,old_pen);DeleteObject(pen);SelectObject(dc,old);
}
static void draw_visit_counters(HDC dc,RECT bounds,uint32_t ordinal,uint32_t total,HFONT font){
 wchar_t current[40],defeats[24];
 if(ordinal)swprintf(current,40,L"第 %u 个",ordinal);else wcscpy(current,L"—");
 swprintf(defeats,24,L"%u",total);
 int middle=(bounds.top+bounds.bottom)/2;
 RECT first=bounds;first.bottom=middle;RECT second=bounds;second.top=middle;
 draw_counter_row(dc,first,L"当前 Boss",current,font);
 draw_counter_row(dc,second,L"本局击破",defeats,font);
}
