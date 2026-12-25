#include "video_state.hpp"
static HWND video_window;static HANDLE video_label_mapping;
static const VideoState* video_label_state;static HFONT video_font;static int video_height;
static PlacementCache video_cache;static wchar_t video_lines[2][120]{};
static void video_label_tick(bool foreground,const RECT& r,const POINT& origin){
 if(!video_label_state){static ULONGLONG next=0;auto now=GetTickCount64();if(now>=next){next=now+1000;
  wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.Video.%lu",game_pid);
  video_label_mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,name);
  if(video_label_mapping)video_label_state=static_cast<const VideoState*>(MapViewOfFile(video_label_mapping,FILE_MAP_READ,0,0,sizeof(VideoState)));
 }}
 if(!foreground||!video_label_state||video_label_state->magic!=0x45445631||video_label_state->version!=1){hide(video_window,video_cache);return;}
 auto status=video_label_state->status,error=video_label_state->error;
 if(status==0){hide(video_window,video_cache);return;}
 wchar_t next[2][120]{};
 const wchar_t* title=status==1?L"正在准备录像":status==2?L"录像中":status==3?L"正在结束录像":status==4?L"本轮录像待保存":status==5?L"录像已保存至 video":L"录像未启动，请查看 video.log";
 swprintf(next[0],120,L"%ls%ls",title,error==10?L" · 本轮结束后保存":L"");
 if(error==13)wcscpy(next[1],L"本轮结束后可回看录像");
 else if(error==12)wcscpy(next[1],L"保存失败，临时录像仍保留，可重试");
 else if(error==14)wcscpy(next[1],L"无法打开播放器，请检查 MP4 默认应用");
 else if(error==21)wcscpy(next[1],L"磁盘空间不足，已停止录像");
 else if(error==11)wcscpy(next[1],L"当前没有可保存或回看的录像");
 else if(status==4||status==5)wcscpy(next[1],L"按住 Ctrl+Alt：F8 保存 / F9 回看 / F10 丢弃");
 bool dirty=memcmp(next,video_lines,sizeof next)!=0;memcpy(video_lines,next,sizeof next);
 update_font(video_font,video_height,MulDiv(18,r.bottom,1080),L"Microsoft YaHei");
 position(video_window,video_cache,r,origin,1250,366,600,52,dirty);
}
