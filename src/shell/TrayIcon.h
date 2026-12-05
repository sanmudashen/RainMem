#pragma once

// 托盘图标：环形成分比图标（<70% 蓝 / <85% 琥珀 / 其余红），tooltip 实时占用。

#include <string>

class TrayIcon {
public:
    TrayIcon() = default;
    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;
    ~TrayIcon();

    bool Create(HWND hwnd, UINT id, UINT callbackMessage);
    void Destroy();

    // 百分比变化到一个新的 5% 档位才重画图标
    void SetUsage(unsigned percent);
    void SetTooltip(const std::wstring& text);
    void ShowBalloon(const std::wstring& title, const std::wstring& text, DWORD flags);
    void SetVisible(bool visible);

    static HICON RenderIcon(unsigned percent);

private:
    NOTIFYICONDATAW m_nid{};
    HICON m_icon = nullptr;
    unsigned m_bucket = 1000;
};