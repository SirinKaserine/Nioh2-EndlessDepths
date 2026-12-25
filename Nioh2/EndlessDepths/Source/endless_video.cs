using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.MemoryMappedFiles;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Threading;
using ScreenRecorderLib;

// Separate, optional capture process. The game publishes just a 48-byte state;
// capture, compression, file IO and playback never execute on its render thread.
static class EndlessVideo {
 [DllImport("RecorderGuard.dll")]static extern int RecorderGuardStart();
 [DllImport("RecorderGuard.dll")]static extern int RecorderHardware();
 [DllImport("RecorderGuard.dll")]static extern IntPtr RecorderEncoderName();
 [DllImport("user32.dll")]static extern short GetAsyncKeyState(int key);
 [DllImport("user32.dll")]static extern IntPtr GetForegroundWindow();
 [DllImport("user32.dll")]static extern uint GetWindowThreadProcessId(IntPtr w,out int pid);
 [DllImport("user32.dll")]static extern bool SetProcessDpiAwarenessContext(IntPtr context);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode)]static extern uint GetPrivateProfileInt(string section,string key,int fallback,string file);
 static int gamePid,run,lastSeenRun;
 static string root,pending,video,clip,lastSaved,log,config;
 static Process game;
 static MemoryMappedFile mapping;
 static MemoryMappedViewAccessor view;
 static Recorder recorder;
 static volatile bool complete,failed,stopping,recording;
 static string failure;
 static bool saveOnStop,discardOnStop;
 static bool gameExiting,autoResolve,autoKeep;
 static int status,error;
 static DateTime nextDiskCheck=DateTime.MinValue,stopDeadline;
 static DateTime startDeadline;
 static volatile bool reviewLaunching;
 static readonly List<string> stale=new List<string>();
 static readonly bool[] keyWasDown=new bool[3];
 static bool Alive(int pid){try{using(var p=Process.GetProcessById(pid))return !p.HasExited;}catch{return false;}}
 static void Note(string text){try{File.AppendAllText(log,DateTime.Now.ToString("s")+" "+text+Environment.NewLine);}catch{}}
 static void Status(int next,int code=0){status=next;error=code;if(view!=null){view.Write(36,next);view.Write(40,code);}}
 static void NoLinks(string path){for(var d=new DirectoryInfo(path);d!=null;d=d.Parent)if(d.Exists&&(d.Attributes&FileAttributes.ReparsePoint)!=0)throw new IOException("Video path contains a link");}
 static bool OwnPending(string path){
  if(String.IsNullOrEmpty(path))return false;
  return String.Equals(Path.GetDirectoryName(Path.GetFullPath(path)),pending,StringComparison.OrdinalIgnoreCase)&&
   Regex.IsMatch(Path.GetFileName(path),@"^endless-[0-9]+-[a-f0-9]{32}\.mp4$");
 }
 static bool DeletePending(string path){
  if(!OwnPending(path))return false;
  try{NoLinks(pending);if(File.Exists(path)){if((File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0)return false;File.Delete(path);}return true;}catch{return false;}
 }
 static void Discard(){
  if(clip!=null){if(!DeletePending(clip))stale.Add(clip);clip=null;}
  saveOnStop=false;Status(0);Note("discarded pending clip");
 }
 static void CleanupStale(){
  for(int i=stale.Count-1;i>=0;--i)if(DeletePending(stale[i]))stale.RemoveAt(i);
 }
 static void Save(bool atExit=false){
  if(!atExit&&(gameExiting||game.HasExited)){PrepareDeparture(true);return;}
  if(recorder!=null){saveOnStop=true;error=10;Status(status,10);return;}
  if(clip==null||!File.Exists(clip)){Status(status,11);return;}
  try{
   NoLinks(video);NoLinks(pending);
   string name="Endless-"+DateTime.Now.ToString("yyyyMMdd-HHmmss")+"-"+Guid.NewGuid().ToString("N").Substring(0,6)+".mp4";
   lastSaved=Path.Combine(video,name);File.Move(clip,lastSaved);clip=null;Status(5);Note("saved "+name);
  }catch(Exception e){Status(4,12);Note("save failed: "+e.Message);}
 }
 static void Review(){
  if(recorder!=null){Status(status,13);return;}
  string path=clip??lastSaved;if(path==null||!File.Exists(path)){Status(status,11);return;}
  if(reviewLaunching)return;reviewLaunching=true;
  // Shell activation can wait for a slow/default-app first launch. Keep the
  // capture control loop responsive while the player opens independently.
  ThreadPool.QueueUserWorkItem(delegate{
   try{Process.Start(new ProcessStartInfo(path){UseShellExecute=true});Note("opened replay");}
   catch(Exception e){error=14;Note("playback failed: "+e.Message);}
   finally{reviewLaunching=false;}
  });
 }
 static void Keys(){
  int foreground;GetWindowThreadProcessId(GetForegroundWindow(),out foreground);
  bool modifiers=(GetAsyncKeyState(0x11)&0x8000)!=0&&(GetAsyncKeyState(0x12)&0x8000)!=0;
  for(int i=0;i<3;++i){bool down=foreground==gamePid&&modifiers&&(GetAsyncKeyState(0x77+i)&0x8000)!=0;
   if(down&&!keyWasDown[i]){if(i==0)Save();else if(i==1)Review();else if(recorder!=null){saveOnStop=false;discardOnStop=true;Stop();}else Discard();}
   keyWasDown[i]=down;
  }
 }
 static void Begin(int next){
  Discard();CleanupStale();lastSeenRun=next;run=next;complete=failed=stopping=recording=false;discardOnStop=false;autoResolve=autoKeep=false;failure=null;
  try{
   NoLinks(video);NoLinks(pending);Directory.CreateDirectory(pending);
   if(new DriveInfo(Path.GetPathRoot(video)).AvailableFreeSpace<2L*1024*1024*1024)throw new IOException("Less than 2 GB free");
   if(RecorderGuardStart()!=1)throw new InvalidOperationException("Hardware encoder guard unavailable");
   game.Refresh();if(game.MainWindowHandle==IntPtr.Zero)throw new InvalidOperationException("Game window unavailable");
   var options=RecorderOptions.Default;
   options.SourceOptions.RecordingSources.Add(new WindowRecordingSource(game.MainWindowHandle){IsCursorCaptureEnabled=false,IsBorderRequired=false});
   options.OutputOptions.IsVideoFramePreviewEnabled=false;
   options.AudioOptions.IsAudioEnabled=true;
   options.AudioOptions.AudioSources.Add(new ProcessAudioSource(gamePid));
   options.AudioOptions.Bitrate=AudioBitrate.bitrate_192kbps;
   options.MouseOptions.IsMousePointerEnabled=false;
   options.MouseOptions.IsMouseClicksDetected=false;
   options.VideoEncoderOptions.Framerate=GetPrivateProfileInt("Video","Framerate",60,config)==30?30:60;
   options.VideoEncoderOptions.Bitrate=(int)Math.Max(10,Math.Min(100,GetPrivateProfileInt("Video","BitrateMbps",30,config)))*1000000;
   options.VideoEncoderOptions.Encoder=new H264VideoEncoder{EncoderProfile=H264Profile.High,BitrateMode=H264BitrateControlMode.CBR};
   options.VideoEncoderOptions.IsHardwareEncodingEnabled=true;
   options.VideoEncoderOptions.IsLowLatencyEnabled=true;
   options.VideoEncoderOptions.IsFixedFramerate=false;
   options.VideoEncoderOptions.IsThrottlingDisabled=false;
   options.VideoEncoderOptions.IsMp4FastStartEnabled=false;
   options.VideoEncoderOptions.IsFragmentedMp4Enabled=true;
   options.LogOptions.IsLogEnabled=false;
   recorder=Recorder.CreateRecorder(options);
   recorder.OnStatusChanged+=(s,e)=>{if(e.Status==RecorderStatus.Recording){recording=true;Note("hardware="+RecorderHardware()+" encoder="+Marshal.PtrToStringUni(RecorderEncoderName()));}};
   recorder.OnRecordingComplete+=(s,e)=>{complete=true;};
   recorder.OnRecordingFailed+=(s,e)=>{failure=e.Error;failed=true;};
   clip=Path.Combine(pending,"endless-"+gamePid+"-"+Guid.NewGuid().ToString("N")+".mp4");
   startDeadline=DateTime.UtcNow.AddSeconds(15);Status(1);recorder.Record(clip);Note("run "+run+" requested");
  }catch(Exception e){failure=e.Message;failed=true;}
 }
 static void Stop(){
  if(recorder==null||stopping||complete||failed)return;
  stopping=true;stopDeadline=DateTime.UtcNow.AddSeconds(15);Status(3);
  try{recorder.Stop();Note("run "+run+" stopped");}catch(Exception e){failure=e.Message;failed=true;}
 }
 static void Finish(){
  if(recorder==null&&!failed)return;
  if(!complete&&!failed)return;
  // Run on this control thread, never inside the native callback (which the
  // library's destructor joins). A callback only publishes its completion.
  if(recorder!=null){recorder.Dispose();recorder=null;}
  recording=stopping=false;
  if(failed){Note("recording failed: "+failure);if(clip!=null){DeletePending(clip);clip=null;}Status(6,20);}
  else{Status(4);Note("pending clip ready");if(game.HasExited)PrepareDeparture(true);if(discardOnStop)Discard();else if(saveOnStop)Save(autoResolve);}
  complete=failed=false;
 }
 static void PrepareDeparture(bool exiting){
  // Process lifetime, not window messages: covers Alt+F4, task-manager kill
  // and crashes as well as the game's normal exit. Shutdown defaults to
  // deletion, even if F8 was queued mid-run. Suzuka can opt into keeping it.
  if(exiting)gameExiting=true;
  if(autoResolve)return;
  autoResolve=true;autoKeep=!discardOnStop&&GetPrivateProfileInt("Video","KeepOnExit",0,config)!=0;
  saveOnStop=autoKeep;discardOnStop=!autoKeep;
  Note((exiting?"game exited; ":"Himorogi/mission left; ")+(autoKeep?"keeping":"discarding")+" unsaved recording");
 }
 static bool ReadState(out bool enabled,out bool active,out int next,out int reason){
  enabled=active=false;next=reason=0;
  if(view==null){try{mapping=MemoryMappedFile.OpenExisting("Local\\EndlessDepths.Video."+gamePid,MemoryMappedFileRights.ReadWrite);view=mapping.CreateViewAccessor(0,48,MemoryMappedFileAccess.ReadWrite);}catch(FileNotFoundException){return false;}}
  if(view.ReadInt32(0)!=0x45445631||view.ReadInt32(4)!=1)return false;
  int seq=view.ReadInt32(8);if((seq&1)!=0)return false;
  enabled=view.ReadInt32(12)!=0;active=view.ReadInt32(16)!=0;next=view.ReadInt32(20);reason=view.ReadInt32(24);
  Thread.MemoryBarrier();if(seq!=view.ReadInt32(8))return false;
  view.Write(32,Process.GetCurrentProcess().Id);view.Write(36,status);view.Write(40,error);return true;
 }
 static int Main(string[] args){
  if(args.Length!=2||!Int32.TryParse(args[0],out gamePid))return 2;
  root=Path.GetDirectoryName(Path.GetFullPath(args[1]));video=Path.Combine(root,"video");pending=Path.Combine(video,".endless-pending");
  config=Path.Combine(root,@"EndlessDepths\Build\EndlessDepths.ini");log=Path.Combine(root,@"EndlessDepths\Build\Recorder\video.log");
  try{
   game=Process.GetProcessById(gamePid);if(!String.Equals(game.MainModule.FileName,Path.GetFullPath(args[1]),StringComparison.OrdinalIgnoreCase))return 3;
   bool created;using(var mutex=new Mutex(true,"Local\\EndlessDepths.Video.Helper."+gamePid,out created)){
    if(!created)return 0;
    SetProcessDpiAwarenessContext(new IntPtr(-4));Process.GetCurrentProcess().PriorityClass=ProcessPriorityClass.BelowNormal;
    NoLinks(video);NoLinks(pending);
    if(Directory.Exists(pending))foreach(var file in Directory.GetFiles(pending,"endless-*.mp4")){
     var match=Regex.Match(Path.GetFileName(file),@"^endless-([0-9]+)-[a-f0-9]{32}\.mp4$");int old;
     if(match.Success&&Int32.TryParse(match.Groups[1].Value,out old)&&(old==gamePid||!Alive(old)))DeletePending(file);
    }
    Note("helper started for "+gamePid);
    while(!game.HasExited){
     bool enabled,active;int next,reason;
     if(ReadState(out enabled,out active,out next,out reason)){
      // Death and Daozu retain the existing manual save/review/discard prompt.
      if(!active&&run==next&&(reason==3||reason==4))PrepareDeparture(false);
      Finish();
      if(autoResolve&&recorder==null&&clip!=null){if(autoKeep)Save(true);else Discard();}
      if(recorder!=null&&(!enabled||!active||run!=next))Stop();
      if(recorder==null&&enabled&&active&&next!=lastSeenRun)Begin(next);
      if(recording&&!stopping&&status==1)Status(2);
     }
     Keys();
     if(recorder!=null&&!recording&&!stopping&&DateTime.UtcNow>startDeadline){Stop();Status(3,22);}
     if(DateTime.UtcNow>=nextDiskCheck){nextDiskCheck=DateTime.UtcNow.AddSeconds(5);CleanupStale();
      if(recorder!=null&&new DriveInfo(Path.GetPathRoot(video)).AvailableFreeSpace<2L*1024*1024*1024){Stop();Status(3,21);}
     }
     // Never let a broken driver finalization hold the game or grow a queue.
     if(stopping&&DateTime.UtcNow>stopDeadline){Note("encoder finalization timeout");Status(6,22);Environment.Exit(8);}
     Thread.Sleep(recorder!=null||clip!=null?40:100);
    }
    PrepareDeparture(true);
    Stop();var deadline=DateTime.UtcNow.AddSeconds(12);
    while(recorder!=null&&!complete&&!failed&&DateTime.UtcNow<deadline)Thread.Sleep(50);
    if(complete||failed)Finish();
    // Explicitly saved files are never deleted, including during uninstall.
    if(recorder==null){if(autoKeep&&clip!=null)Save(true);else Discard();}CleanupStale();Note("helper exited");
   }
   return 0;
  }catch(Exception e){Note("helper failed: "+e);if(view!=null)Status(6,23);return 1;}
  finally{if(view!=null)view.Dispose();if(mapping!=null)mapping.Dispose();if(game!=null)game.Dispose();}
 }
}
