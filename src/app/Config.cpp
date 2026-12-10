#include "pch.h"

#include "app/Config.h"
#include "core/Log.h"

#include <sddl.h>
#include <vector>

namespace {

std::string ReadAll(const std::wstring& path) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) return {};
    std::string data;
    char buffer[4096];
    size_t read = 0;
    while ((read = fread(buffer, 1, sizeof(buffer), f)) > 0) data.append(buffer, read);
    fclose(f);
    return data;
}

int ReadInt(const std::string& json, const char* key, int fallback) {
    const std::string needle = std::string("\"") + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return fallback;
    pos = json.find(':', pos);
    if (pos == std::string::npos) return fallback;
    return std::atoi(json.c_str() + pos + 1);
}

bool ReadBool(const std::string& json, const char* key, bool fallback) {
    const std::string needle = std::string("\"") + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return fallback;
    pos = json.find(':', pos);
    if (pos == std::string::npos) return fallback;
    const char* p = json.c_str() + pos + 1;
    while (*p == ' ' || *p == '\t') ++p;
    if (strncmp(p, "true", 4) == 0) return true;
    if (strncmp(p, "false", 5) == 0) return false;
    return fallback;
}

constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValue[] = L"RainMem";

}  // namespace

namespace AppPaths {

std::wstring Dir() {
    wchar_t buf[MAX_PATH * 2]{};
    if (GetEnvironmentVariableW(L"APPDATA", buf, ARRAYSIZE(buf)) == 0) return L".";
    return std::wstring(buf) + L"\\RainMem";
}

std::wstring ConfigFile() { return Dir() + L"\\config.json"; }

std::wstring LogFile() {
    wchar_t buf[MAX_PATH * 2]{};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", buf, ARRAYSIZE(buf)) == 0) return L".";
    return std::wstring(buf) + L"\\RainMem\\raimmem.log";
}

std::wstring ExePath() {
    wchar_t buf[MAX_PATH * 2]{};
    GetModuleFileNameW(nullptr, buf, ARRAYSIZE(buf));
    return buf;
}

}  // namespace AppPaths

void Config::Load() {
    const std::string json = ReadAll(AppPaths::ConfigFile());
    if (json.empty()) {
        LOG(L"没有配置文件，使用默认值");
        return;
    }
    // 老配置只有一个 autoMode（0–5 单选），读进来折算成两个维度
    const int legacy = std::clamp(ReadInt(json, "autoMode", -1), -1, 5);
    if (legacy == 5) {
        thresholdOn = true;
    } else if (legacy >= 1 && legacy <= 4) {
        static const int kLegacyMinutes[] = {0, 5, 15, 30, 60};
        intervalMinutes = kLegacyMinutes[legacy];
    }
    intervalMinutes = std::clamp(ReadInt(json, "intervalMinutes", intervalMinutes), 1, 1440);
    intervalOn = ReadBool(json, "intervalOn", intervalMinutes > 0);
    if (legacy >= 1 && legacy <= 4) intervalOn = true;
    thresholdOn = ReadBool(json, "thresholdClean", thresholdOn);
    threshold = std::clamp(ReadInt(json, "threshold", threshold), 50, 95);
    autostart = ReadBool(json, "autostart", autostart);
    autoElevate = ReadBool(json, "autoElevate", autoElevate);
}

void Config::Save() const {
    SHCreateDirectoryExW(nullptr, AppPaths::Dir().c_str(), nullptr);
    FILE* f = nullptr;
    if (_wfopen_s(&f, AppPaths::ConfigFile().c_str(), L"wb") != 0 || !f) return;
    fprintf(f,
            "{\n"
            "  \"intervalOn\": %s,\n"
            "  \"intervalMinutes\": %d,\n"
            "  \"thresholdClean\": %s,\n"
            "  \"threshold\": %d,\n"
            "  \"autostart\": %s,\n"
            "  \"autoElevate\": %s\n"
            "}\n",
            intervalOn ? "true" : "false", intervalMinutes, thresholdOn ? "true" : "false", threshold,
            autostart ? "true" : "false",
            autoElevate ? "true" : "false");
    fclose(f);
}

namespace {

constexpr wchar_t kTaskName[] = L"RainMem";
constexpr wchar_t kOwnKey[] = L"Software\\RainMem";
constexpr wchar_t kTaskExeValue[] = L"TaskExe";

bool RunHidden(const std::wstring& cmdline, DWORD& exitCode) {
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::wstring mutableCmd = cmdline;
    if (!CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si,
                        &pi)) {
        exitCode = GetLastError();
        return false;
    }
    WaitForSingleObject(pi.hProcess, 20000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    exitCode = code;
    return true;
}

void WriteOwnString(const wchar_t* name, const std::wstring& value) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kOwnKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) !=
        ERROR_SUCCESS) {
        return;
    }
    RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                   static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
}

bool ReadOwnString(const wchar_t* name, std::wstring& out) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kOwnKey, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    wchar_t buffer[MAX_PATH * 2]{};
    DWORD size = sizeof(buffer);
    DWORD type = 0;
    const LSTATUS st = RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<LPBYTE>(buffer), &size);
    RegCloseKey(key);
    if (st != ERROR_SUCCESS || type != REG_SZ) return false;
    out = buffer;
    return true;
}

