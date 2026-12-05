#include "pch.h"

#include "core/Log.h"
#include "render/BackdropEffects.h"
#include "render/CompositionHost.h"
#include "render/GraphicsDevice.h"
#include "render/LiquidGlass.h"
#include "ui/MenuWindow.h"

namespace {

constexpr wchar_t kMenuClass[] = L"RainMemMenuWindow";

// 与 RainDock 的 Win11 皮肤同一套度量
constexpr float kRadiusDip = 8.0f;
constexpr float kPadXDip = 4.0f;
constexpr float kPadYDip = 4.0f;
constexpr float kRowHeightDip = 32.0f;
constexpr float kSepHeightDip = 7.0f;
constexpr float kMeterHeightDip = 46.0f;
constexpr float kCheckColDip = 16.0f;
constexpr float kHoverRadiusDip = 4.0f;
constexpr float kTextLeftDip = 20.0f;
constexpr float kRightPadDip = 14.0f;
constexpr float kGapDip = 2.0f;
constexpr float kMinWidthDip = 208.0f;
constexpr float kMaxWidthDip = 360.0f;

constexpr DWORD kDwmUseHostBackdropBrush = 17;
constexpr DWORD kDwmWindowCornerPreference = 33;
constexpr int kDwmCornerDoNotRound = 1;

float ClampF(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// 后台进程调用 SetForegroundWindow 会被前台锁拦下，先挂到当前前台线程上再抢，
// 这样热键/托盘唤起时菜单也能真正激活，键盘 Esc 和整窗输入都正常。
void ForceForeground(HWND hwnd) {
    const HWND fg = GetForegroundWindow();
    if (fg == hwnd) return;
    const DWORD fgThread = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
    const DWORD myThread = GetCurrentThreadId();
    bool attached = false;
    if (fgThread != 0 && fgThread != myThread) {
        attached = AttachThreadInput(myThread, fgThread, TRUE) != FALSE;
    }
    BringWindowToTop(hwnd);
    SetForegroundWindow(hwnd);
    SetActiveWindow(hwnd);
    SetFocus(hwnd);
    if (attached) AttachThreadInput(myThread, fgThread, FALSE);
    if (GetForegroundWindow() != hwnd) {
        // AttachThreadInput 也被拒的极端情况（前台锁/UIPI），再用一次老 API 兜底
        SwitchToThisWindow(hwnd, TRUE);
        SetForegroundWindow(hwnd);
    }
}

}  // namespace

MenuItem MenuItem::Separator() {
    MenuItem item;
    item.kind = Kind::Separator;
    item.enabled = false;
    return item;
}

MenuItem MenuItem::Meter(std::wstring label, std::wstring detail, float value) {
    MenuItem item;
    item.kind = Kind::Meter;
    item.label = std::move(label);
    item.detail = std::move(detail);
    item.meter = ClampF(value, 0.0f, 1.0f);
    return item;
}

MenuWindow::~MenuWindow() {
    if (m_hwnd) DestroyWindow(m_hwnd);
}

void MenuWindow::Initialize(HINSTANCE hInst, CompositionHost& host, GraphicsDevice& gfx) {
    m_hInst = hInst;
    m_host = &host;
    m_gfx = &gfx;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpfnWndProc = &MenuWindow::WndProc;
    wc.lpszClassName = kMenuClass;
    RegisterClassExW(&wc);

    m_hwnd = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, kMenuClass,
                             L"RainMemMenu", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hInst, this);
    if (!m_hwnd) winrt::throw_last_error();

    const BOOL useBackdrop = TRUE;
    DwmSetWindowAttribute(m_hwnd, kDwmUseHostBackdropBrush, &useBackdrop, sizeof(useBackdrop));
    const int corner = kDwmCornerDoNotRound;
    DwmSetWindowAttribute(m_hwnd, kDwmWindowCornerPreference, &corner, sizeof(corner));

    m_target = host.CreateWindowTarget(m_hwnd, true);

    const auto& c = host.GetCompositor();
    m_root = c.CreateContainerVisual();
    m_root.RelativeSizeAdjustment({1.0f, 1.0f});
    m_target.Root(m_root);

    m_shadow = c.CreateSpriteVisual();
    m_root.Children().InsertAtTop(m_shadow);

