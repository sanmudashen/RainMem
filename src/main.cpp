#include "pch.h"

#include "app/App.h"
#include "core/Log.h"

#include <string>
#include <vector>

namespace {

std::vector<std::wstring> SplitArgs() {
    std::vector<std::wstring> args;
    std::wstring current;
    bool inQuote = false;
    for (const wchar_t* p = GetCommandLineW(); *p; ++p) {
        if (*p == L'"') {
            inQuote = !inQuote;
            continue;
        }
        if (!inQuote && (*p == L' ' || *p == L'\t')) {
            if (!current.empty()) {
                args.push_back(current);
                current.clear();
            }
            continue;
        }
        current.push_back(*p);
    }
    if (!current.empty()) args.push_back(current);
    return args;
}

bool HasArg(const std::vector<std::wstring>& args, const wchar_t* name) {
    for (const auto& arg : args) {
        if (_wcsicmp(arg.c_str(), name) == 0) return true;
    }
    return false;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);

    const auto args = SplitArgs();
    const bool elevatedCopy = HasArg(args, L"--elevated");
    const bool installAutostart = HasArg(args, L"--install-autostart");
    const bool removeAutostart = HasArg(args, L"--remove-autostart");

    Log::Init();

    // 提权小工：只建/删计划任务，干完就退，不建窗口、不碰托盘
    if (installAutostart || removeAutostart) {
        const bool ok = AutoStart::SetEnabled(installAutostart);
        LOG(L"提权自启设置 %s -> %d", installAutostart ? L"开启" : L"关闭", ok ? 1 : 0);
        return ok ? 0 : 2;
    }

    // 自检：提权跑一次完整清理，把每一步结果写进日志，用来验收权限链路
    if (HasArg(args, L"--selftest")) {
        const auto result = memx::Clean(memx::kAll);
        LOG(L"自检清理 ok=%d 失败步骤=%d 释放=%llu 字节", result.ok ? 1 : 0, result.failedSteps,
            result.freedBytes);
        return result.ok ? 0 : 3;
    }

    // 单实例分两层：提权实例占 ElevatedMutex；普通实例先探这个，再占 SingleInstanceMutex。
    // 提权实例不占 SingleInstanceMutex，否则父进程还没退、子进程就被自己挡在门外。
    HANDLE singleMutex = nullptr;
    HANDLE elevatedMutex = nullptr;
    if (elevatedCopy) {
        elevatedMutex = CreateMutexW(nullptr, TRUE, L"Local\\RainMemElevatedMutex");
        if (elevatedMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(elevatedMutex);
            return 0;  // 已经有一个提权实例在托盘里
        }
    } else {
        HANDLE probe = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\RainMemElevatedMutex");
        if (probe) {
            CloseHandle(probe);
            return 0;  // 提权实例在跑，别再造一个普通权限的出来抢托盘
        }
        singleMutex = CreateMutexW(nullptr, TRUE, L"Local\\RainMemSingleInstanceMutex");
        if (singleMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(singleMutex);
            return 0;  // 已经有实例在托盘里，安静退出
        }
    }

    // 普通权限跑起来就是个半成品：工作集和备用列表全都是 0xC0000061。
    // 所以默认自己抬权重启一次，用户点了「否」就老实降级，不反复弹。
    Config bootCfg;
    bootCfg.Load();
    if (!elevatedCopy && bootCfg.autoElevate && !memx::IsElevated()) {
        const std::wstring exe = AppPaths::ExePath();
        const HINSTANCE result = ShellExecuteW(nullptr, L"runas", exe.c_str(), L"--elevated", nullptr,
                                               SW_SHOWNORMAL);
        const INT_PTR code = reinterpret_cast<INT_PTR>(result);
        LOG(L"启动自动提权 -> %lld", static_cast<long long>(code));
        if (code > 32) return 0;
    }

    const HRESULT ole = OleInitialize(nullptr);
    if (FAILED(ole)) {
        try {
            winrt::init_apartment(winrt::apartment_type::single_threaded);
        } catch (...) {
        }
    }

    int code = 0;
    try {
        App app;
        code = app.Run(hInst);
    } catch (const winrt::hresult_error& e) {
        MessageBoxW(nullptr, e.message().c_str(), L"RainMem 启动失败", MB_ICONERROR | MB_OK);
        code = 1;
    } catch (const std::exception& e) {
        MessageBoxA(nullptr, e.what(), "RainMem 启动失败", MB_ICONERROR | MB_OK);
        code = 1;
    }

    if (SUCCEEDED(ole)) OleUninitialize();
    if (singleMutex) CloseHandle(singleMutex);
    if (elevatedMutex) CloseHandle(elevatedMutex);
    return code;
}