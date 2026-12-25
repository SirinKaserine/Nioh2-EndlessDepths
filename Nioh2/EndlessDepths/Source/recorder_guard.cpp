// Loaded ONLY by the separate recorder process. Reject software video encoders
// before any game frame is encoded; never patch the game or its graphics API.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mftransform.h>
#include "../../SirinWeaponBag/Tools/minhook-1.3.4/include/MinHook.h"
static volatile LONG hardware=0;
static wchar_t encoder_name[256]{};
using CreateWriter=HRESULT(WINAPI*)(IMFMediaSink*,IMFAttributes*,IMFSinkWriter**);
using BeginWriter=HRESULT(STDMETHODCALLTYPE*)(IMFSinkWriter*);
static CreateWriter original_create;
static BeginWriter original_begin;
static void* begin_target=nullptr;
static HRESULT STDMETHODCALLTYPE begin_writer(IMFSinkWriter* writer){
 InterlockedExchange(&hardware,0);encoder_name[0]=0;
 auto hr=original_begin(writer);if(FAILED(hr))return hr;
 IMFSinkWriterEx* ex=nullptr;
 if(SUCCEEDED(writer->QueryInterface(__uuidof(IMFSinkWriterEx),(void**)&ex))){
  // Our recorder adds video first, followed by audio. Audio AAC encoding is
  // expected to be CPU based and must not be confused with the video encoder.
  for(DWORD i=0;i<16;++i){GUID category{};IMFTransform* transform=nullptr;
   if(FAILED(ex->GetTransformForStream(0,i,&category,&transform)))break;
   if(category==MFT_CATEGORY_VIDEO_ENCODER){IMFAttributes* attrs=nullptr;
    if(SUCCEEDED(transform->GetAttributes(&attrs))){UINT32 length=0;
     if(SUCCEEDED(attrs->GetStringLength(MFT_ENUM_HARDWARE_URL_Attribute,&length))&&length){
      InterlockedExchange(&hardware,1);
      attrs->GetString(MFT_FRIENDLY_NAME_Attribute,encoder_name,256,&length);
     }
     attrs->Release();
    }
   }
   transform->Release();
  }
  ex->Release();
 }
 if(!hardware){InterlockedExchange(&hardware,-1);return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);}
 return hr;
}
static HRESULT WINAPI create_writer(IMFMediaSink* sink,IMFAttributes* attrs,IMFSinkWriter** writer){
 auto hr=original_create(sink,attrs,writer);if(FAILED(hr)||!writer||!*writer)return hr;
 auto address=(*reinterpret_cast<void***>(*writer))[5]; // IMFSinkWriter::BeginWriting
 if(!begin_target){
  if(MH_CreateHook(address,(void*)&begin_writer,(void**)&original_begin)!=MH_OK||MH_EnableHook(address)!=MH_OK){(*writer)->Release();*writer=nullptr;return E_FAIL;}
  begin_target=address;
 }else if(address!=begin_target){(*writer)->Release();*writer=nullptr;return E_FAIL;}
 return hr;
}
extern "C" __declspec(dllexport) int RecorderGuardStart(){
 static bool ready=false;if(ready)return 1;
 auto library=LoadLibraryW(L"mfreadwrite.dll");if(!library)return 0;
 auto function=GetProcAddress(library,"MFCreateSinkWriterFromMediaSink");
 if(!function||MH_Initialize()!=MH_OK||MH_CreateHook((void*)function,(void*)&create_writer,(void**)&original_create)!=MH_OK||MH_EnableHook((void*)function)!=MH_OK)return 0;
 ready=true;return 1;
}
extern "C" __declspec(dllexport) int RecorderHardware(){return hardware;}
extern "C" __declspec(dllexport) const wchar_t* RecorderEncoderName(){return encoder_name;}