    for (auto& v : m_vis) {
        v.plate = c.CreateContainerVisual();
        v.clip = c.CreateRoundedRectangleGeometry();
        v.plate.Clip(c.CreateGeometricClip(v.clip));

        v.backdrop = c.CreateSpriteVisual();
        v.backdrop.RelativeSizeAdjustment({1.0f, 1.0f});

        v.tintBrush = c.CreateColorBrush();
        v.tint = c.CreateSpriteVisual();
        v.tint.RelativeSizeAdjustment({1.0f, 1.0f});
        v.tint.Brush(v.tintBrush);

        v.plate.Children().InsertAtTop(v.backdrop);
        v.plate.Children().InsertAtTop(v.tint);
        v.plate.IsVisible(false);
        m_root.Children().InsertAtTop(v.plate);
    }

    m_content = c.CreateSpriteVisual();
    m_root.Children().InsertAtTop(m_content);
}

void MenuWindow::RebuildTextFormats() {
    const auto factory = m_gfx->DWriteFactory();
    const float s = m_scale;

    auto make = [&](float dip, DWRITE_FONT_WEIGHT weight, winrt::com_ptr<IDWriteTextFormat>& out) {
        out = nullptr;
        factory->CreateTextFormat(L"Microsoft YaHei UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                  DWRITE_FONT_STRETCH_NORMAL, dip * s, L"", out.put());
        if (!out) return;
        out->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        out->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

        winrt::com_ptr<IDWriteInlineObject> ellipsis;
        if (SUCCEEDED(factory->CreateEllipsisTrimmingSign(out.get(), ellipsis.put()))) {
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            out->SetTrimming(&trim, ellipsis.get());
        }
    };

    make(12.0f, DWRITE_FONT_WEIGHT_NORMAL, m_text);
    make(11.0f, DWRITE_FONT_WEIGHT_NORMAL, m_detail);
    make(12.0f, DWRITE_FONT_WEIGHT_NORMAL, m_meterLabel);
}

float MenuWindow::MeasureText(const std::wstring& text, IDWriteTextFormat* format) const {
    if (text.empty() || !format) return 0.0f;
    winrt::com_ptr<IDWriteTextLayout> layout;
    if (FAILED(m_gfx->DWriteFactory()->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format,
                                                        800.0f * m_scale, 60.0f * m_scale, layout.put())) ||
        !layout) {
        return 0.0f;
    }
    DWRITE_TEXT_METRICS metrics{};
    layout->GetMetrics(&metrics);
    return metrics.width / m_scale;
}

void MenuWindow::MeasurePanel(Panel& panel) {
    float y = kPadYDip;
    float maxWidth = 0.0f;
    panel.tops.assign(panel.items.size(), 0.0f);
    panel.bottoms.assign(panel.items.size(), 0.0f);

    for (size_t i = 0; i < panel.items.size(); ++i) {
        const MenuItem& item = panel.items[i];
        const float h = item.kind == MenuItem::Kind::Separator
                            ? kSepHeightDip
                            : (item.kind == MenuItem::Kind::Meter ? kMeterHeightDip : kRowHeightDip);
        panel.tops[i] = y;
        panel.bottoms[i] = y + h;
        y += h;

        if (item.kind == MenuItem::Kind::Separator) continue;

        IDWriteTextFormat* format = item.kind == MenuItem::Kind::Meter ? m_meterLabel.get() : m_text.get();
        const float labelWidth = MeasureText(item.label, format);
        const float detailWidth = MeasureText(item.detail, m_detail.get());
        float need = kTextLeftDip + labelWidth + (detailWidth > 0.0f ? 22.0f + detailWidth : 0.0f) +
                     (item.submenu ? 18.0f : 0.0f) + kRightPadDip;
        maxWidth = std::max(maxWidth, need);
    }

    panel.h = y + kPadYDip;
    panel.w = ClampF(std::ceil(maxWidth), kMinWidthDip, kMaxWidthDip);
}

void MenuWindow::LayoutPanels() {
    m_panels[0].ox = 0.0f;
    m_panels[0].oy = 0.0f;
    m_panels[0].open = true;
    MeasurePanel(m_panels[0]);

    if (m_panels[1].open) {
        m_panels[1].ox = m_panels[0].w + kGapDip;
        // 子菜单首行与父项对齐（父项行顶 - 面板上内边距）
        m_panels[1].oy = std::max(0.0f, m_panels[1].oy);
    }
}

