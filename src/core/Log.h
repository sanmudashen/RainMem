#pragma once

// 极简日志：%LOCALAPPDATA%\RainMem\raimmem.log，追加写，超过 512KB 轮转一次。
namespace Log {
void Init();
void Write(const wchar_t* fmt, ...);
}  // namespace Log

#define LOG(...) ::Log::Write(__VA_ARGS__)