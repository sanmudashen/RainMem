#pragma once

// 内存快照与清理。清理走 NtSetSystemInformation(SystemMemoryListInformation)，
// 与 Mem Reduct / RAMMap 同一套系统接口，不是自己 pretend。

namespace memx {

enum CleanMask : unsigned {
    kWorkingSets = 1u << 0,  // 清空所有进程工作集
    kModified = 1u << 1,     // 冲刷已修改页表
    kStandby = 1u << 2,      // 清空备用列表（含低优先级）
    kFileCache = 1u << 3,    // 冲刷系统文件缓存
    kAll = kWorkingSets | kModified | kStandby,
};

struct Snapshot {
    unsigned long long totalPhys = 0;
    unsigned long long availPhys = 0;
    unsigned long long usedPhys = 0;
    unsigned long long standby = 0;
    unsigned long long systemCache = 0;
    unsigned long long commitTotal = 0;
    unsigned long long commitLimit = 0;
    unsigned percent = 0;  // 0..100，物理内存占用

    double UsedGB() const { return usedPhys / 1073741824.0; }
    double TotalGB() const { return totalPhys / 1073741824.0; }
    double AvailGB() const { return availPhys / 1073741824.0; }
};

struct CleanResult {
    bool ok = true;
    bool needAdmin = false;
    unsigned failedSteps = 0;
    unsigned long long freedBytes = 0;
    unsigned long long availBefore = 0;
    unsigned long long availAfter = 0;
};

Snapshot Take();
CleanResult Clean(unsigned mask);
bool IsElevated();
void EnablePrivileges();

}  // namespace memx