void MenuWindow::ApplyLayout() {
    const float s = m_scale;
    const float padPx = std::round(m_shadowPad * s);

    float totalW = m_panels[0].w;
    float totalH = m_panels[0].h;
    if (m_panels[1].open) {
        totalW = m_panels[0].w + kGapDip + m_panels[1].w;
        totalH = std::max(totalH, m_panels[1].oy + m_panels[1].h);
    }

    const int contentW = static_cast<int>(std::lround(totalW * s));
    const int contentH = static_cast<int>(std::lround(totalH * s));
    const int winW = contentW + static_cast<int>(padPx) * 2;
    const int winH = contentH + static_cast<int>(padPx) * 2;

    int left = static_cast<int>(std::lround(m_targetLeftPx - padPx));
    int top = static_cast<int>(std::lround(m_targetTopPx - padPx));

    const int margin = static_cast<int>(std::lround(6.0f * s));
    const int minLeft = static_cast<int>(m_workArea.left) + margin - static_cast<int>(padPx);
    const int maxLeft =
        static_cast<int>(m_workArea.right) - margin - winW + static_cast<int>(padPx);
    const int minTop = static_cast<int>(m_workArea.top) + margin - static_cast<int>(padPx);
    const int maxTop =
        static_cast<int>(m_workArea.bottom) - margin - winH + static_cast<int>(padPx);

    left = std::clamp(left, minLeft, std::max(minLeft, maxLeft));
    top = std::clamp(top, minTop, std::max(minTop, maxTop));

    SetWindowPos(m_hwnd, HWND_TOPMOST, left, top, winW, winH, SWP_NOACTIVATE | SWP_SHOWWINDOW);

    // 视觉树
    m_shadow.Offset({0.0f, 0.0f, 0.0f});
    m_shadow.Size({static_cast<float>(winW), static_cast<float>(winH)});
    m_content.Offset({padPx, padPx, 0.0f});
    m_content.Size({static_cast<float>(contentW), static_cast<float>(contentH)});

    for (int i = 0; i < 2; ++i) {
        Panel& panel = m_panels[i];
        PanelVisual& v = m_vis[i];
        v.plate.IsVisible(panel.open);
        if (!panel.open) continue;

        const float wPx = std::round(panel.w * s);
        const float hPx = std::round(panel.h * s);
        const float xPx = padPx + std::round(panel.ox * s);
        const float yPx = padPx + std::round(panel.oy * s);

        v.plate.Offset({xPx, yPx, 0.0f});
        v.plate.Size({wPx, hPx});
        v.clip.Size({wPx, hPx});
        const float rPx = std::round(kRadiusDip * s);
        v.clip.CornerRadius({rPx, rPx});

        const bool glass = m_glassOk && m_theme.transparency;
        v.backdrop.IsVisible(glass);
        if (glass) v.backdrop.Brush(m_glassBrush);
        v.tintBrush.Color((glass ? m_theme.tint : m_theme.solidTint).ToWinRT());
    }

    RedrawAll();
}

void MenuWindow::RedrawAll() {
    RedrawShadow();
    RedrawContent();
}

void MenuWindow::RedrawShadow() {
    const float s = m_scale;
    const float padPx = std::round(m_shadowPad * s);
    float totalW = m_panels[0].w;
    float totalH = m_panels[0].h;
    if (m_panels[1].open) {
        totalW = m_panels[0].w + kGapDip + m_panels[1].w;
        totalH = std::max(totalH, m_panels[1].oy + m_panels[1].h);
    }
    const int winW = static_cast<int>(std::lround(totalW * s)) + static_cast<int>(padPx) * 2;
    const int winH = static_cast<int>(std::lround(totalH * s)) + static_cast<int>(padPx) * 2;

    if (!m_shadowSurface) {
        m_shadowSurface = m_host->CreateDrawingSurface(winW, winH);
        m_shadowW = winW;
        m_shadowH = winH;
        auto brush = m_host->GetCompositor().CreateSurfaceBrush(m_shadowSurface);
        brush.Stretch(wuc::CompositionStretch::Fill);
        m_shadow.Brush(brush);
    } else if (winW != m_shadowW || winH != m_shadowH) {
        // 只有尺寸真变了才 Resize：每帧无脑 Resize 会让合成器拿到旧内容，悬停高亮就卡住不动
        m_shadowSurface.Resize({winW, winH});
        m_shadowW = winW;
        m_shadowH = winH;
    }

    const float rPx = std::round(kRadiusDip * s);
    winrt::com_ptr<ID2D1CommandList> cmd;
    if (auto* resCtx = m_gfx->ResourceContext()) {
        if (SUCCEEDED(resCtx->CreateCommandList(cmd.put())) && cmd) {
            resCtx->SetTarget(cmd.get());
            resCtx->BeginDraw();
            resCtx->Clear(D2D1::ColorF(0, 0, 0, 0));
            winrt::com_ptr<ID2D1SolidColorBrush> black;
            resCtx->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1), black.put());
            for (const Panel& panel : m_panels) {
                if (!panel.open) continue;
                const float x0 = padPx + std::round(panel.ox * s);
                const float y0 = padPx + std::round(panel.oy * s);
                resCtx->FillRoundedRectangle(
                    D2D1::RoundedRect(
                        D2D1::RectF(x0, y0, x0 + std::round(panel.w * s), y0 + std::round(panel.h * s)), rPx,
                        rPx),
                    black.get());
            }
            resCtx->EndDraw();
            resCtx->SetTarget(nullptr);
            cmd->Close();
        }
    }

    const float alpha = m_theme.dark ? 0.50f : 0.24f;
    m_host->Draw(m_shadowSurface, winW, winH, [&](ID2D1DeviceContext* ctx) {
        if (!cmd) return;
        winrt::com_ptr<ID2D1Effect> fx;
        if (SUCCEEDED(ctx->CreateEffect(CLSID_D2D1Shadow, fx.put())) && fx) {
            fx->SetInput(0, cmd.get());
            fx->SetValue(D2D1_SHADOW_PROP_BLUR_STANDARD_DEVIATION, 4.5f * s);
            fx->SetValue(D2D1_SHADOW_PROP_COLOR, D2D1::Vector4F(0.0f, 0.0f, 0.0f, alpha));
            fx->SetValue(D2D1_SHADOW_PROP_OPTIMIZATION, D2D1_SHADOW_OPTIMIZATION_BALANCED);
            ctx->DrawImage(fx.get(), D2D1::Point2F(0.0f, 2.0f * s));
        }
    });
}

