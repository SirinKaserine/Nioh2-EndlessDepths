#pragma once
#include <d3d11.h>
#include <dxgi1_2.h>
#include "../ThirdParty/imgui/imgui.h"
#include "../ThirdParty/imgui/backends/imgui_impl_dx11.h"
#include "../../EndlessDepths/Source/boss_label_state.hpp"
#include "../../EndlessDepths/Experimental/Coop/battle_display_state.hpp"
#include "panel.hpp"
namespace nm {
template<class T>inline void release(T*& p){if(p){p->Release();p=nullptr;}}
template<class T>struct Feed{
 HANDLE mapping=nullptr;const T* state=nullptr;
 void open(const wchar_t* prefix){if(state)return;wchar_t key[128];swprintf(key,128,L"Local\\%ls.%lu",prefix,GetCurrentProcessId());
  mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,key);if(!mapping)return;
  state=(const T*)MapViewOfFile(mapping,FILE_MAP_READ,0,0,sizeof(T));if(!state){CloseHandle(mapping);mapping=nullptr;}
 }
};
inline Feed<BossLabelState> solo;inline Feed<CoopDisplayState> coop;
struct Counts{bool visible=false,online=false,known=false;unsigned ordinal=0,total=0,room=0,best=0;};
inline Counts sample(uint64_t now){
 static uint64_t again=0,next=0;static Counts cached{};
 if(now<next)return cached;next=now+55;
 if(now>=again){again=now+2500;solo.open(L"EndlessDepths.BossLabels.State");coop.open(L"EndlessDepths.CoopDisplay");}
 Counts c;
 if(coop.state&&coop.state->version==3){
  auto p=coop.state;auto seq=p->sequence;MemoryBarrier();
  if(p->visible&&p->in_depth){c.online=c.visible=true;c.ordinal=p->encounter;c.total=p->session_total;c.room=p->room_best;
   for(int i=0;i<3;++i)if(p->local_account&&p->steam[i]==p->local_account){c.best=p->best[i];c.known=true;}}
  MemoryBarrier();if((seq&1)||seq!=p->sequence)return cached;
 }
 if(!c.online&&solo.state&&solo.state->version==3){auto p=solo.state;auto seq=p->record_sequence;MemoryBarrier();
  c.visible=p->records_visible;c.ordinal=p->ordinal;c.total=p->session_total;c.best=p->best;c.known=p->profile_known;
  MemoryBarrier();if((seq&1)||seq!=p->record_sequence)return cached;}
 cached=c;return c;
}
inline HANDLE counter_provider=nullptr;
inline IDXGISwapChain* active_swap=nullptr;
inline ID3D11Device* device=nullptr;inline ID3D11DeviceContext* dc=nullptr;
inline ID3D11RenderTargetView* target=nullptr;inline ImGuiContext* gui=nullptr;
inline UINT width=0,height=0;
inline void log(const char* message){std::ofstream f(game/L"NiohModMenu/framework.log",std::ios::app);f<<GetTickCount64()<<" "<<message<<"\n";}
using Resize=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT,UINT,DXGI_FORMAT,UINT);
struct ResizeEntry{void** table=nullptr;Resize native=nullptr;};
inline std::array<ResizeEntry,8> resize_entries{};
inline HRESULT STDMETHODCALLTYPE resize_buffers(IDXGISwapChain* swap,UINT count,UINT w,UINT h,DXGI_FORMAT fmt,UINT flags){
 if(swap==active_swap)release(target);
 auto table=*reinterpret_cast<void***>(swap);for(auto& entry:resize_entries)
  if(entry.table==table)return entry.native(swap,count,w,h,fmt,flags);
 return DXGI_ERROR_INVALID_CALL;
}
inline bool watch_resize(IDXGISwapChain* swap){
 auto table=*reinterpret_cast<void***>(swap);
 for(auto& entry:resize_entries)if(entry.table==table)return true;
 for(auto& entry:resize_entries)if(!entry.table){
  auto slot=table+13;DWORD mode=0;if(!VirtualProtect(slot,sizeof(*slot),PAGE_READWRITE,&mode))return false;
  entry.native=(Resize)*slot;entry.table=table;
  auto previous=InterlockedCompareExchangePointer(slot,(void*)resize_buffers,(void*)entry.native);
  DWORD ignored;VirtualProtect(slot,sizeof(*slot),mode,&ignored);
  if(previous==(void*)entry.native)return true;
  entry={};return false;
 }
 return false;
}
inline bool initialize_graphics(IDXGISwapChain* s){
 DXGI_SWAP_CHAIN_DESC d{};if(FAILED(s->GetDesc(&d))||!IsWindowVisible(d.OutputWindow))return false;
 DWORD pid=0;GetWindowThreadProcessId(d.OutputWindow,&pid);if(pid!=GetCurrentProcessId())return false;
 if(FAILED(s->GetDevice(__uuidof(ID3D11Device),(void**)&device)))return false;
 device->GetImmediateContext(&dc);auto old=ImGui::GetCurrentContext();gui=ImGui::CreateContext();
 auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;
 bool ok=watch_resize(s)&&ImGui_ImplDX11_Init(device,dc);
 if(ok){active_swap=s;game_window=d.OutputWindow;wchar_t name[96];swprintf(name,96,L"Local\\NiohModMenu.Counters.%lu",GetCurrentProcessId());
  if(!counter_provider)counter_provider=CreateEventW(nullptr,TRUE,TRUE,name);log("game swapchain ready");}
 else{ImGui::DestroyContext(gui);gui=nullptr;release(dc);release(device);}
 ImGui::SetCurrentContext(old);return ok;
}
}
#include "panel_skin.hpp"
namespace nm {
inline void paint(IDXGISwapChain* s){
 static uint64_t next_attach=0;auto now=GetTickCount64();

 if(active_swap&&s!=active_swap){auto old=ImGui::GetCurrentContext();ImGui::SetCurrentContext(gui);ImGui_ImplDX11_Shutdown();ImGui::DestroyContext(gui);ImGui::SetCurrentContext(old==gui?nullptr:old);gui=nullptr;release(target);release(dc);release(device);active_swap=nullptr;}
 if(!active_swap){if(now<next_attach)return;next_attach=now+500;if(!initialize_graphics(s))return;}
 const bool settings=panel_open.load(std::memory_order_acquire);

 auto flags=hud_flags.load();auto c=!settings&&flags?sample(now):Counts{};
 if(!settings&&(!c.visible||!((flags&1)||((flags&2)&&c.online)||((flags&4)&&c.known))))return;

 if(!target){ID3D11Texture2D* buffer=nullptr;if(FAILED(s->GetBuffer(0,__uuidof(ID3D11Texture2D),(void**)&buffer)))return;
  D3D11_TEXTURE2D_DESC desc{};buffer->GetDesc(&desc);width=desc.Width;height=desc.Height;
  auto hr=device->CreateRenderTargetView(buffer,nullptr,&target);buffer->Release();if(FAILED(hr))return;}
 auto previous=ImGui::GetCurrentContext();ImGui::SetCurrentContext(gui);
 if(!ImGui::GetIO().Fonts->Fonts.Size)font_atlas();
 ImGui_ImplDX11_NewFrame();auto& io=ImGui::GetIO();io.DisplaySize={(float)width,(float)height};io.DeltaTime=1.f/60;
 ImGui::NewFrame();auto draw=ImGui::GetBackgroundDrawList();float scale=height/1080.f;
 auto font=ImGui::GetFont();
 auto txt=[&](float x,float y,float size,const char* t,bool right){auto extent=font->CalcTextSizeA(size,10000,0,t);if(right)x-=extent.x;
  draw->AddText(font,size,{x+scale,y+2*scale},IM_COL32(12,10,8,245),t);draw->AddText(font,size,{x,y},IM_COL32(246,232,203,255),t);};
 if(settings){
  draw_manager_ink(draw,float(width),float(height),now);
 }else{scale*=hud_percent.load()*.01f;float x=width*.972f,y=height*.271f;auto line=[&](const char* t){txt(x,y,28*scale,t,true);y+=38*scale;};
  char text[100];if(flags&1){if(c.ordinal)snprintf(text,sizeof text,u8"当前第 %u 个 Boss",c.ordinal);else strcpy(text,u8"当前 Boss　—");line(text);
   snprintf(text,sizeof text,u8"本局击破　%u",c.total);line(text);}
  if((flags&2)&&c.online){snprintf(text,sizeof text,u8"本房最高　%u",c.room);line(text);}
  if((flags&4)&&c.known){snprintf(text,sizeof text,c.online?u8"账号最高　%u":u8"存档最高　%u",c.best);line(text);}
 }
 ImGui::Render();
 ID3D11RenderTargetView* rt[8]{};ID3D11DepthStencilView* ds=nullptr;dc->OMGetRenderTargets(8,rt,&ds);
 dc->OMSetRenderTargets(1,&target,nullptr);ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
 UINT n=0;for(unsigned i=0;i<8;++i)if(rt[i])n=i+1;dc->OMSetRenderTargets(n,rt,ds);for(auto& p:rt)release(p);release(ds);
 ImGui::SetCurrentContext(previous);
}
}
