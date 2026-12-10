#include "pch.h"

#include "app/App.h"
#include "core/Log.h"

namespace {

constexpr UINT kTrayCallback = WM_APP + 1;
constexpr UINT kResultMessage = WM_APP + 20;
constexpr UINT kTimerStats = 1;
constexpr UINT kTimerAuto = 2;
constexpr UINT kTimerSingleClick = 3;
constexpr UINT kTimerVerifyAutostart = 4;
constexpr UINT kTimerShowRequest = 5;
constexpr int kHotkeyCleanAll = 1;

constexpr wchar_t kAppName[] = L"RainMem";
constexpr wchar_t kAppVersion[] = L"1.0.4";

enum MenuId : int {
    kIdCleanAll = 100,
    kIdCleanWorkingSet = 101,
    kIdCleanFileCache = 102,
    kIdCleanStandby = 103,

    kIdIntervalBase = 230,   // 定时清理：0/5/15/30/60/120 分钟
    kIdThresholdBase = 240,  // 阈值清理：关/70/75/80/85/90 %
    kIdAutostart = 220,
    kIdRunAsAdmin = 221,

    kIdOpenWindow = 400,

    kIdDetails = 300,
    kIdExit = 301,
    kIdOpenConfig = 302,
    kIdCleanFromDetails = 303,
};

// 自动清理两个维度各自的选项，下标与子菜单行一一对应
const int kIntervalMinutes[] = {0, 5, 15, 30, 60, 120};
const int kThresholdPercents[] = {0, 70, 75, 80, 85, 90};

int IndexOfInterval(int minutes) {
    for (int i = 0; i < 6; ++i) {
        if (kIntervalMinutes[i] == minutes) return i;
    }
    return 0;
}

int IndexOfThreshold(const Config& cfg) {
    if (!cfg.thresholdOn) return 0;
    for (int i = 1; i < 6; ++i) {
        if (kThresholdPercents[i] == cfg.threshold) return i;
    }
    return 3;  // 阈值被手改成选项外的值时，从 80% 继续往下一档走
}

struct CleanPayload {
    memx::CleanResult result;
    std::wstring tag;
};

std::wstring FormatBytes(unsigned long long bytes) {
    wchar_t buffer[64]{};
    if (bytes >= 1073741824ull) {
        swprintf_s(buffer, L"%.1f GB", bytes / 1073741824.0);
    } else if (bytes >= 1048576ull) {
        swprintf_s(buffer, L"%.0f MB", bytes / 1048576.0);
    } else if (bytes > 0) {
        swprintf_s(buffer, L"%.1f KB", bytes / 1024.0);
    } else {
        swprintf_s(buffer, L"0 MB");
    }
    return buffer;
}

std::wstring FormatPercentDetail(const memx::Snapshot& s) {
    wchar_t buffer[96]{};
    swprintf_s(buffer, L"%u%% · %.1f / %.1f GB", s.percent, s.UsedGB(), s.TotalGB());
    return buffer;
}

std::wstring IntervalLabel(const Config& cfg) {
    if (!cfg.intervalOn || cfg.intervalMinutes <= 0) return L"关闭";
    if (cfg.intervalMinutes % 60 == 0) return L"每 " + std::to_wstring(cfg.intervalMinutes / 60) + L" 小时";
    return L"每 " + std::to_wstring(cfg.intervalMinutes) + L" 分钟";
}

std::wstring ThresholdLabel(const Config& cfg) {
    if (!cfg.thresholdOn) return L"关闭";
    return L"占用 ≥ " + std::to_wstring(cfg.threshold) + L"%";
}

float ScaleForPoint(POINT pt) {
    HMONITOR monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    UINT dpiX = 96, dpiY = 96;
    if (SUCCEEDED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpiX, &dpiY)) && dpiX > 0) {
        return dpiX / 96.0f;
    }
    return 1.0f;
}

MenuItem MakeItem(int id, std::wstring label, std::wstring detail = L"", bool enabled = true,
                  bool checked = false) {
    MenuItem item;
    item.id = id;
    item.kind = MenuItem::Kind::Item;
    item.label = std::move(label);
    item.detail = std::move(detail);
    item.enabled = enabled;
    item.checked = checked;
    return item;
}

}  // namespace