void MenuWindow::RedrawContent() {
    const float s = m_scale;
    float totalW = m_panels[0].w;
    float totalH = m_panels[0].h;
    if (m_panels[1].open) {
        totalW = m_panels[0].w + kGapDip + m_panels[1].w;
        totalH = std::max(totalH, m_panels[1].oy + m_panels[1].h);
    }
    const int wPx = std::max(1, static_cast<int>(std::lround(totalW * s)));
    const int hPx = std::max(1, static_cast<int>(std::lround(totalH * s)));

    if (!m_contentSurface) {
        m_contentSurface = m_host->CreateDrawingSurface(wPx, hPx);
        m_contentW = wPx;
        m_contentH = hPx;
        auto brush = m_host->GetCompositor().CreateSurfaceBrush(m_contentSurface);
        brush.Stretch(wuc::CompositionStretch::Fill);
        m_content.Brush(brush);
    } else if (wPx != m_contentW || hPx != m_contentH) {
        m_contentSurface.Resize({wPx, hPx});
        m_contentW = wPx;
        m_contentH = hPx;
    }

    const float rPx = std::round(kRadiusDip * s);

    m_host->Draw(m_contentSurface, wPx, hPx, [&](ID2D1DeviceContext* ctx) {
        ctx->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

        winrt::com_ptr<ID2D1SolidColorBrush> sepBrush, textBrush, disabledBrush, hoverBrush, trackBrush;
        ctx->CreateSolidColorBrush(m_theme.separator.ToD2D(), sepBrush.put());
        ctx->CreateSolidColorBrush(m_theme.text.ToD2D(), textBrush.put());
        D2D1_COLOR_F disabledColor = m_theme.text.ToD2D();
        disabledColor.a *= 0.38f;
        ctx->CreateSolidColorBrush(disabledColor, disabledBrush.put());
        ctx->CreateSolidColorBrush(m_theme.dark ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.10f)
                                                : D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.075f),
                                   hoverBrush.put());
        ctx->CreateSolidColorBrush(m_theme.dark ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.10f)
                                                : D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.08f),
                                   trackBrush.put());

        for (int pi = 0; pi < 2; ++pi) {
            const Panel& panel = m_panels[pi];
            if (!panel.open) continue;

            const float x0 = std::round(panel.ox * s);
            const float y0 = std::round(panel.oy * s);
            const float x1 = x0 + std::round(panel.w * s);
            const float y1 = y0 + std::round(panel.h * s);

            LiquidGlass::DrawGlassShell(ctx, D2D1::RectF(x0, y0, x1, y1), rPx, m_theme.dark, s);

            for (size_t i = 0; i < panel.items.size(); ++i) {
                const MenuItem& item = panel.items[i];
                const float top = y0 + std::round(panel.tops[i] * s);
                const float bottom = y0 + std::round(panel.bottoms[i] * s);

                if (item.kind == MenuItem::Kind::Separator) {
                    const float midY = std::round((top + bottom) * 0.5f) + 0.5f;
                    ctx->DrawLine(D2D1::Point2F(x0 + 8.0f * s, midY), D2D1::Point2F(x1 - 8.0f * s, midY),
                                  sepBrush.get(), std::max(1.0f, std::round(1.0f * s)));
                    continue;
                }

                // 子菜单展开期间父项保持高亮，和 Win11 / RainDock 的行为一致
                const bool hovered =
                    ((static_cast<int>(i) == panel.hover) ||
                     (pi == 0 && m_panels[1].open && item.id == m_panels[1].openId)) &&
                    item.enabled;
                if (hovered) {
                    const float padX = (kPadXDip - 1.0f) * s;
                    const float hlR = kHoverRadiusDip * s;
                    ctx->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0 + padX, top, x1 - padX, bottom),
                                                                hlR, hlR),
                                              hoverBrush.get());
                }

                ID2D1SolidColorBrush* fg = item.enabled ? textBrush.get() : disabledBrush.get();

                if (item.checked) {
                    const float cx = (x0 + (kPadXDip + 8.0f) * s);
                    const float cy = (top + bottom) * 0.5f;
                    ctx->DrawLine(D2D1::Point2F(cx - 3.5f * s, cy + 0.2f * s),
                                  D2D1::Point2F(cx - 0.8f * s, cy + 3.0f * s), fg, 1.6f * s);
                    ctx->DrawLine(D2D1::Point2F(cx - 0.8f * s, cy + 3.0f * s),
                                  D2D1::Point2F(cx + 4.2f * s, cy - 3.2f * s), fg, 1.6f * s);
                }

                if (item.kind == MenuItem::Kind::Meter) {
                    const float textW = std::max(10.0f, x1 - x0 - (kTextLeftDip + kRightPadDip) * s);
                    if (m_meterLabel && !item.label.empty()) {
                        winrt::com_ptr<IDWriteTextLayout> layout;
                        if (SUCCEEDED(m_gfx->DWriteFactory()->CreateTextLayout(
                                item.label.c_str(), static_cast<UINT32>(item.label.size()),
                                m_meterLabel.get(), textW, 28.0f * s, layout.put())) &&
                            layout) {
                            ctx->DrawTextLayout(D2D1::Point2F(x0 + kTextLeftDip * s, top - 0.5f * s),
                                                layout.get(), textBrush.get(),
                                                D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
                        }
                    }
                    if (m_detail && !item.detail.empty()) {
                        m_detail->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                        winrt::com_ptr<IDWriteTextLayout> layout;
                        if (SUCCEEDED(m_gfx->DWriteFactory()->CreateTextLayout(
                                item.detail.c_str(), static_cast<UINT32>(item.detail.size()), m_detail.get(),
                                textW, 28.0f * s, layout.put())) &&
                            layout) {
                            D2D1_COLOR_F detailColor = m_theme.text.ToD2D();
                            detailColor.a *= 0.62f;
                            winrt::com_ptr<ID2D1SolidColorBrush> detailBrush;
                            ctx->CreateSolidColorBrush(detailColor, detailBrush.put());
                            ctx->DrawTextLayout(D2D1::Point2F(x0 + kTextLeftDip * s, top - 0.5f * s),
                                                layout.get(), detailBrush.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
                        }
                        m_detail->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                    }

                    // 进度条：低于 70% 蓝、85% 以下琥珀、再往上红
                    const float barLeft = x0 + kTextLeftDip * s;
                    const float barRight = x1 - kRightPadDip * s;
                    const float barTop = top + 33.0f * s;
                    const float barH = 3.5f * s;
                    const float barR = barH * 0.5f;
                    ctx->FillRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(barLeft, barTop, barRight, barTop + barH), barR, barR),
                        trackBrush.get());

                    D2D1_COLOR_F accent = D2D1::ColorF(0.04f, 0.52f, 1.0f, 1.0f);
                    if (item.meter >= 0.88f) {
                        accent = D2D1::ColorF(1.0f, 0.23f, 0.19f, 1.0f);
                    } else if (item.meter >= 0.75f) {
                        accent = D2D1::ColorF(1.0f, 0.58f, 0.0f, 1.0f);
                    }
                    winrt::com_ptr<ID2D1SolidColorBrush> accentBrush;
                    ctx->CreateSolidColorBrush(accent, accentBrush.put());
                    const float fillRight =
                        barLeft + std::max(barH, (barRight - barLeft) * ClampF(item.meter, 0.0f, 1.0f));
                    ctx->FillRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(barLeft, barTop, fillRight, barTop + barH), barR, barR),
                        accentBrush.get());
                    continue;
                }

                if (m_text && !item.label.empty()) {
                    const float detailW = item.detail.empty() ? 0.0f : MeasureText(item.detail, m_detail.get());
                    const float reserve = (detailW > 0.0f ? detailW + 20.0f * s : 0.0f) +
                                          (item.submenu ? 18.0f * s : 0.0f) + kRightPadDip * s;
                    const float textW = std::max(10.0f, x1 - x0 - kTextLeftDip * s - reserve);
                    winrt::com_ptr<IDWriteTextLayout> layout;
                    if (SUCCEEDED(m_gfx->DWriteFactory()->CreateTextLayout(
                            item.label.c_str(), static_cast<UINT32>(item.label.size()), m_text.get(), textW,
                            bottom - top, layout.put())) &&
                        layout) {
                        ctx->DrawTextLayout(D2D1::Point2F(x0 + kTextLeftDip * s, top - 0.5f * s), layout.get(),
                                            fg, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
                    }
                }

                if (!item.detail.empty() && m_detail) {
                    m_detail->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                    const float right = (item.submenu ? 22.0f : kRightPadDip) * s;
                    winrt::com_ptr<IDWriteTextLayout> layout;
                    if (SUCCEEDED(m_gfx->DWriteFactory()->CreateTextLayout(
                            item.detail.c_str(), static_cast<UINT32>(item.detail.size()), m_detail.get(),
                            std::max(10.0f, x1 - x0 - right - kTextLeftDip * s), bottom - top, layout.put())) &&
                        layout) {
                        D2D1_COLOR_F detailColor = m_theme.text.ToD2D();
                        detailColor.a *= item.enabled ? 0.45f : 0.25f;
                        winrt::com_ptr<ID2D1SolidColorBrush> detailBrush;
                        ctx->CreateSolidColorBrush(detailColor, detailBrush.put());
                        ctx->DrawTextLayout(D2D1::Point2F(x0 + kTextLeftDip * s, top - 0.5f * s), layout.get(),
                                            detailBrush.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
                    }
                    m_detail->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                }

                if (item.submenu) {
                    const float x = x1 - 12.0f * s;
                    const float cy = (top + bottom) * 0.5f;
                    ctx->DrawLine(D2D1::Point2F(x - 3.0f * s, cy - 4.0f * s), D2D1::Point2F(x + 1.0f * s, cy),
                                  fg, 1.5f * s);
                    ctx->DrawLine(D2D1::Point2F(x + 1.0f * s, cy), D2D1::Point2F(x - 3.0f * s, cy + 4.0f * s),
                                  fg, 1.5f * s);
                }
            }
        }
    });
}

