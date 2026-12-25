#pragma once
// Bounded multi-producer queue. Game callbacks never perform disk IO or wait
// for the worker. Dropped diagnostics are counted rather than blocking a frame.
static SRWLOCK runtime_log_lock=SRWLOCK_INIT;
static char runtime_log_rows[512][1024]{};
static unsigned runtime_log_read=0,runtime_log_write=0,runtime_log_size=0;
static std::atomic<unsigned> runtime_log_dropped{0};
static std::atomic<bool> coop_diagnostics{false};
static void runtime_log_line(const char* line){
 if(!TryAcquireSRWLockExclusive(&runtime_log_lock)){++runtime_log_dropped;return;}
 if(runtime_log_size==512){++runtime_log_dropped;ReleaseSRWLockExclusive(&runtime_log_lock);return;}
 auto dest=runtime_log_rows[runtime_log_write];strncpy(dest,line,1023);dest[1023]=0;
 runtime_log_write=(runtime_log_write+1)%512;++runtime_log_size;ReleaseSRWLockExclusive(&runtime_log_lock);
}
static void runtime_log_flush(){
 if(!log_file)return;
 bool wrote=false;char line[1024];
 for(unsigned i=0;i<512;++i){
  AcquireSRWLockExclusive(&runtime_log_lock);
  if(!runtime_log_size){ReleaseSRWLockExclusive(&runtime_log_lock);break;}
  memcpy(line,runtime_log_rows[runtime_log_read],sizeof line);runtime_log_read=(runtime_log_read+1)%512;--runtime_log_size;
  ReleaseSRWLockExclusive(&runtime_log_lock);fputs(line,log_file);wrote=true;
 }
 auto dropped=runtime_log_dropped.exchange(0);
 if(dropped){fprintf(log_file,"{\"event\":\"diagnostics_dropped\",\"count\":%u}\n",dropped);wrote=true;}
 if(wrote)fflush(log_file);
}