void DeleteRunValue() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return;
    RegDeleteValueW(key, kRunValue);
    RegCloseKey(key);
}

std::wstring CurrentUserSid() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return L"";
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    std::vector<BYTE> buffer(size);
    std::wstring sid;
    if (size > 0 && GetTokenInformation(token, TokenUser, buffer.data(), size, &size)) {
        auto* user = reinterpret_cast<TOKEN_USER*>(buffer.data());
        LPWSTR text = nullptr;
        if (ConvertSidToStringSidW(user->User.Sid, &text)) {
            sid = text;
            LocalFree(text);
        }
    }
    CloseHandle(token);
    return sid;
}

std::wstring XmlEscape(const std::wstring& in) {
    std::wstring out;
    out.reserve(in.size());
    for (wchar_t c : in) {
        switch (c) {
            case L'&': out += L"&amp;"; break;
            case L'<': out += L"&lt;"; break;
            case L'>': out += L"&gt;"; break;
            default: out.push_back(c);
        }
    }
    return out;
}

// 用 XML 建任务而不是纯命令行：schtasks 默认会给任务加上「用电池就不启动」「3 天超时杀掉」这些坑
std::wstring BuildTaskXml() {
    const std::wstring exe = XmlEscape(AppPaths::ExePath());
    const std::wstring sid = CurrentUserSid();
    std::wstring xml =
        L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>\n"
        L"<Task version=\"1.4\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\n"
        L"  <RegistrationInfo><Description>RainMem 内存清理（登录提权自启）</Description><URI>\\RainMem</URI></RegistrationInfo>\n"
        L"  <Triggers><LogonTrigger><Enabled>true</Enabled><Delay>PT0M20S</Delay></LogonTrigger></Triggers>\n"
        L"  <Principals><Principal id=\"Author\"><UserId>";
    xml += sid.empty() ? L"RAINSPC\\Rain" : sid;
    xml +=
        L"</UserId><LogonType>InteractiveToken</LogonType><RunLevel>HighestAvailable</RunLevel></Principal></Principals>\n"
        L"  <Settings>\n"
        L"    <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>\n"
        L"    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>\n"
        L"    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>\n"
        L"    <AllowHardTerminate>true</AllowHardTerminate>\n"
        L"    <StartWhenAvailable>true</StartWhenAvailable>\n"
        L"    <RunOnlyIfNetworkAvailable>false</RunOnlyIfNetworkAvailable>\n"
        L"    <IdleSettings><StopOnIdleEnd>false</StopOnIdleEnd><RestartOnIdle>false</RestartOnIdle></IdleSettings>\n"
        L"    <AllowStartOnDemand>true</AllowStartOnDemand>\n"
        L"    <Enabled>true</Enabled><Hidden>false</Hidden><RunOnlyIfIdle>false</RunOnlyIfIdle><WakeToRun>false</WakeToRun>\n"
        L"    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit><Priority>7</Priority>\n"
        L"  </Settings>\n"
        L"  <Actions Context=\"Author\"><Exec><Command>";
    xml += exe;
    xml += L"</Command><Arguments>--autostart</Arguments></Exec></Actions>\n</Task>\n";
    return xml;
}

bool WriteUtf16File(const std::wstring& path, const std::wstring& text) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"wb") != 0 || !f) return false;
    const unsigned short bom = 0xFEFF;
    fwrite(&bom, sizeof(bom), 1, f);
    fwrite(text.c_str(), sizeof(wchar_t), text.size(), f);
    fclose(f);
    return true;
}

}  // namespace

namespace AutoStart {

bool IsEnabled() {
    DWORD code = 1;
    if (!RunHidden(L"schtasks.exe /Query /TN \"RainMem\"", code)) return false;
    return code == 0;
}

bool TaskPointsToCurrentExe() {
    std::wstring recorded;
    if (!ReadOwnString(kTaskExeValue, recorded)) return false;
    return _wcsicmp(recorded.c_str(), AppPaths::ExePath().c_str()) == 0;
}

bool SetEnabled(bool enabled) {
    DeleteRunValue();  // 老版本用 Run 键，一律清掉，免得登录时跑出两个普通权限实例

    DWORD code = 1;
    if (enabled) {
        wchar_t temp[MAX_PATH * 2]{};
        if (GetTempPathW(ARRAYSIZE(temp), temp) == 0) return false;
        const std::wstring xmlPath = std::wstring(temp) + L"RainMem-task.xml";
        if (!WriteUtf16File(xmlPath, BuildTaskXml())) {
            LOG(L"自启任务 XML 写入失败");
            return false;
        }
        const std::wstring cmd =
            std::wstring(L"schtasks.exe /Create /F /TN \"") + kTaskName + L"\" /XML \"" + xmlPath + L"\"";
        const bool ran = RunHidden(cmd, code);
        DeleteFileW(xmlPath.c_str());
        if (!ran || code != 0) {
            LOG(L"计划任务创建失败 exit=%lu", code);
            return false;
        }
        WriteOwnString(kTaskExeValue, AppPaths::ExePath());
        return true;
    }

    if (!RunHidden(std::wstring(L"schtasks.exe /Delete /F /TN \"") + kTaskName + L"\"", code)) return false;
    return code == 0 || !IsEnabled();
}

}  // namespace AutoStart