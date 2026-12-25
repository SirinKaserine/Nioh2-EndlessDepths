#pragma once
#include <windows.h>

// Host-side integration for Windows x64. These helpers are part of this SDK,
// not entry points exported by EndlessRuntime.dll.
namespace endless_depths {
enum WorkerResult : DWORD {
    module_present = 0,     // Mapped only. Runtime initialization is asynchronous.
    unsupported_host = 1,
    already_started = 2,
    disabled_or_missing = 3,
    invalid_runtime = 4,
    load_failed = 5
};

// Schedule once on a dedicated thread after your loader leaves DllMain.
// The caller must keep the hosting DLL loaded for the life of the game.
DWORD WINAPI LoadOnWorker(void* unused);

using LoaderVersion = DWORD (WINAPI*)(); // "EndlessLoaderVersion" on the reference proxy
using ApplySetting = int (WINAPI*)(const char* key, int value);
using MapReloadAllowed = BOOL (WINAPI*)();

struct MenuApi {
    ApplySetting apply_setting = nullptr;
    MapReloadAllowed map_reload_allowed = nullptr;
};

// Optional exports on the runtime, present in 1.2.0-preview.1.
// Resolve from an already loaded module. Do not call them from a worker.
inline MenuApi QueryMenuApi(HMODULE runtime) {
    if (!runtime) return {};
    return {
        reinterpret_cast<ApplySetting>(GetProcAddress(runtime, "NMF_ApplySetting")),
        reinterpret_cast<MapReloadAllowed>(GetProcAddress(runtime, "NMF_MapReloadAllowed"))
    };
}
} // namespace endless_depths
