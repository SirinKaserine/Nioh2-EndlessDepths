#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <filesystem>
#include <vector>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cwctype>
namespace endless::coop {
class Sha256 {
 BCRYPT_ALG_HANDLE algorithm=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
 public:
 bool ok=false;
 Sha256(){ok=BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0&&BCryptCreateHash(algorithm,&hash,nullptr,0,nullptr,0,0)>=0;}
 ~Sha256(){if(hash)BCryptDestroyHash(hash);if(algorithm)BCryptCloseAlgorithmProvider(algorithm,0);}
 void add(const void* data,size_t bytes){if(ok&&bytes)ok=bytes<=ULONG_MAX&&BCryptHashData(hash,(PUCHAR)data,ULONG(bytes),0)>=0;}
 std::array<uint8_t,32> finish(){std::array<uint8_t,32> out{};if(ok)ok=BCryptFinishHash(hash,out.data(),ULONG(out.size()),0)>=0;return out;}
 bool file(const std::filesystem::path& path){
  auto h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
  if(h==INVALID_HANDLE_VALUE){ok=false;return false;}
  BY_HANDLE_FILE_INFORMATION before{},after{};
  if(!GetFileInformationByHandle(h,&before)){CloseHandle(h);ok=false;return false;}
  std::array<unsigned char,65536> block{};DWORD got=0;
  while(ok){if(!ReadFile(h,block.data(),DWORD(block.size()),&got,nullptr)){ok=false;break;}if(!got)break;add(block.data(),got);}
  if(!GetFileInformationByHandle(h,&after)||before.nFileSizeHigh!=after.nFileSizeHigh||before.nFileSizeLow!=after.nFileSizeLow||
     CompareFileTime(&before.ftLastWriteTime,&after.ftLastWriteTime)!=0)ok=false;
  CloseHandle(h);return ok;
 }
};
// Conservative first-test fingerprint: all files under Mods and ShaderFixes,
// active loader/config files, executable and the exact experiment DLL.
// It can reject cosmetic differences; it does not promise map compatibility.
inline bool fingerprint(const std::filesystem::path& game,const std::filesystem::path& dll,std::array<uint8_t,32>& output,FILE* log,bool include_graphics=true){
 namespace fs=std::filesystem;std::vector<fs::path> paths;std::error_code ec;
 for(auto name:{L"Mods",L"ShaderFixes"}){
  if(!include_graphics)break;
  auto dir=game/name;if(!fs::exists(dir,ec)){if(ec)return false;continue;}
  if(GetFileAttributesW(dir.c_str())&FILE_ATTRIBUTE_REPARSE_POINT)return false;
  fs::recursive_directory_iterator it(dir,fs::directory_options::none,ec),end;if(ec)return false;
  for(;it!=end;it.increment(ec)){
   if(ec)return false;const auto path=it->path();auto attr=GetFileAttributesW(path.c_str());
   if(attr==INVALID_FILE_ATTRIBUTES||attr&FILE_ATTRIBUTE_REPARSE_POINT)return false;
   if(it->is_regular_file(ec)){
    if(ec)return false;auto name=path.filename().wstring(),extension=path.extension().wstring();
    std::transform(name.begin(),name.end(),name.begin(),[](wchar_t c){return wchar_t(towlower(c));});
    std::transform(extension.begin(),extension.end(),extension.begin(),[](wchar_t c){return wchar_t(towlower(c));});
    if(extension==L".log"||extension==L".ndjson"||extension==L".tmp"||extension==L".bak"||name==L"desktop.ini"||
       name.find(L"-state.json")!=std::wstring::npos||name.find(L"-status.json")!=std::wstring::npos)continue;
    paths.push_back(path);
   }
  }
  if(ec)return false;
 }
 for(auto name:{L"nioh2.exe",L"d3dx.ini",L"dxgi.dll",L"d3d11.dll",L"dinput8.dll"}){
  if(!include_graphics&&std::wstring(name)!=L"nioh2.exe")continue;
  auto path=game/name;if(fs::exists(path,ec))paths.push_back(path);else if(ec)return false;
 }
 std::sort(paths.begin(),paths.end(),[&](const fs::path& a,const fs::path& b){return a.lexically_relative(game).generic_u8string()<b.lexically_relative(game).generic_u8string();});
 Sha256 overall;const char format[]="EndlessDepths-Coop-Probe-1\n";overall.add(format,sizeof(format)-1);
 Sha256 binary;if(!binary.file(dll))return false;auto digest=binary.finish();if(!binary.ok)return false;overall.add(digest.data(),digest.size());
 for(const auto& path:paths){
  auto relative=path.lexically_relative(game).generic_u8string();
  Sha256 file;if(!file.file(path))return false;auto value=file.finish();if(!file.ok)return false;
  overall.add(relative.data(),relative.size());const unsigned char zero=0;overall.add(&zero,1);overall.add(value.data(),value.size());
  if(log){std::fprintf(log,"{\"event\":\"compat_file\",\"hash\":\"");for(auto byte:value)std::fprintf(log,"%02x",byte);std::fprintf(log,"\",\"path_utf8_hex\":\"");for(unsigned char byte:relative)std::fprintf(log,"%02x",byte);std::fprintf(log,"\"}\n");}
 }
 output=overall.finish();return overall.ok;
}
}
