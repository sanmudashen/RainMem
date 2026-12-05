#include "pch.h"

#include "core/Log.h"

namespace {

std::mutex g_mutex;
std::wstring g_path;

std::wstring LogDir() {
    wchar_t buf[MAX_PATH * 2]{};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", buf, ARRAYSIZE(buf)) == 0) return L".";
    return std::wstring(buf) + L"\\RainMem";
}

}  // namespace

namespace Log {

void Init() {
    std::lock_guard<std::mutex> lock(g_mutex);
    const std::wstring dir = LogDir();
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    g_path = dir + L"\\raimmem.log";

    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExW(g_path.c_str(), GetFileExInfoStandard, &fad)) {
        LARGE_INTEGER size{};
        size.LowPart = fad.nFileSizeLow;
        size.HighPart = static_cast<LONG>(fad.nFileSizeHigh);
        if (size.QuadPart > 512 * 1024) DeleteFileW(g_path.c_str());
    }
}

void Write(const wchar_t* fmt, ...) {
    if (!fmt) return;
    wchar_t body[2048]{};
    va_list args;
    va_start(args, fmt);
    _vsnwprintf_s(body, ARRAYSIZE(body), _TRUNCATE, fmt, args);
    va_end(args);

    SYSTEMTIME st{};
    GetLocalTime(&st);

    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_path.empty()) return;
    FILE* f = nullptr;
    if (_wfopen_s(&f, g_path.c_str(), L"a, ccs=UTF-8") != 0 || !f) return;
    fwprintf(f, L"[%02u:%02u:%02u.%03u] %s\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, body);
    fclose(f);
}

}  // namespace Log