int App::Run(HINSTANCE hInst, bool showWindow) {
    m_hInst = hInst;
    Log::Init();
    LOG(L"RainMem %s 启动", kAppVersion);

    m_cfg.Load();
    memx::EnablePrivileges();

    const wchar_t kClass[] = L"RainMemMessageWindow";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.hInstance = hInst;
    wc.lpfnWndProc = &App::WndProc;
    wc.lpszClassName = kClass;
    RegisterClassExW(&wc);

    m_hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, kClass, L"RainMem", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, hInst,
                             this);
    if (!m_hwnd) {
        LOG(L"消息窗口创建失败 err=%lu", GetLastError());
        return 1;
    }

    m_gfx.Create();
    m_host.Initialize(nullptr, m_gfx);
    m_menu.Initialize(hInst, m_host, m_gfx);
    m_window.Initialize(hInst, m_host, m_gfx);
    m_window.SetActionCallback([this](int id, int value) { OnWindowAction(id, value); });

    if (!m_tray.Create(m_hwnd, 1, kTrayCallback)) return 1;

    ApplyConfig();
    RefreshStats(true);

    SetTimer(m_hwnd, kTimerStats, 1000, nullptr);
    SetTimer(m_hwnd, kTimerAuto, 30000, nullptr);
    SetTimer(m_hwnd, kTimerShowRequest, 600, nullptr);
    DeleteFileW((AppPaths::Dir() + L"\\show.request").c_str());  // 上回没消费掉的旧请求直接丢掉

    // 快捷方式带 --window 启动时直接把主界面拉出来，托盘也照常驻留
    if (showWindow) OpenMainWindow();

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    KillTimer(m_hwnd, kTimerStats);
    KillTimer(m_hwnd, kTimerAuto);
    KillTimer(m_hwnd, kTimerShowRequest);
    if (m_hotkeyOk) UnregisterHotKey(m_hwnd, kHotkeyCleanAll);
    m_tray.Destroy();
    LOG(L"RainMem 退出");
    return 0;
}

void App::ApplyConfig() {
    m_autostartOn = AutoStart::IsEnabled();
    if (memx::IsElevated()) {
        const bool stale = m_autostartOn && !AutoStart::TaskPointsToCurrentExe();
        if (m_cfg.autostart != m_autostartOn || stale) {
            if (AutoStart::SetEnabled(m_cfg.autostart)) {
                m_autostartOn = m_cfg.autostart;
                LOG(L"开机自启（计划任务）-> %d", m_autostartOn ? 1 : 0);
            } else {
                LOG(L"开机自启设置失败，需要管理员权限");
                m_autostartOn = AutoStart::IsEnabled();
            }
        }
    } else if (m_cfg.autostart && !m_autostartOn) {
        LOG(L"普通权限下无法注册提权自启任务，等用户手动提权");
    }
    m_cfg.Save();

    m_hotkeyOk = RegisterHotKey(m_hwnd, kHotkeyCleanAll, MOD_CONTROL | MOD_ALT, 'M') != FALSE;
    if (!m_hotkeyOk) LOG(L"热键 Ctrl+Alt+M 注册失败（可能被占用）");
}

void App::BuildMainMenu(std::vector<MenuItem>& items) {
    items.clear();
    items.push_back(MenuItem::Meter(L"物理内存", FormatPercentDetail(m_snap), m_snap.percent / 100.0f));
    items.push_back(MenuItem::Separator());

    items.push_back(MakeItem(kIdOpenWindow, L"打开主界面", L"双击托盘", true));
    items.push_back(MenuItem::Separator());

    const bool admin = memx::IsElevated();
    const bool idle = !m_cleanBusy;
    items.push_back(MakeItem(kIdCleanAll, L"清理物理内存", m_hotkeyOk ? L"Ctrl+Alt+M" : L"", idle,
                            false));
    items.push_back(MakeItem(kIdCleanWorkingSet, L"清理工作集", admin ? L"" : L"需管理员", idle && admin));
    items.push_back(MakeItem(kIdCleanFileCache, L"清理系统缓存", L"", idle));
    items.push_back(MakeItem(kIdCleanStandby, L"清空备用列表", admin ? L"" : L"需管理员", idle && admin));
    items.push_back(MenuItem::Separator());

    MenuItem intervalItem = MakeItem(kIdIntervalBase, L"定时清理",
                                     IntervalLabel(m_cfg) + (admin ? L"" : L" · 需管理员"), true,
                                     m_cfg.intervalOn);
    intervalItem.submenu = true;
    items.push_back(intervalItem);

    MenuItem thresholdItem = MakeItem(kIdThresholdBase, L"阈值清理",
                                      ThresholdLabel(m_cfg) + (admin ? L"" : L" · 需管理员"), true,
                                      m_cfg.thresholdOn);
    thresholdItem.submenu = true;
    items.push_back(thresholdItem);

    items.push_back(MakeItem(kIdAutostart, L"开机自启", L"", true, m_autostartOn));
    if (!memx::IsElevated()) {
        items.push_back(MakeItem(kIdRunAsAdmin, L"以管理员身份重启", L"", true));
    }
    items.push_back(MenuItem::Separator());
    items.push_back(MakeItem(kIdDetails, L"内存详情", FormatBytes(m_snap.standby)));
    items.push_back(MakeItem(kIdExit, L"退出 RainMem"));
}