int MenuWindow::PanelAt(float xDip, float yDip) const {
    for (int i = 0; i < 2; ++i) {
        const Panel& panel = m_panels[i];
        if (!panel.open) continue;
        if (xDip >= panel.ox && xDip <= panel.ox + panel.w && yDip >= panel.oy && yDip <= panel.oy + panel.h) {
            return i;
        }
    }
    return -1;
}

int MenuWindow::RowAt(const Panel& panel, float yDip) const {
    const float local = yDip - panel.oy;
    for (size_t i = 0; i < panel.tops.size(); ++i) {
        if (local >= panel.tops[i] && local <= panel.bottoms[i]) {
            const MenuItem& item = panel.items[i];
            if (item.kind == MenuItem::Kind::Separator || !item.enabled) return -1;
            return static_cast<int>(i);
        }
    }
    return -1;
}

void MenuWindow::UpdateHover(float xDip, float yDip) {
    const int panelIndex = PanelAt(xDip, yDip);
    const int row = panelIndex >= 0 ? RowAt(m_panels[panelIndex], yDip) : -1;
    if (panelIndex >= 0) m_activePanel = panelIndex;

    bool changed = false;
    for (int i = 0; i < 2; ++i) {
        const int want = (i == panelIndex) ? row : -1;
        if (m_panels[i].hover != want) {
            m_panels[i].hover = want;
            changed = true;
        }
    }

    if (panelIndex == 0 && row >= 0) {
        const MenuItem& item = m_panels[0].items[static_cast<size_t>(row)];
        if (item.submenu) {
            if (!m_panels[1].open || m_panels[1].openId != item.id) OpenSubmenu(row);
        } else if (m_panels[1].open && !InSubGrace()) {
            CloseSubmenu();
            changed = true;
        }
    } else if (panelIndex < 0 && m_panels[1].open) {
        // 主面板与子面板之间那道缝不算「离开」，否则斜着慢慢移过去时子菜单会一路闪掉
        const bool corridor = xDip >= m_panels[0].w && xDip < m_panels[1].ox &&
                              yDip >= m_panels[1].oy - kPadYDip &&
                              yDip <= m_panels[1].oy + m_panels[1].h + kPadYDip;
        if (!corridor && !InSubGrace()) {
            CloseSubmenu();
            changed = true;
        }
    }

    if (changed) RedrawContent();
}

