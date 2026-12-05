#include "pch.h"

#include "core/Log.h"
#include "mem/MemInfo.h"

namespace {

// ---- 未文档化但二十年稳定：SystemMemoryListInformation = 80 ----
constexpr int kSystemMemoryListInformation = 80;
constexpr int kMemoryEmptyWorkingSets = 2;
constexpr int kMemoryFlushModifiedList = 3;
constexpr int kMemoryPurgeStandbyList = 4;
constexpr int kMemoryPurgeLowPriorityStandbyList = 5;

struct SystemMemoryListInformation {
    SIZE_T zeroPageCount;
    SIZE_T freePageCount;
    SIZE_T modifiedPageCount;
    SIZE_T modifiedNoWritePageCount;
    SIZE_T badPageCount;
    SIZE_T pageCountByPriority[8];
    SIZE_T repurposedPagesByPriority[8];
    SIZE_T modifiedPageCountPageFile;
};

using NtSetSystemInformationFn = LONG(NTAPI*)(int, PVOID, ULONG);
using NtQuerySystemInformationFn = LONG(NTAPI*)(int, PVOID, ULONG, PULONG);

NtSetSystemInformationFn NtSet() {
    static NtSetSystemInformationFn fn = reinterpret_cast<NtSetSystemInformationFn>(
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtSetSystemInformation"));
    return fn;
}

NtQuerySystemInformationFn NtQuery() {
    static NtQuerySystemInformationFn fn = reinterpret_cast<NtQuerySystemInformationFn>(
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation"));
    return fn;
}

bool EnableOnePrivilege(HANDLE token, const wchar_t* name) {
    TOKEN_PRIVILEGES tp{};
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    if (!LookupPrivilegeValueW(nullptr, name, &tp.Privileges[0].Luid)) return false;
    SetLastError(ERROR_SUCCESS);
    AdjustTokenPrivileges(token, FALSE, &tp, sizeof(tp), nullptr, nullptr);
    return GetLastError() == ERROR_SUCCESS;
}

unsigned long long StandbyBytes(SIZE_T pageSize) {
    SystemMemoryListInformation info{};
    ULONG returned = 0;
    const auto query = NtQuery();
    if (!query) return 0;
    if (query(kSystemMemoryListInformation, &info, sizeof(info), &returned) < 0) return 0;
    unsigned long long pages = 0;
    for (SIZE_T count : info.pageCountByPriority) pages += count;
    return pages * pageSize;
}

}  // namespace

namespace memx {

void EnablePrivileges() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) return;
    EnableOnePrivilege(token, L"SeProfileSingleProcessPrivilege");
    EnableOnePrivilege(token, L"SeIncreaseQuotaPrivilege");
    CloseHandle(token);
}

bool IsElevated() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    TOKEN_ELEVATION elevation{};
    DWORD size = sizeof(elevation);
    const bool ok = GetTokenInformation(token, TokenElevation, &elevation, size, &size) != FALSE;
    CloseHandle(token);
    return ok && elevation.TokenIsElevated != 0;
}

Snapshot Take() {
    Snapshot s;
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        s.totalPhys = ms.ullTotalPhys;
        s.availPhys = ms.ullAvailPhys;
        s.usedPhys = ms.ullTotalPhys - ms.ullAvailPhys;
        s.percent = ms.dwMemoryLoad;
        s.commitTotal = ms.ullTotalPageFile > ms.ullAvailPageFile ? ms.ullTotalPageFile - ms.ullAvailPageFile : 0;
        s.commitLimit = ms.ullTotalPageFile;
    }

    PERFORMANCE_INFORMATION pi{};
    pi.cb = sizeof(pi);
    if (GetPerformanceInfo(&pi, sizeof(pi))) {
        s.systemCache = static_cast<unsigned long long>(pi.SystemCache) * pi.PageSize;
        s.commitTotal = static_cast<unsigned long long>(pi.CommitTotal) * pi.PageSize;
        s.commitLimit = static_cast<unsigned long long>(pi.CommitLimit) * pi.PageSize;
        if (s.availPhys == 0) {
            s.availPhys = static_cast<unsigned long long>(pi.PhysicalAvailable) * pi.PageSize;
            s.totalPhys = static_cast<unsigned long long>(pi.PhysicalTotal) * pi.PageSize;
            s.usedPhys = s.totalPhys - s.availPhys;
            s.percent = s.totalPhys ? static_cast<unsigned>(s.usedPhys * 100 / s.totalPhys) : 0;
        }
    }

    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    s.standby = StandbyBytes(si.dwPageSize);
    return s;
}

CleanResult Clean(unsigned mask) {
    CleanResult r;
    // 任何入口（托盘、热键、自检、定时）都必须先把特权打开，否则必吃 STATUS_PRIVILEGE_NOT_HELD
    EnablePrivileges();
    const Snapshot before = Take();
    r.availBefore = before.availPhys;
    r.needAdmin = !IsElevated();

    struct Step {
        const wchar_t* name;
        bool run;
    };

    ULONG cmd = 0;
    const auto set = NtSet();
    auto push = [&](int command, const wchar_t* label) {
        cmd = static_cast<ULONG>(command);
        const LONG status = set ? set(kSystemMemoryListInformation, &cmd, sizeof(cmd)) : -1;
        if (status < 0) {
            ++r.failedSteps;
            LOG(L"清理步骤失败 %s status=0x%08X", label, static_cast<unsigned>(status));
        } else {
            LOG(L"清理步骤完成 %s", label);
        }
    };

    if (mask & kWorkingSets) push(kMemoryEmptyWorkingSets, L"空工作集");
    if (mask & kModified) push(kMemoryFlushModifiedList, L"冲刷修改页");
    if (mask & kStandby) {
        push(kMemoryPurgeStandbyList, L"清空备用列表");
        push(kMemoryPurgeLowPriorityStandbyList, L"清空低优先级备用列表");
    }

    if (mask & kFileCache) {
        // (SIZE_T)-1 表示保持上下限不变，只把文件缓存冲刷掉
        if (SetSystemFileCacheSize(static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1), 0)) {
            LOG(L"清理步骤完成 文件缓存");
        } else {
            ++r.failedSteps;
            LOG(L"清理步骤失败 文件缓存 err=%lu", GetLastError());
        }
    }

    const Snapshot after = Take();
    r.availAfter = after.availPhys;
    r.freedBytes = after.availPhys > before.availPhys ? after.availPhys - before.availPhys : 0;
    r.ok = r.failedSteps == 0;
    return r;
}

}  // namespace memx