void App::BuildDetailMenu(std::vector<MenuItem>& items) {
    items.clear();
    items.push_back(MenuItem::Meter(L"物理内存", FormatPercentDetail(m_snap), m_snap.percent / 100.0f));
    items.push_back(MenuItem::Separator());

    items.push_back(MakeItem(kIdCleanFromDetails, L"备用列表", FormatBytes(m_snap.standby), false));
    items.push_back(MakeItem(kIdCleanFromDetails + 1, L"系统缓存", FormatBytes(m_snap.systemCache), false));
    items.push_back(
        MakeItem(kIdCleanFromDetails + 2, L"已提交", FormatBytes(m_snap.commitTotal) + L" / " +
                                                FormatBytes(m_snap.commitLimit),
                 false));
    items.push_back(MenuItem::Separator());

    items.push_back(MakeItem(kIdCleanAll, L"立即清理物理内存", m_hotkeyOk ? L"Ctrl+Alt+M" : L"", !m_cleanBusy));
    items.push_back(MakeItem(kIdOpenConfig, L"打开配置目录"));
    items.push_back(MenuItem::Separator());
    items.push_back(MakeItem(kIdDetails + 10, std::wstring(L"RainMem ") + kAppVersion + L" · 液态玻璃菜单", L"",
                             false));
    items.push_back(MakeItem(kIdExit, L"退出 RainMem"));
}

bool App::BuildSubmenu(int id, std::vector<MenuItem>& out) {
    const bool admin = memx::IsElevated();
    if (id >= kIdIntervalBase && id <= kIdIntervalBase + 5) {
        static const wchar_t* kLabels[] = {L"关闭",     L"每 5 分钟",  L"每 15 分钟",
                                           L"每 30 分钟", L"每 60 分钟", L"每 120 分钟"};
        for (int i = 0; i <= 5; ++i) {
            // 没有管理员权限时定时清理只做得到一半，干脆不给选，别让人以为管用了
            const bool ok = admin || i == 0;
            out.push_back(MakeItem(kIdIntervalBase + i, kLabels[i], ok ? L"" : L"需管理员", ok,
                                   i == 0 ? !m_cfg.intervalOn
                                          : (m_cfg.intervalOn && m_cfg.intervalMinutes == kIntervalMinutes[i])));
        }
        return true;
    }
    if (id >= kIdThresholdBase && id <= kIdThresholdBase + 5) {
        static const wchar_t* kLabels[] = {L"关闭", L"占用 70%", L"占用 75%",
                                           L"占用 80%", L"占用 85%", L"占用 90%"};
        for (int i = 0; i <= 5; ++i) {
            const bool ok = admin || i == 0;
            out.push_back(MakeItem(kIdThresholdBase + i, kLabels[i], ok ? L"" : L"需管理员", ok,
                                   i == 0 ? !m_cfg.thresholdOn : (m_cfg.thresholdOn && m_cfg.threshold == kThresholdPercents[i])));
        }
        return true;
    }
    return false;
}

void App::ShowMenu(POINT anchor) {
    RefreshStats(true);
    std::vector<MenuItem> items;
    BuildMainMenu(items);
    m_menu.Show(anchor, std::move(items), Theme::Detect(), ScaleForPoint(anchor),
                [this](int id) { OnSelect(id); },
                [this](int id, std::vector<MenuItem>& out) { return BuildSubmenu(id, out); });
}

void App::ShowDetails(POINT anchor) {
    RefreshStats(true);
    std::vector<MenuItem> items;
    BuildDetailMenu(items);
    m_menu.Show(anchor, std::move(items), Theme::Detect(), ScaleForPoint(anchor),
                [this](int id) { OnSelect(id); }, nullptr);
}

