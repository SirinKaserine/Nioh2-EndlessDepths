#include "../Adapter/EndlessDepthsLoader.h"
#include <cstdio>
#include <cstring>

// Stand-ins for the two optional exports. No game or runtime is loaded here.
extern "C" __declspec(dllexport) int WINAPI NMF_ApplySetting(const char* key, int value) {
    return key && std::strcmp(key, "Enabled") == 0 && (value == 0 || value == 1) ? 1 : 0;
}
extern "C" __declspec(dllexport) BOOL WINAPI NMF_MapReloadAllowed() {
    return TRUE;
}

int main() {
    using namespace endless_depths;
    if (LoadOnWorker(nullptr) != unsupported_host) return 1;
    if (GetModuleHandleW(L"EndlessRuntime.dll")) return 2;
    const auto absent = QueryMenuApi(GetModuleHandleW(L"kernel32.dll"));
    if (absent.apply_setting || absent.map_reload_allowed) return 3;
    const auto api = QueryMenuApi(GetModuleHandleW(nullptr));
    if (!api.apply_setting || !api.map_reload_allowed) return 4;
    if (api.apply_setting("Enabled", 1) != 1 || api.apply_setting("Counter", 1) != 0) return 5;
    if (!api.map_reload_allowed()) return 6;
    std::puts("PASS adapter host guard and optional export binding (test doubles)");
    return 0;
}
