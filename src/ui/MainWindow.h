#pragma once

// RainMem 主界面：RainDock 同一套液态玻璃卡片（14dip 圆角、顶面高光 + 棱镜描边）。
// 只负责显示与派发动作，清理 / 配置读写仍然回到 App 里做。

#include "app/Theme.h"

#include <functional>
#include <string>
#include <vector>

class CompositionHost;
class GraphicsDevice;

// 主界面动作 id：与菜单 id 分开编号，避免撞车
enum MainAction : int {
    kWinCleanAll = 500,
    kWinCleanWorkingSet = 501,
    kWinCleanFileCache = 502,
    kWinCleanStandby = 503,
    kWinCycleAuto = 504,       // 定时清理：循环切换间隔
    kWinCycleThreshold = 507,  // 阈值清理：循环切换阈值
    
    kWinToggleAutostart = 505,
    kWinElevate = 506,
};

struct MainState {
    unsigned percent = 0;
    double usedGB = 0.0;
    double totalGB = 0.0;
    unsigned long long standby = 0;
    unsigned long long cache = 0;
    int intervalMinutes = 0;  // 0 = 不定时
    bool thresholdOn = false;
    int threshold = 80;
    bool autostart = false;
    bool admin = false;
    bool busy = false;
    std::wstring lastResult;  // 空串 = 这次会话还没清理过
    std::wstring version;
};

class MainWindow {
public:
    using ActionCallback = std::function<void(int)>;

    MainWindow() = default;
    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;
    ~MainWindow();

    void Initialize(HINSTANCE hInst, CompositionHost& host, GraphicsDevice& gfx);
    void ShowNearCursor();
    void Hide();
    bool IsVisible() const { return m_visible; }
    HWND Hwnd() const { return m_hwnd; }

    void Sync(const MainState& state);
    void SetActionCallback(ActionCallback cb) { m_onAction = std::move(cb); }
    void SetTheme(const Theme& theme);

private:
    struct Hit {
        int id = 0;
        float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
    };

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void RebuildTextFormats();
    void Layout();
    void RedrawAll();
    void RedrawShadow();
    void RedrawContent();
    int HitAt(float xDip, float yDip) const;
    void UpdateHover(float xDip, float yDip);
    void ApplySize();

    HINSTANCE m_hInst = nullptr;
    CompositionHost* m_host = nullptr;
    GraphicsDevice* m_gfx = nullptr;

    HWND m_hwnd = nullptr;
    wuc::Desktop::DesktopWindowTarget m_target{nullptr};
    wuc::ContainerVisual m_root{nullptr};
    wuc::SpriteVisual m_shadow{nullptr};
    wuc::ContainerVisual m_plate{nullptr};
    wuc::CompositionRoundedRectangleGeometry m_clip{nullptr};
    wuc::SpriteVisual m_backdrop{nullptr};
    wuc::SpriteVisual m_tint{nullptr};
    wuc::CompositionColorBrush m_tintBrush{nullptr};
    wuc::SpriteVisual m_content{nullptr};
    wuc::CompositionDrawingSurface m_shadowSurface{nullptr};
    wuc::CompositionDrawingSurface m_contentSurface{nullptr};
    wuc::CompositionEffectBrush m_glassBrush{nullptr};
    bool m_glassOk = false;

    int m_shadowW = 0, m_shadowH = 0;
    int m_contentW = 0, m_contentH = 0;

    winrt::com_ptr<IDWriteTextFormat> m_title;
    winrt::com_ptr<IDWriteTextFormat> m_big;
    winrt::com_ptr<IDWriteTextFormat> m_unit;
    winrt::com_ptr<IDWriteTextFormat> m_body;
    winrt::com_ptr<IDWriteTextFormat> m_small;
    winrt::com_ptr<IDWriteTextFormat> m_value;
    winrt::com_ptr<IDWriteTextFormat> m_section;

    Theme m_theme{};
    MainState m_state{};
    float m_scale = 1.0f;
    bool m_visible = false;
    int m_hover = 0;
    int m_pressed = 0;
    std::vector<Hit> m_hits;
    ActionCallback m_onAction;
};