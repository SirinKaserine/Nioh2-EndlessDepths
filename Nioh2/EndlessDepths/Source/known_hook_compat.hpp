#pragma once
#include <bcrypt.h>
#include "known_hook_chain.hpp"

static bool known_hook_file_hash(const wchar_t* path,const char* expected){
 auto file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file==INVALID_HANDLE_VALUE)return false;
 BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
 bool ok=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0&&
         BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)>=0;
 unsigned char buffer[65536],digest[32]{};DWORD count=0;
 while(ok){
  if(!ReadFile(file,buffer,sizeof buffer,&count,nullptr)){ok=false;break;}
  if(!count)break;
  ok=BCryptHashData(hash,buffer,count,0)>=0;
 }
 CloseHandle(file);
 if(ok)ok=BCryptFinishHash(hash,digest,sizeof digest,0)>=0;
 if(hash)BCryptDestroyHash(hash);
 if(alg)BCryptCloseAlgorithmProvider(alg,0);
 if(!ok)return false;
 char actual[65]{};for(unsigned i=0;i<32;++i)snprintf(actual+i*2,3,"%02x",digest[i]);
 return strcmp(actual,expected)==0;
}

static bool known_hook_compatible(uintptr_t rva,const unsigned char* original,size_t n){
 const wchar_t* relative=nullptr;const char* hash=nullptr;uintptr_t offset=0;
 const unsigned char lbb[]={0x48,0x8d,0x05,0x33,0x0f,0x03,0x00,0x81,0xfa,0x38,0xe1,0x32,0x00,0x7f,0x11,0x81};
 const unsigned char realm[]={0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x83,0xec,0x38};
 const unsigned char* prefix=nullptr;
 if(rva==0x1152330){
  relative=L"mods\\Nioh2LBBOnlyMod_____\\LBBOnly.core.dll";offset=0x4670;prefix=lbb;
  hash="c31c83fd3536c8e959fb35a8aee3dc0d605f0415747389251d322577a0552690";
 }else if(rva==0x976ad0){
  relative=L"Mods\\Sirin_Acheron\\AcheronRealm.dll";offset=0x4280;prefix=realm;
  hash="f2d3f30956c13b202a515765eda8697c94a8b77831543c1203dc9602caca5c58";
 }else return false;
 auto read=[](uintptr_t address,void* bytes,size_t count){
  SIZE_T got=0;return address>=65536&&ReadProcessMemory(GetCurrentProcess(),(void*)address,bytes,count,&got)&&got==count;
 };
 auto target=endless::known_hook_destination(base+rva,original,n,read);
 if(!target)return false;
 wchar_t path[32768]{};auto length=GetModuleFileNameW(nullptr,path,32768);
 if(!length||length>=32768)return false;
 auto slash=wcsrchr(path,L'\\');if(!slash)return false;slash[1]=0;
 if(wcslen(path)+wcslen(relative)>=32768)return false;
 wcscat(path,relative);
 // GetModuleHandle never loads another Mod or executes its DllMain.
 auto loaded=GetModuleHandleW(path);
 if(loaded&&rva==0x976ad0&&target==reinterpret_cast<uintptr_t>(loaded)+0x41d0){
  // AcheronRealm local build updated 2026-10-26; same native query ABI and
  // verified entry prefix, with its own exact file hash and offset.
  offset=0x41d0;hash="84cdb649674cc35a8bd0af2f9ff030bbce2bb34edf35882e3d311a37c92daa7b";
 }
 if(!loaded||target!=reinterpret_cast<uintptr_t>(loaded)+offset)return false;
 unsigned char actual[16]{};
 if(!read(target,actual,sizeof actual)||memcmp(actual,prefix,sizeof actual)||!known_hook_file_hash(path,hash))return false;
 event("known_mod_hook_chained",rva,offset);
 return true;
}
