#pragma once

// 配置：%APPDATA%\RainMem\config.json

#include <string>

struct Config {
    // 自动清理两个维度，各管各的，可以同时开：
    // intervalMinutes = 0 表示不定时；thresholdOn = 占用超过 threshold 时清
    bool intervalOn = false;     // 定时清理开关
    int intervalMinutes = 15;    // 定时清理间隔（分钟）
    bool thresholdOn = false;    // 占用阈值清理开关
    int threshold = 80;
    bool autostart = true;
    // 手动启动时自动抬权重启一次（UAC 一次），否则清理只能做一半
    bool autoElevate = true;

    void Load();
    void Save() const;
};

namespace AppPaths {
std::wstring Dir();
std::wstring ConfigFile();
std::wstring LogFile();
std::wstring ExePath();
}  // namespace AppPaths

namespace AutoStart {
// 自启走计划任务（ONLOGON + 最高权限），登录即提权，不弹 UAC；
// 旧的 HKCU Run 键只做清理，不再使用——它启动出来的进程没有权限清理工作集和备用列表。
bool IsEnabled();
bool SetEnabled(bool enabled);      // 建/删计划任务，需要管理员权限
bool TaskPointsToCurrentExe();      // 计划任务指向的是不是当前这份 exe
}  // namespace AutoStart