void App::OnWindowAction(int id, int value) {
    switch (id) {
        case kWinToggleInterval:
            m_cfg.intervalOn = value != 0;
            LOG(L"主界面：定时清理 %s", m_cfg.intervalOn ? L"开" : L"关");
            break;
        case kWinToggleThreshold:
            m_cfg.thresholdOn = value != 0;
            LOG(L"主界面：阈值清理 %s", m_cfg.thresholdOn ? L"开" : L"关");
            break;
        case kWinSetInterval:
            m_cfg.intervalOn = true;
            m_cfg.intervalMinutes = value < 1 ? 1 : (value > 1440 ? 1440 : value);
            LOG(L"主界面：定时清理 %d 分钟", m_cfg.intervalMinutes);
            break;
        case kWinSetThreshold:
            m_cfg.thresholdOn = true;
            m_cfg.threshold = value < 50 ? 50 : (value > 95 ? 95 : value);
            LOG(L"主界面：阈值清理 %d%%", m_cfg.threshold);
            break;
        default:
            OnSelect(id);
            return;
    }
    m_cfg.Save();
    RefreshWindow();
}

void App::OnSelect(int id) {
    if (id >= kIdIntervalBase && id <= kIdIntervalBase + 5) {
        const int index = id - kIdIntervalBase;
        m_cfg.intervalOn = index != 0;
        if (index != 0) m_cfg.intervalMinutes = kIntervalMinutes[index];
        m_cfg.Save();
        LOG(L"定时清理 -> %d（%d 分钟）", m_cfg.intervalOn ? 1 : 0, m_cfg.intervalMinutes);
        RefreshWindow();
        return;
    }
    if (id >= kIdThresholdBase && id <= kIdThresholdBase + 5) {
        const int index = id - kIdThresholdBase;
        m_cfg.thresholdOn = index != 0;
        if (index != 0) m_cfg.threshold = kThresholdPercents[index];
        m_cfg.Save();
        LOG(L"阈值清理 -> %d，阈值 %d%%", m_cfg.thresholdOn ? 1 : 0, m_cfg.threshold);
        RefreshWindow();
        return;
    }

    switch (id) {
        case kIdOpenWindow:
            OpenMainWindow();
            break;
        case kWinCleanWorkingSet:
            StartClean(memx::kWorkingSets, L"工作集");
            RefreshWindow();
            break;
        case kWinCleanFileCache:
            StartClean(memx::kFileCache, L"系统缓存");
            RefreshWindow();
            break;
        case kWinCleanStandby:
            StartClean(memx::kStandby, L"备用列表");
            RefreshWindow();
            break;

        case kWinToggleAutostart:
            ToggleAutostart();
            RefreshWindow();
            break;
        case kWinElevate:
            RunElevated();
            break;
        case kIdCleanAll:
        case kIdCleanFromDetails:
            StartClean(memx::kAll, L"物理内存");
            break;
        case kIdCleanWorkingSet:
            StartClean(memx::kWorkingSets, L"工作集");
            break;
        case kIdCleanFileCache:
            StartClean(memx::kFileCache, L"系统缓存");
            break;
        case kIdCleanStandby:
            StartClean(memx::kStandby, L"备用列表");
            break;
        case kIdAutostart:
            ToggleAutostart();
            RefreshWindow();
            break;
        case kIdRunAsAdmin:
            RunElevated();
            break;
        case kIdDetails: {
            POINT pt{};
            GetCursorPos(&pt);
            ShowDetails(pt);
            break;
        }
        case kIdOpenConfig:
            ShellExecuteW(nullptr, L"open", AppPaths::Dir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case kIdExit:
            DestroyWindow(m_hwnd);
            break;
        default:
            break;
    }
}

void App::ToggleAutostart() {
    const bool want = !m_autostartOn;
    m_cfg.autostart = want;
    m_cfg.Save();
    if (memx::IsElevated()) {
        m_autostartOn = AutoStart::SetEnabled(want) && want ? true : AutoStart::IsEnabled();
        if (!AutoStart::IsEnabled()) m_autostartOn = false;
        m_tray.ShowBalloon(L"RainMem",
                           m_autostartOn ? L"开机自启已开启（登录即以管理员权限启动，不会弹 UAC）"
                                         : L"开机自启已关闭",
                           m_autostartOn == want ? NIIF_NONE : NIIF_WARNING);
        LOG(L"开机自启 -> %d（实际 %d）", want ? 1 : 0, m_autostartOn ? 1 : 0);
    } else {
        // 建最高权限计划任务必须要管理员，借提权小工去写，写完这边再核对
        const std::wstring exe = AppPaths::ExePath();
        const wchar_t* arg = want ? L"--install-autostart" : L"--remove-autostart";
        const HINSTANCE result = ShellExecuteW(nullptr, L"runas", exe.c_str(), arg, nullptr, SW_SHOWNORMAL);
        const INT_PTR code = reinterpret_cast<INT_PTR>(result);
        LOG(L"提权写自启任务 -> %lld", static_cast<long long>(code));
        m_autostartOn = want;
        if (code > 32) {
            SetTimer(m_hwnd, kTimerVerifyAutostart, 2500, nullptr);
        }
    }
}

void App::RunElevated() {
    const std::wstring exe = AppPaths::ExePath();
    const HINSTANCE result = ShellExecuteW(nullptr, L"runas", exe.c_str(), L"--elevated", nullptr, SW_SHOWNORMAL);
    LOG(L"提权重启 -> %p", result);
    if (reinterpret_cast<INT_PTR>(result) > 32) {
        DestroyWindow(m_hwnd);
    }
}

MainState App::BuildMainState() const {
    MainState st;
    st.percent = m_snap.percent;
    st.usedGB = m_snap.UsedGB();
    st.totalGB = m_snap.TotalGB();
    st.standby = m_snap.standby;
    st.cache = m_snap.systemCache;
    st.intervalOn = m_cfg.intervalOn;
    st.intervalMinutes = m_cfg.intervalMinutes;
    st.thresholdOn = m_cfg.thresholdOn;
    st.threshold = m_cfg.threshold;
    st.autostart = m_autostartOn;
    st.admin = memx::IsElevated();
    st.busy = m_cleanBusy;
    st.lastResult = m_lastCleanText;
    st.version = kAppVersion;
    return st;
}

void App::RefreshWindow() { m_window.Sync(BuildMainState()); }

void App::OpenMainWindow() {
    m_menu.Hide();
    RefreshStats(true);
    m_window.Sync(BuildMainState());
    m_window.ShowNearCursor();
}

void App::StartClean(unsigned mask, const std::wstring& tag) {
    if (m_cleanBusy) return;
    m_cleanBusy = true;
    m_lastAutoTick = GetTickCount64();

    std::thread([this, mask, tag]() {
        auto result = memx::Clean(mask);
        auto* payload = new CleanPayload{result, tag};
        PostMessageW(m_hwnd, kResultMessage, 0, reinterpret_cast<LPARAM>(payload));
    }).detach();
}

void App::ShowResult(bool ok, bool needAdmin, unsigned long long freed, const std::wstring& tag) {
    std::wstring text;
    if (needAdmin && !ok) {
        text = freed > 0 ? (L"已释放 " + FormatBytes(freed) + L"，清空备用列表需管理员权限")
                         : L"需要管理员权限，右键选「以管理员身份重启」";
    } else if (freed > 0) {
        text = L"已释放 " + FormatBytes(freed) + L"（" + tag + L"）";
    } else {
        text = tag + L" 已清理，没有可回收的闲置内存";
    }
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t stamp[32]{};
    swprintf_s(stamp, L"%02u:%02u · ", st.wHour, st.wMinute);
    m_lastCleanText = std::wstring(stamp) + text;

    m_tray.ShowBalloon(L"RainMem", text, ok ? NIIF_NONE : NIIF_WARNING);
}

void App::RefreshStats(bool force) {
    const memx::Snapshot snapshot = memx::Take();
    m_snap = snapshot;

    m_tray.SetUsage(snapshot.percent);
    wchar_t tip[160]{};
    swprintf_s(tip, L"RainMem · 物理内存 %u%% · %.1f / %.1f GB", snapshot.percent, snapshot.UsedGB(),
               snapshot.TotalGB());
    if (force || m_lastTip != tip) {
        m_lastTip = tip;
        m_tray.SetTooltip(m_lastTip);
    }
}

void App::CheckAutoClean() {
    const unsigned long long now = GetTickCount64();
    if (!memx::IsElevated()) {
        // 普通权限下自动清理只能清一半，还会把「释放了多少」报成假数，干脆不做，只提醒一次
        if ((m_cfg.intervalOn || m_cfg.thresholdOn) && !m_adminWarned) {
            m_adminWarned = true;
            LOG(L"自动清理已配置但当前无管理员权限，跳过");
            m_tray.ShowBalloon(L"RainMem", L"自动清理需要管理员权限，右键「以管理员身份重启」", NIIF_WARNING);
        }
        return;
    }

    // 维度一：定时。StartClean 会把 m_lastAutoTick 重置成现在，所以这是「距上次清理多久」而不是「距上次检查多久」
    if (m_cfg.intervalOn) {
        if (m_lastAutoTick == 0) m_lastAutoTick = now;
        const unsigned long long interval = static_cast<unsigned long long>(m_cfg.intervalMinutes) * 60000ull;
        if (now - m_lastAutoTick >= interval) {
            LOG(L"自动清理（定时）：每 %d 分钟", m_cfg.intervalMinutes);
            StartClean(memx::kAll, L"定时清理");
        }
    }

    // 维度二：阈值。跟定时互不影响，两个都开就是「到点清一次，中途飙高也清」
    if (m_cfg.thresholdOn) {
        RefreshStats(false);
        if (m_snap.percent >= static_cast<unsigned>(m_cfg.threshold) && now - m_lastThresholdTick >= 60000ull) {
            m_lastThresholdTick = now;
            LOG(L"自动清理（阈值）：占用 %u%% 越过阈值 %d%%", m_snap.percent, m_cfg.threshold);
            StartClean(memx::kAll, L"阈值清理");
        }
    }
}

LRESULT CALLBACK App::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    App* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<App*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(hwnd, msg, wParam, lParam)
                : DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT App::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static const UINT kTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    if (msg == kTaskbarCreated) {
        LOG(L"Explorer 重启，重新注册托盘图标");
        m_tray.Destroy();
        m_tray.Create(hwnd, 1, kTrayCallback);
        RefreshStats(true);
        return 0;
    }

    switch (msg) {
        case WM_TIMER:
            if (wParam == kTimerStats) {
                RefreshStats(false);
                RefreshWindow();
            } else if (wParam == kTimerAuto) {
                CheckAutoClean();
            } else if (wParam == kTimerSingleClick) {
                KillTimer(hwnd, kTimerSingleClick);
                POINT pt{};
                GetCursorPos(&pt);
                ShowMenu(pt);
            } else if (wParam == kTimerShowRequest) {
                const std::wstring path = AppPaths::Dir() + L"\\show.request";
                if (DeleteFileW(path.c_str())) {
                    LOG(L"收到打开主界面请求");
                    if (!m_window.IsVisible()) OpenMainWindow();
                }
            } else if (wParam == kTimerVerifyAutostart) {
                KillTimer(hwnd, kTimerVerifyAutostart);
                const bool actual = AutoStart::IsEnabled();
                const bool want = m_cfg.autostart;
                m_autostartOn = actual;
                LOG(L"自启任务核对：期望 %d 实际 %d", want ? 1 : 0, actual ? 1 : 0);
                if (actual != want) {
                    m_tray.ShowBalloon(L"RainMem", L"开机自启没设成——提权被取消了？再点一次试试", NIIF_WARNING);
                } else if (actual) {
                    m_tray.ShowBalloon(L"RainMem", L"开机自启已开启（登录即以管理员权限启动）", NIIF_NONE);
                }
            }
            return 0;

        case WM_HOTKEY:
            if (wParam == kHotkeyCleanAll) StartClean(memx::kAll, L"热键");
            return 0;

        case kTrayCallback: {
            const UINT event = LOWORD(lParam);
            if (event == WM_CONTEXTMENU || event == NIN_KEYSELECT) {
                POINT pt{};
                GetCursorPos(&pt);
                ShowMenu(pt);
                return 0;
            }
            if (event == NIN_SELECT) {
                SetTimer(hwnd, kTimerSingleClick, GetDoubleClickTime(), nullptr);
                return 0;
            }
            if (event == WM_LBUTTONDBLCLK) {
                KillTimer(hwnd, kTimerSingleClick);
                OpenMainWindow();
                return 0;
            }
            if (event == NIN_BALLOONUSERCLICK) {
                POINT pt{};
                GetCursorPos(&pt);
                ShowMenu(pt);
                return 0;
            }
            return 0;
        }

        case kResultMessage: {
            std::unique_ptr<CleanPayload> payload(reinterpret_cast<CleanPayload*>(lParam));
            m_cleanBusy = false;
            if (!payload) return 0;
            RefreshStats(true);
            ShowResult(payload->result.ok, payload->result.needAdmin, payload->result.freedBytes, payload->tag);
            RefreshWindow();
            LOG(L"清理完成 ok=%d 释放=%llu 字节", payload->result.ok ? 1 : 0, payload->result.freedBytes);
            return 0;
        }

        case WM_DESTROY:
            m_menu.Hide();
            m_window.Hide();
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}