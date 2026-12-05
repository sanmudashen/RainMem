#pragma once

// RainDock 风格的右键菜单：8dip 圆角、32dip 行高、液态玻璃外壳、整行悬停、勾选列、子菜单。
// 一个窗口里最多两块面板（主菜单 + 一级子菜单），避免多窗口抢激活互相打架。

#include "app/Theme.h"

#include <functional>
#include <string>
#include <vector>

class CompositionHost;
class GraphicsDevice;

struct MenuItem {
    enum class Kind { Item, Separator, Meter };

    int id = -1;
    Kind kind = Kind::Item;
    std::wstring label;
    std::wstring detail;  // 右侧灰字：快捷键 / 数值
    bool enabled = true;
    bool checked = false;
    bool submenu = false;
    float meter = -1.0f;  // >= 0 时在该行画进度条

    static MenuItem Separator();
    static MenuItem Meter(std::wstring label, std::wstring detail, float value);
};

class MenuWindow {
public:
    using SelectCallback = std::function<void(int id)>;
    using SubmenuProvider = std::function<bool(int id, std::vector<MenuItem>& out)>;

    MenuWindow() = default;
    MenuWindow(const MenuWindow&) = delete;
    MenuWindow& operator=(const MenuWindow&) = delete;
    ~MenuWindow();

    void Initialize(HINSTANCE hInst, CompositionHost& host, GraphicsDevice& gfx);
    void Show(POINT anchor, std::vector<MenuItem> items, const Theme& theme, float scale,
              SelectCallback onSelect, SubmenuProvider submenu = nullptr);
    void Hide();
    bool IsVisible() const { return m_visible; }
    HWND Hwnd() const { return m_hwnd; }

private:
    struct Panel {
        std::vector<MenuItem> items;
        std::vector<float> tops;
        std::vector<float> bottoms;
        float w = 0.0f;
        float h = 0.0f;
        float ox = 0.0f;
        float oy = 0.0f;
        int hover = -1;
        bool open = false;
        int openId = -1;
    };

    struct PanelVisual {
        wuc::ContainerVisual plate{nullptr};
        wuc::CompositionRoundedRectangleGeometry clip{nullptr};
        wuc::SpriteVisual backdrop{nullptr};
        wuc::SpriteVisual tint{nullptr};
        wuc::CompositionColorBrush tintBrush{nullptr};
    };

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void RebuildTextFormats();
    float MeasureText(const std::wstring& text, IDWriteTextFormat* format) const;
    void MeasurePanel(Panel& panel);
    void LayoutPanels();
    void ApplyLayout();
    void RedrawShadow();
    void RedrawContent();
    void RedrawAll();

    int PanelAt(float xDip, float yDip) const;
    int RowAt(const Panel& panel, float yDip) const;
    void UpdateHover(float xDip, float yDip);
    void OpenSubmenu(int row);
    void CloseSubmenu();
    // 子菜单刚展开的 300ms 内不因指针落到别的行就关：面板变宽/夹取会让光标相对行位移，一关一开就是闪
    bool InSubGrace() const { return m_panels[1].open && GetTickCount64() - m_subOpenTick < 300; }
    void Activate(int panelIndex, int row);

    HINSTANCE m_hInst = nullptr;
    CompositionHost* m_host = nullptr;
    GraphicsDevice* m_gfx = nullptr;

    HWND m_hwnd = nullptr;
    wuc::Desktop::DesktopWindowTarget m_target{nullptr};
    wuc::ContainerVisual m_root{nullptr};
    wuc::SpriteVisual m_shadow{nullptr};
    PanelVisual m_vis[2];
    wuc::SpriteVisual m_content{nullptr};
    wuc::CompositionDrawingSurface m_shadowSurface{nullptr};
    wuc::CompositionDrawingSurface m_contentSurface{nullptr};
    int m_shadowW = 0, m_shadowH = 0;
    int m_contentW = 0, m_contentH = 0;

    wuc::CompositionEffectBrush m_glassBrush{nullptr};
    bool m_glassOk = false;
    float m_targetLeftPx = 0.0f;
    float m_targetTopPx = 0.0f;

    winrt::com_ptr<IDWriteTextFormat> m_text;
    winrt::com_ptr<IDWriteTextFormat> m_detail;
    winrt::com_ptr<IDWriteTextFormat> m_meterLabel;

    Theme m_theme{};
    float m_scale = 1.0f;
    float m_shadowPad = 12.0f;
    POINT m_anchor{};
    RECT m_workArea{};
    Panel m_panels[2];
    bool m_visible = false;
    unsigned long long m_shownTick = 0;
    unsigned long long m_subOpenTick = 0;
    int m_activePanel = 0;
    SelectCallback m_onSelect;
    SubmenuProvider m_submenu;
};