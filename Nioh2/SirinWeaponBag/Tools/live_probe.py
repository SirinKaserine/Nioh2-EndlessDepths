"""Authorized, bounded read-only Nioh 2 snapshots. Never writes process memory."""
from pathlib import Path
import ctypes as C
from ctypes import wintypes as W
import argparse, hashlib, json, struct, time
ROOT=Path(__file__).resolve().parent.parent
GAME=ROOT.parent
EXPECTED='D8AEDF1A5BA4D5BD5DC5CB84904C60988AD1574C06ED214D254FD0C673AA39A7'
SIG=bytes.fromhex('83f90377134863c1488d0d41d16a01488d0440488b04c1c333c0c3')
class MODULE(C.Structure):
    _fields_=[('size',W.DWORD),('moduleID',W.DWORD),('pid',W.DWORD),('globalUse',W.DWORD),('processUse',W.DWORD),('base',C.c_void_p),('bytes',W.DWORD),('module',C.c_void_p),('name',W.WCHAR*256),('path',W.WCHAR*260)]
class MBI(C.Structure):
    _fields_=[('base',C.c_void_p),('allocation',C.c_void_p),('allocationProtect',W.DWORD),('reserved',W.DWORD),('bytes',C.c_size_t),('state',W.DWORD),('protect',W.DWORD),('type',W.DWORD)]
k=C.WinDLL('kernel32',use_last_error=True)
k.OpenProcess.argtypes=[W.DWORD,W.BOOL,W.DWORD];k.OpenProcess.restype=C.c_void_p
k.CloseHandle.argtypes=[C.c_void_p]
k.ReadProcessMemory.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_size_t,C.POINTER(C.c_size_t)];k.ReadProcessMemory.restype=W.BOOL
k.VirtualQueryEx.argtypes=[C.c_void_p,C.c_void_p,C.POINTER(MBI),C.c_size_t];k.VirtualQueryEx.restype=C.c_size_t
k.QueryFullProcessImageNameW.argtypes=[C.c_void_p,W.DWORD,W.LPWSTR,C.POINTER(W.DWORD)]
k.CreateToolhelp32Snapshot.argtypes=[W.DWORD,W.DWORD];k.CreateToolhelp32Snapshot.restype=C.c_void_p
k.Module32FirstW.argtypes=[C.c_void_p,C.POINTER(MODULE)];k.Module32NextW.argtypes=[C.c_void_p,C.POINTER(MODULE)]
class Process:
    def __init__(self,pid):
        self.h=k.OpenProcess(0x10|0x400,False,pid)
        if not self.h:raise OSError(C.get_last_error(),'Cannot read game process')
        name=C.create_unicode_buffer(32768);n=W.DWORD(len(name))
        if not k.QueryFullProcessImageNameW(self.h,0,name,C.byref(n)) or Path(name.value).resolve()!= (GAME/'nioh2.exe').resolve():raise ValueError('Unexpected process image')
        if hashlib.sha256((GAME/'nioh2.exe').read_bytes()).hexdigest().upper()!=EXPECTED:raise ValueError('Unsupported executable')
        modules=k.CreateToolhelp32Snapshot(8,pid);m=MODULE();m.size=C.sizeof(m);ok=k.Module32FirstW(modules,C.byref(m));self.base=0;self.module_bytes=0
        while ok:
            if m.name.lower()=='nioh2.exe':self.base=m.base;self.module_bytes=m.bytes;break
            ok=k.Module32NextW(modules,C.byref(m))
        k.CloseHandle(modules)
        if not self.base or self.read(self.base+0x7b9080,len(SIG))!=SIG:raise ValueError('Native player getter signature differs')
    def read(self,address,n):
        if address<65536 or address>0x7fffffffffff-n or n>64*1024*1024:return None
        b=C.create_string_buffer(n);got=C.c_size_t()
        if not k.ReadProcessMemory(self.h,address,b,n,C.byref(got)) or got.value!=n:return None
        return b.raw
    def u64(self,a):
        b=self.read(a,8);return struct.unpack('<Q',b)[0] if b else 0
    def query(self,a):
        m=MBI();return m if k.VirtualQueryEx(self.h,a,C.byref(m),C.sizeof(m)) else None
    def sections(self):
        dos=self.read(self.base,64);ntoffset=struct.unpack_from('<I',dos,60)[0];nt=self.read(self.base+ntoffset,264)
        count=struct.unpack_from('<H',nt,6)[0];optional=struct.unpack_from('<H',nt,20)[0];start=self.base+ntoffset+24+optional
        if count>64:raise ValueError('Invalid section count')
        result=[]
        for i in range(count):
            sec=self.read(start+i*40,40);name=sec[:8].rstrip(b'\0').decode('ascii');size,rva=struct.unpack_from('<II',sec,8);flags=struct.unpack_from('<I',sec,36)[0]
            result.append({'name':name,'size':size,'rva':rva,'flags':flags})
        return result
    def close(self):k.CloseHandle(self.h)
