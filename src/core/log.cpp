#include "core/log.h"

#include "version.h"

#include <windows.h>

#include <cstdio>

namespace hff {

namespace {

std::wstring g_logPath;

} // namespace

void OpenLog(const std::wstring& path) {
    FILE* file{};
    if (path.empty() || _wfopen_s(&file, path.c_str(), L"w") != 0 || !file) {
        return;
    }
    std::fprintf(file, "%s v%s\n", PLUGIN_NAME, PLUGIN_VERSION);
    std::fclose(file);
    g_logPath = path;
}

void Log(const char* message) {
    if (g_logPath.empty()) {
        return;
    }

    FILE* file{};
    if (_wfopen_s(&file, g_logPath.c_str(), L"a") == 0 && file) {
        SYSTEMTIME time{};
        GetLocalTime(&time);
        std::fprintf(file, "[%02u:%02u:%02u] %s\n", time.wHour, time.wMinute,
                     time.wSecond, message);
        std::fclose(file);
    }
}

} // namespace hff