void MenuWindow::OpenSubmenu(int row) {
    if (row < 0 || static_cast<size_t>(row) >= m_panels[0].items.size()) return;
    const MenuItem& parent = m_panels[0].items[static_cast<size_t>(row)];
    if (!m_submenu) return;

    std::vector<MenuItem> child;
    if (!m_submenu(parent.id, child) || child.empty()) return;

    m_panels[1].items = std::move(child);
    m_panels[1].openId = parent.id;
    m_panels[1].hover = -1;
    MeasurePanel(m_panels[1]);
    m_panels[1].ox = m_panels[0].w + kGapDip;
    m_panels[1].oy = std::max(0.0f, m_panels[0].tops[static_cast<size_t>(row)] - kPadYDip);
    m_panels[1].open = true;
    m_subOpenTick = GetTickCount64();

    ApplyLayout();
}

void MenuWindow::CloseSubmenu() {
    if (!m_panels[1].open) return;
    m_panels[1].open = false;
    m_panels[1].hover = -1;
    m_panels[1].openId = -1;
    m_panels[1].items.clear();
    m_vis[1].plate.IsVisible(false);
    ApplyLayout();
}

void MenuWindow::Activate(int panelIndex, int row) {
    if (panelIndex < 0 || row < 0) {
        Hide();
        return;
    }
    const MenuItem& item = m_panels[panelIndex].items[static_cast<size_t>(row)];
    if (item.submenu) {
        OpenSubmenu(row);
        return;
    }
    const int id = item.id;
    SelectCallback callback = m_onSelect;
    Hide();
    if (callback) callback(id);
}

