#define WIN32_LEAN_AND_MEAN
#include "EndlessDepthsLoader.h"
#include <cstdint>
#include <cstdio>
#include <cwchar>

static_assert(sizeof(void*) == 8, "Use an x64 Windows target");

namespace endless_depths {
namespace {
constexpr DWORD path_capacity = 32768;

// The host loader can live outside the game directory. Resolve from nioh2.exe.
bool local_path(wchar_t* destination, const wchar_t* relative) {
    const DWORD len = GetModuleFileNameW(nullptr, destination, path_capacity);
    if (!len || len >= path_capacity) return false;
    auto* slash = wcsrchr(destination, L'\\');
    if (!slash) return false;
    const size_t prefix = size_t(slash + 1 - destination);
    const size_t count = wcslen(relative);
    if (prefix + count >= path_capacity) return false;
    wmemcpy(destination + prefix, relative, count + 1);
    return true;
}

void log_line(const char* message, DWORD error = 0) {
    char line[320];
    std::snprintf(line, sizeof(line), "[EndlessDepths] %s (code=%lu)\n", message, error);
    OutputDebugStringA(line);
}

// Preserve the original wait conditions and runtime loading sequence.
#include "../Source/autoload.hpp"

bool supported_host() {
    wchar_t path[path_capacity];
    const DWORD len = GetModuleFileNameW(nullptr, path, path_capacity);
    if (!len || len >= path_capacity) return false;
    const auto* slash = wcsrchr(path, L'\\');
    if (!slash || _wcsicmp(slash + 1, L"nioh2.exe") != 0) return false;

    // Fast guard for the supplied Steam 1.28.08 build. The installer still
    // verifies the full game file hash before installing game-specific code.
    const auto* base = reinterpret_cast<const unsigned char*>(GetModuleHandleW(nullptr));
    if (!base) return false;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0) return false;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    return nt->Signature == IMAGE_NT_SIGNATURE &&
           nt->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
           nt->FileHeader.TimeDateStamp == 0x63878b94 &&
           nt->OptionalHeader.SizeOfImage == 0x034d9000;
}

bool enabled_in_config(wchar_t* path) {
    return local_path(path, L"EndlessDepths\\Build\\Autoload.ini") &&
           GetPrivateProfileIntW(L"Autoload", L"Enabled", 0, path) != 0;
}

bool valid_runtime(const wchar_t* config) {
    wchar_t path[path_capacity];
    wchar_t name[128]{};
    GetPrivateProfileStringW(L"Autoload", L"Runtime", L"", name, 128, config);
    // This example supports the two releases using the published runtime name.
    if (_wcsicmp(name, L"EndlessRuntime.dll") != 0) return false;
    if (!local_path(path, L"EndlessDepths\\Build\\EndlessRuntime.dll")) return false;
    auto attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}
} // namespace

DWORD WINAPI LoadOnWorker(void*) {
    if (!supported_host()) return unsupported_host;
    static volatile LONG started = 0;
    if (InterlockedCompareExchange(&started, 1, 0) != 0) return already_started;
    wchar_t path[path_capacity];
    if (!enabled_in_config(path)) return disabled_or_missing;
    if (!valid_runtime(path)) return invalid_runtime;
    if (GetModuleHandleW(L"EndlessRuntime.dll")) return already_started;

    load_endless_depths(nullptr);
    if (local_path(path, L"EndlessDepths\\Build\\EndlessRuntime.dll") && GetModuleHandleW(path))
        return module_present;
    return load_failed;
}
} // namespace endless_depths