def capture(p,label):
    label=''.join(c for c in label if c.isalnum() or c in '-_')[:80]
    folder=ROOT/'Research/Live'/f'{time.strftime("%Y%m%d-%H%M%S")}-{label}'
    folder.mkdir(parents=True,exist_ok=False)
    actor=p.u64(p.base+0x1e661d0);stats=p.u64(actor+0x270)
    if not actor or p.u64(stats)!=actor:raise ValueError('Main actor is not stable')
    manifest={'schema':1,'label':label,'module_base':hex(p.base),'actor':hex(actor),'stats':hex(stats),'equipment_writes':False,'blocks':[],'heap_references':[],'level200_plus120_candidates':[]}
    seen=set()
    needle=bytes.fromhex('0100c800c8007800')
    def save(address,n,source,filename=None):
        if address in seen:return
        q=p.query(address)
        module_data=source=='module-data'
        if not q or q.state!=0x1000 or q.protect&0x100 or (not module_data and q.protect&0xff not in (2,4,8)):return
        if not module_data:n=min(n,q.base+q.bytes-address)
        if n<64:return
        b=p.read(address,n)
        if b is None:return
        seen.add(address);filename=filename or f'block-{len(manifest["blocks"]):03d}.bin'
        (folder/filename).write_bytes(b);manifest['blocks'].append({'file':filename,'address':hex(address),'bytes':n,'source':source,'sha256':hashlib.sha256(b).hexdigest()})
        offset=0
        while True:
            at=b.find(needle,offset)
            if at<0:break
            manifest['level200_plus120_candidates'].append({'address':hex(address+at-4),'file':filename,'offset':at-4});offset=at+1
        return b
    save(actor,0x3000,'actor');save(stats,0x8000,'stats')
    controllers=p.u64(actor+0x70);save(controllers,0x3000,'controller');save(p.u64(controllers+0x60),0x3000,'active')
    refs={}
    for sec in p.sections():
        if not(sec['flags']&0x80000000) or sec['size']>64*1024*1024:continue
        b=save(p.base+sec['rva'],sec['size'],'module-data',f'module-{sec["name"].strip(".")}.bin')
        if not b:continue
        for i,(ptr,) in enumerate(struct.iter_unpack('<Q',b[:len(b)//8*8])):
            if 65536<=ptr<0x7fffffffffff and ptr%8==0 and not(p.base<=ptr<p.base+p.module_bytes):refs.setdefault(ptr,[]).append(sec['rva']+i*8)
    actor_bytes=p.read(actor,0x1800) or b''
    for ptr, in struct.iter_unpack('<Q',actor_bytes[:len(actor_bytes)//8*8]):
        if 65536<=ptr<0x7fffffffffff and not(ptr&7):save(ptr,0x10000,'actor-owned-pointer')
    eligible=[]
    for ptr,offsets in refs.items():
        q=p.query(ptr)
        if q and q.state==0x1000 and not(q.protect&0x100) and q.protect&0xff in (2,4,8):
            manifest['heap_references'].append({'address':hex(ptr),'rvas':[hex(v) for v in offsets],'allocation':hex(q.allocation),'region_bytes':q.bytes})
            eligible.append((ptr,len(offsets),q.bytes))
    # Bound extra heap reads; preserve the complete pointer index for follow-up.
    eligible.sort(key=lambda x:(-x[1],-min(x[2],32*1024*1024)))
    for ptr,_,_ in eligible[:128]:save(ptr,0x10000,'module-heap-pointer')
    if p.u64(p.base+0x1e661d0)!=actor or p.u64(actor+0x270)!=stats:manifest['actor_changed_during_capture']=True
    (folder/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({'folder':str(folder),'blocks':len(manifest['blocks']),'heap_refs':len(manifest['heap_references']),'record_candidates':len(manifest['level200_plus120_candidates']),'equipment_writes':False}))
    return folder
if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--pid',type=int,required=True);parser.add_argument('--label',default='snapshot');args=parser.parse_args()
    process=Process(args.pid)
    try:capture(process,args.label)
    finally:process.close()