void MenuWindow::Show(POINT anchor, std::vector<MenuItem> items, const Theme& theme, float scale,
                      SelectCallback onSelect, SubmenuProvider submenu) {
    if (!m_hwnd || items.empty()) return;
    if (m_visible) Hide();

    m_theme = theme;
    m_scale = std::max(1.0f, scale);
    m_anchor = anchor;
    m_onSelect = std::move(onSelect);
    m_submenu = std::move(submenu);

    m_panels[0] = Panel{};
    m_panels[0].items = std::move(items);
    m_panels[1] = Panel{};

    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST), &mi);
    m_workArea = mi.rcWork;

    RebuildTextFormats();
    // 先量出主面板，才能按「菜单底边压光标上方」定锚
    m_panels[0].open = true;
    MeasurePanel(m_panels[0]);

    float totalW = m_panels[0].w;
    float totalH = m_panels[0].h;
    const int contentW = static_cast<int>(std::lround(totalW * m_scale));
    const int contentH = static_cast<int>(std::lround(totalH * m_scale));

    m_targetLeftPx = static_cast<float>(anchor.x) - contentW * 0.5f;
    m_targetTopPx = static_cast<float>(anchor.y) - 8.0f * m_scale - contentH;

    // 玻璃画刷：同一套 RainDock 参数（28 blur / 1.94 饱和）
    m_glassOk = false;
    if (m_host->HasBackdropBrush()) {
        try {
            m_glassBrush = RenderFx::CreateFrostedBackdropBrush(m_host->GetCompositor(), m_host->HostBackdrop(),
                                                                28.0f * m_scale, 1.94f);
            m_glassOk = true;
        } catch (const winrt::hresult_error& e) {
            LOG(L"液态玻璃画刷创建失败 0x%08X", static_cast<unsigned>(e.code().value));
        }
    }

    ApplyLayout();
    m_visible = true;
    m_shownTick = GetTickCount64();
    SetWindowPos(m_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    ForceForeground(m_hwnd);
    // 没有前台权限时（热键唤起等）靠鼠标捕获兜底：点击窗口外一样能收到并自己收摊
    SetCapture(m_hwnd);
    LOG(L"菜单弹出：%zu 项，scale=%.2f，glass=%d，fg=%d，cap=%d", m_panels[0].items.size(), m_scale,
        m_glassOk ? 1 : 0, GetForegroundWindow() == m_hwnd ? 1 : 0, GetCapture() == m_hwnd ? 1 : 0);
}

