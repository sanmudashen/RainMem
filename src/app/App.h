#pragma once

#include "app/Config.h"
#include "app/Theme.h"
#include "mem/MemInfo.h"
#include "render/CompositionHost.h"
#include "render/GraphicsDevice.h"
#include "shell/TrayIcon.h"
#include "ui/MainWindow.h"
#include "ui/MenuWindow.h"

class App {
public:
    int Run(HINSTANCE hInst, bool showWindow = false);

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void BuildMainMenu(std::vector<MenuItem>& items);
    void BuildDetailMenu(std::vector<MenuItem>& items);
    bool BuildSubmenu(int id, std::vector<MenuItem>& out);
    void ShowMenu(POINT anchor);
    void OpenMainWindow();
    MainState BuildMainState() const;
    void ToggleAutostart();
    void RunElevated();
    void RefreshWindow();
    void ShowDetails(POINT anchor);
    void OnSelect(int id);

    void OnWindowAction(int id, int value);
    void StartClean(unsigned mask, const std::wstring& tag);
    void RefreshStats(bool force);
    void CheckAutoClean();
    void ApplyConfig();
    void ShowResult(bool ok, bool needAdmin, unsigned long long freed, const std::wstring& tag);

    HINSTANCE m_hInst = nullptr;
    HWND m_hwnd = nullptr;
    GraphicsDevice m_gfx;
    CompositionHost m_host;
    MenuWindow m_menu;
    MainWindow m_window;
    TrayIcon m_tray;
    Config m_cfg;
    memx::Snapshot m_snap;
    std::wstring m_lastTip;
    std::wstring m_lastCleanText;
    bool m_cleanBusy = false;
    bool m_hotkeyOk = false;
    bool m_autostartOn = false;
    bool m_adminWarned = false;
    unsigned long long m_lastAutoTick = 0;      // 距上次清理（定时维度用）
    unsigned long long m_lastThresholdTick = 0; // 阈值维度的去抖
    unsigned long long m_tick = 0;
    HICON m_bigIcon = nullptr;
    HICON m_smallIcon = nullptr;
};