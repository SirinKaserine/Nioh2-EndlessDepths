#pragma once
#include <windows.h>

// Return 1 only when the setting now applies. Return 0 to retain the prior
// value. The framework invokes this callback on the game's menu thread.
// Do not wait for another frame or invoke menu rendering inside this call.
typedef int (WINAPI *NMF_Apply)(const char* key, int value);
typedef BOOL (WINAPI *NMF_Register)(const char* id, NMF_Apply callback);

inline bool NMF_Bind(const char* id,NMF_Apply apply) {
    HMODULE module=GetModuleHandleW(L"NiohModMenu.asi");
    if (!module) return false;
    auto bind=reinterpret_cast<NMF_Register>(GetProcAddress(module,"NMF_RegisterApply"));
    return bind && bind(id,apply);
}