void MenuWindow::Hide() {
    if (!m_visible) return;
    m_visible = false;
    if (GetCapture() == m_hwnd) ReleaseCapture();
    ShowWindow(m_hwnd, SW_HIDE);
    for (auto& panel : m_panels) {
        panel.hover = -1;
        panel.open = false;
        panel.items.clear();
        panel.openId = -1;
    }
    m_vis[0].plate.IsVisible(false);
    m_vis[1].plate.IsVisible(false);
    m_onSelect = nullptr;
    m_submenu = nullptr;
}

LRESULT CALLBACK MenuWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MenuWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<MenuWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<MenuWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(hwnd, msg, wParam, lParam)
                : DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT MenuWindow::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_NCHITTEST:
            return HTCLIENT;

        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE && m_visible && GetTickCount64() - m_shownTick > 150) Hide();
            return 0;

        case WM_CAPTURECHANGED:
            if (m_visible && reinterpret_cast<HWND>(lParam) != m_hwnd) Hide();
            return 0;

        case WM_LBUTTONDOWN: {
            if (!m_visible) return 0;
            const float xDip = static_cast<float>(GET_X_LPARAM(lParam)) / m_scale - m_shadowPad;
            const float yDip = static_cast<float>(GET_Y_LPARAM(lParam)) / m_scale - m_shadowPad;
            if (PanelAt(xDip, yDip) < 0) Hide();
            return 0;
        }

        case WM_MOUSEMOVE: {
            if (!m_visible) return 0;
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            const float xDip = static_cast<float>(GET_X_LPARAM(lParam)) / m_scale - m_shadowPad;
            const float yDip = static_cast<float>(GET_Y_LPARAM(lParam)) / m_scale - m_shadowPad;
            UpdateHover(xDip, yDip);
            return 0;
        }

        case WM_MOUSELEAVE:
            if (m_visible) {
                bool changed = false;
                for (auto& panel : m_panels) {
                    if (panel.hover != -1) {
                        panel.hover = -1;
                        changed = true;
                    }
                }
                if (changed) RedrawContent();
            }
            return 0;

        case WM_LBUTTONUP: {
            if (!m_visible) return 0;
            const float xDip = static_cast<float>(GET_X_LPARAM(lParam)) / m_scale - m_shadowPad;
            const float yDip = static_cast<float>(GET_Y_LPARAM(lParam)) / m_scale - m_shadowPad;
            const int panelIndex = PanelAt(xDip, yDip);
            const int row = panelIndex >= 0 ? RowAt(m_panels[panelIndex], yDip) : -1;
            Activate(panelIndex, row);
            return 0;
        }

        case WM_RBUTTONUP:
            if (m_visible) Hide();
            return 0;

        case WM_KEYDOWN: {
            if (!m_visible) return 0;
            if (wParam == VK_ESCAPE) {
                if (m_panels[1].open) {
                    CloseSubmenu();
                    RedrawContent();
                } else {
                    Hide();
                }
                return 0;
            }
            if (wParam == VK_LEFT && m_panels[1].open) {
                CloseSubmenu();
                RedrawContent();
                return 0;
            }
            if (wParam == VK_RIGHT && m_activePanel == 0 && m_panels[0].hover >= 0 &&
                m_panels[0].items[static_cast<size_t>(m_panels[0].hover)].submenu) {
                OpenSubmenu(m_panels[0].hover);
                RedrawContent();
                return 0;
            }
            if (wParam == VK_DOWN || wParam == VK_UP) {
                const int dir = (wParam == VK_DOWN) ? 1 : -1;
                Panel& panel = m_panels[m_activePanel];
                if (!panel.open || panel.items.empty()) return 0;
                const int count = static_cast<int>(panel.items.size());
                int cur = panel.hover < 0 ? (dir > 0 ? -1 : count) : panel.hover;
                for (int step = 0; step < count; ++step) {
                    cur = (cur + dir + count) % count;
                    const MenuItem& item = panel.items[static_cast<size_t>(cur)];
                    if (item.kind != MenuItem::Kind::Separator && item.enabled) {
                        panel.hover = cur;
                        if (m_activePanel == 0 && item.submenu) {
                            OpenSubmenu(cur);
                        }
                        RedrawContent();
                        break;
                    }
                }
                return 0;
            }
            if (wParam == VK_RETURN && m_activePanel >= 0) {
                Panel& panel = m_panels[m_activePanel];
                if (panel.hover >= 0) Activate(m_activePanel, panel.hover);
                return 0;
            }
            return 0;
        }

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}