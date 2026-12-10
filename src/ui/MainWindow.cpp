#include "pch.h"

#include "core/Log.h"
#include "render/BackdropEffects.h"
#include "render/CompositionHost.h"
#include "render/GraphicsDevice.h"
#include "render/LiquidGlass.h"
#include "ui/MainWindow.h"

namespace {

constexpr wchar_t kWinClass[] = L"RainMemMainWindow";

// 卡片度量（dip）
constexpr float kW = 440.0f;
constexpr float kH = 562.0f;
constexpr float kPad = 20.0f;
constexpr float kRadius = 14.0f;
constexpr float kShadowPad = 16.0f;
constexpr float kHeaderH = 48.0f;
constexpr float kHeroTop = 52.0f;
constexpr float kHeroH = 144.0f;
constexpr float kPrimaryTop = 208.0f;
constexpr float kPrimaryH = 42.0f;
constexpr float kChipTop = 258.0f;
constexpr float kChipH = 34.0f;
constexpr float kChipGap = 8.0f;
constexpr float kSectionTop = 302.0f;
constexpr float kRowTop = 322.0f;
constexpr float kRowStep = 48.0f;
constexpr float kRowH = 44.0f;
constexpr float kFooterTop = 522.0f;

// 设置行的控件位置：右边一个开关，开关左边一个步进器
constexpr float kRowL = kPad - 8.0f;
constexpr float kRowR = kW - kPad + 8.0f;
constexpr float kToggleW = 38.0f;
constexpr float kToggleH = 22.0f;
constexpr float kStepW = 124.0f;
constexpr float kStepH = 24.0f;
constexpr float kStepZone = 26.0f;   // 步进器左右两个加减热区宽度
constexpr float kCtrlGap = 12.0f;
constexpr float kCtrlInset = 14.0f;

// 步进器三个热区（只在窗口内部用，不往 App 传）
constexpr int kIntervalMinus = 510;
constexpr int kIntervalValue = 511;
constexpr int kIntervalPlus = 512;
constexpr int kThresholdMinus = 520;
constexpr int kThresholdValue = 521;
constexpr int kThresholdPlus = 522;

constexpr int kIdClose = 900;
constexpr int kIdMinimize = 901;

constexpr DWORD kDwmUseHostBackdropBrush = 17;
constexpr DWORD kDwmWindowCornerPreference = 33;
constexpr int kDwmCornerDoNotRound = 1;

const D2D1_COLOR_F kAccent = D2D1::ColorF(0.04f, 0.52f, 1.0f, 1.0f);
const D2D1_COLOR_F kAmber = D2D1::ColorF(1.0f, 0.58f, 0.0f, 1.0f);
const D2D1_COLOR_F kRed = D2D1::ColorF(1.0f, 0.23f, 0.19f, 1.0f);

float ClampF(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

D2D1_COLOR_F WithAlpha(D2D1_COLOR_F c, float a) {
    c.a = a;
    return c;
}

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



float ScaleForCaret(POINT pt) {
    HMONITOR monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    UINT dpiX = 96, dpiY = 96;
    if (SUCCEEDED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpiX, &dpiY)) && dpiX > 0) {
        return dpiX / 96.0f;
    }
    return 1.0f;
}

// 后台进程 SetForegroundWindow 会被前台锁拦下：先挂到当前前台线程再抢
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
        SwitchToThisWindow(hwnd, TRUE);
        SetForegroundWindow(hwnd);
    }
}

}  // namespace

MainWindow::~MainWindow() {
    if (m_hwnd) DestroyWindow(m_hwnd);
}

void MainWindow::Initialize(HINSTANCE hInst, CompositionHost& host, GraphicsDevice& gfx) {
    m_hInst = hInst;
    m_host = &host;
    m_gfx = &gfx;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpfnWndProc = &MainWindow::WndProc;
    wc.lpszClassName = kWinClass;
    RegisterClassExW(&wc);

    m_hwnd = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOOLWINDOW, kWinClass, L"RainMem", WS_POPUP, 0, 0,
                             10, 10, nullptr, nullptr, hInst, this);
    if (!m_hwnd) winrt::throw_last_error();

    const BOOL useBackdrop = TRUE;
    DwmSetWindowAttribute(m_hwnd, kDwmUseHostBackdropBrush, &useBackdrop, sizeof(useBackdrop));
    const int corner = kDwmCornerDoNotRound;
    DwmSetWindowAttribute(m_hwnd, kDwmWindowCornerPreference, &corner, sizeof(corner));

    m_target = host.CreateWindowTarget(m_hwnd, false);

    const auto& c = host.GetCompositor();
    m_root = c.CreateContainerVisual();
    m_root.RelativeSizeAdjustment({1.0f, 1.0f});
    m_target.Root(m_root);

    m_shadow = c.CreateSpriteVisual();
    m_root.Children().InsertAtTop(m_shadow);

    m_plate = c.CreateContainerVisual();
    m_clip = c.CreateRoundedRectangleGeometry();
    m_plate.Clip(c.CreateGeometricClip(m_clip));

    m_backdrop = c.CreateSpriteVisual();
    m_backdrop.RelativeSizeAdjustment({1.0f, 1.0f});
    m_tintBrush = c.CreateColorBrush();
    m_tint = c.CreateSpriteVisual();
    m_tint.RelativeSizeAdjustment({1.0f, 1.0f});
    m_tint.Brush(m_tintBrush);
    m_plate.Children().InsertAtTop(m_backdrop);
    m_plate.Children().InsertAtTop(m_tint);
    m_root.Children().InsertAtTop(m_plate);

    m_content = c.CreateSpriteVisual();
    m_root.Children().InsertAtTop(m_content);

    m_theme = Theme::Detect();
    m_scale = 1.0f;

    m_glassOk = false;
    if (host.HasBackdropBrush()) {
        try {
            m_glassBrush = RenderFx::CreateFrostedBackdropBrush(host.GetCompositor(), host.HostBackdrop(),
                                                                28.0f * m_scale, 1.94f);
            m_glassOk = true;
        } catch (const winrt::hresult_error& e) {
            LOG(L"主界面玻璃画刷创建失败 0x%08X", static_cast<unsigned>(e.code().value));
        }
    }

    RebuildTextFormats();
}

void MainWindow::RebuildTextFormats() {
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

    make(15.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, m_title);
    make(46.0f, DWRITE_FONT_WEIGHT_BOLD, m_big);
    make(15.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, m_unit);
    make(11.5f, DWRITE_FONT_WEIGHT_NORMAL, m_body);
    make(10.0f, DWRITE_FONT_WEIGHT_NORMAL, m_small);
    make(11.5f, DWRITE_FONT_WEIGHT_NORMAL, m_value);
    make(10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, m_section);
}

void MainWindow::Layout() {
    const float s = m_scale;
    m_hits.clear();

    const float chipW = (kW - kPad * 2.0f - kChipGap * 2.0f) / 3.0f;

    m_hits.push_back({kIdMinimize, (kW - kPad - 22.0f - 8.0f - 22.0f) * s, 14.0f * s,
                      (kW - kPad - 22.0f - 8.0f) * s, 36.0f * s});
    m_hits.push_back({kIdClose, (kW - kPad - 22.0f) * s, 14.0f * s, (kW - kPad) * s, 36.0f * s});

    m_hits.push_back({kWinCleanAll, kPad * s, kPrimaryTop * s, (kW - kPad) * s, (kPrimaryTop + kPrimaryH) * s});

    for (int i = 0; i < 3; ++i) {
        const float x0 = kPad + i * (chipW + kChipGap);
        m_hits.push_back({kWinCleanWorkingSet + i, x0 * s, kChipTop * s, (x0 + chipW) * s,
                          (kChipTop + kChipH) * s});
    }

    static const int kRowIds[4] = {kWinToggleInterval, kWinToggleThreshold, kWinToggleAutostart, kWinElevate};
    for (int i = 0; i < 4; ++i) {
        const float y0 = kRowTop + i * kRowStep;
        if (i >= 2) {
            // 开机自启 / 权限：整行可点
            m_hits.push_back({kRowIds[i], kRowL * s, y0 * s, kRowR * s, (y0 + kRowH) * s});
            continue;
        }
        const float cy = y0 + kRowH * 0.5f;
        const float toggleRight = kRowR - kCtrlInset;
        const float toggleLeft = toggleRight - kToggleW;
        m_hits.push_back({kRowIds[i], toggleLeft * s, (cy - kToggleH * 0.5f) * s, toggleRight * s,
                          (cy + kToggleH * 0.5f) * s});

        const float stepRight = toggleLeft - kCtrlGap;
        const float stepLeft = stepRight - kStepW;
        const float stepTop = cy - kStepH * 0.5f;
        const float stepBottom = cy + kStepH * 0.5f;
        const int minus = i == 0 ? kIntervalMinus : kThresholdMinus;
        const int value = i == 0 ? kIntervalValue : kThresholdValue;
        const int plus = i == 0 ? kIntervalPlus : kThresholdPlus;
        m_hits.push_back({minus, stepLeft * s, stepTop * s, (stepLeft + kStepZone) * s, stepBottom * s});
        m_hits.push_back({value, (stepLeft + kStepZone) * s, stepTop * s, (stepRight - kStepZone) * s, stepBottom * s});
        m_hits.push_back({plus, (stepRight - kStepZone) * s, stepTop * s, stepRight * s, stepBottom * s});
    }
}

void MainWindow::ApplySize() {
    const float s = m_scale;
    const int contentW = static_cast<int>(std::lround(kW * s));
    const int contentH = static_cast<int>(std::lround(kH * s));
    const int padPx = static_cast<int>(std::lround(kShadowPad * s));
    const int winW = contentW + padPx * 2;
    const int winH = contentH + padPx * 2;

    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    POINT cursor{};
    GetCursorPos(&cursor);
    GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &mi);

    const int left = mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - winW) / 2;
    const int top = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - winH) / 2 - static_cast<int>(30 * s);

    SetWindowPos(m_hwnd, HWND_TOP, left, top, winW, winH, SWP_NOACTIVATE);

    m_shadow.Offset({0.0f, 0.0f, 0.0f});
    m_shadow.Size({static_cast<float>(winW), static_cast<float>(winH)});

    m_plate.Offset({static_cast<float>(padPx), static_cast<float>(padPx), 0.0f});
    m_plate.Size({static_cast<float>(contentW), static_cast<float>(contentH)});
    m_clip.Size({static_cast<float>(contentW), static_cast<float>(contentH)});
    const float rPx = std::round(kRadius * s);
    m_clip.CornerRadius({rPx, rPx});

    const bool glass = m_glassOk && m_theme.transparency;
    m_backdrop.IsVisible(glass);
    if (glass && m_glassBrush) m_backdrop.Brush(m_glassBrush);
    m_tintBrush.Color((glass ? m_theme.tint : m_theme.solidTint).ToWinRT());

    m_content.Offset({static_cast<float>(padPx), static_cast<float>(padPx), 0.0f});
    m_content.Size({static_cast<float>(contentW), static_cast<float>(contentH)});

    Layout();
}

void MainWindow::RedrawAll() {
    RedrawShadow();
    RedrawContent();
}

void MainWindow::RedrawShadow() {
    const float s = m_scale;
    const float padPx = std::round(kShadowPad * s);
    const int winW = static_cast<int>(std::lround(kW * s)) + static_cast<int>(padPx) * 2;
    const int winH = static_cast<int>(std::lround(kH * s)) + static_cast<int>(padPx) * 2;

    if (!m_shadowSurface) {
        m_shadowSurface = m_host->CreateDrawingSurface(winW, winH);
        m_shadowW = winW;
        m_shadowH = winH;
        auto brush = m_host->GetCompositor().CreateSurfaceBrush(m_shadowSurface);
        brush.Stretch(wuc::CompositionStretch::Fill);
        m_shadow.Brush(brush);
    } else if (winW != m_shadowW || winH != m_shadowH) {
        m_shadowSurface.Resize({winW, winH});
        m_shadowW = winW;
        m_shadowH = winH;
    }

    const float rPx = std::round(kRadius * s);
    winrt::com_ptr<ID2D1CommandList> cmd;
    if (auto* resCtx = m_gfx->ResourceContext()) {
        if (SUCCEEDED(resCtx->CreateCommandList(cmd.put())) && cmd) {
            resCtx->SetTarget(cmd.get());
            resCtx->BeginDraw();
            resCtx->Clear(D2D1::ColorF(0, 0, 0, 0));
            winrt::com_ptr<ID2D1SolidColorBrush> black;
            resCtx->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1), black.put());
            const float x0 = padPx;
            const float y0 = padPx;
            resCtx->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(x0, y0, x0 + std::round(kW * s), y0 + std::round(kH * s)), rPx, rPx),
                black.get());
            resCtx->EndDraw();
            resCtx->SetTarget(nullptr);
            cmd->Close();
        }
    }

    const float alpha = m_theme.dark ? 0.52f : 0.26f;
    m_host->Draw(m_shadowSurface, winW, winH, [&](ID2D1DeviceContext* ctx) {
        if (!cmd) return;
        winrt::com_ptr<ID2D1Effect> fx;
        if (SUCCEEDED(ctx->CreateEffect(CLSID_D2D1Shadow, fx.put())) && fx) {
            fx->SetInput(0, cmd.get());
            fx->SetValue(D2D1_SHADOW_PROP_BLUR_STANDARD_DEVIATION, 6.0f * s);
            fx->SetValue(D2D1_SHADOW_PROP_COLOR, D2D1::Vector4F(0.0f, 0.0f, 0.0f, alpha));
            fx->SetValue(D2D1_SHADOW_PROP_OPTIMIZATION, D2D1_SHADOW_OPTIMIZATION_BALANCED);
            ctx->DrawImage(fx.get(), D2D1::Point2F(0.0f, 3.0f * s));
        }
    });
}

void MainWindow::RedrawContent() {
    const float s = m_scale;
    const int wPx = std::max(1, static_cast<int>(std::lround(kW * s)));
    const int hPx = std::max(1, static_cast<int>(std::lround(kH * s)));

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

    const bool dark = m_theme.dark;
    const D2D1_COLOR_F textColor = m_theme.text.ToD2D();
    const MainState st = m_state;

    const D2D1_COLOR_F cardFill = dark ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.055f)
                                       : D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.04f);
    const D2D1_COLOR_F cardEdge = dark ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.07f)
                                       : D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.06f);
    const D2D1_COLOR_F hoverFill = dark ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.10f)
                                        : D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.075f);
    const D2D1_COLOR_F chipFill = dark ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.075f)
                                       : D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.055f);

    m_host->Draw(m_contentSurface, wPx, hPx, [&](ID2D1DeviceContext* ctx) {
        ctx->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

        auto rr = [](D2D1_RECT_F r, float rad) { return D2D1::RoundedRect(r, rad, rad); };

        auto fill = [&](D2D1_RECT_F r, float rad, D2D1_COLOR_F c) {
            winrt::com_ptr<ID2D1SolidColorBrush> b;
            ctx->CreateSolidColorBrush(c, b.put());
            ctx->FillRoundedRectangle(rr(r, rad), b.get());
        };

        auto stroke = [&](D2D1_RECT_F r, float rad, D2D1_COLOR_F c, float w) {
            winrt::com_ptr<ID2D1SolidColorBrush> b;
            ctx->CreateSolidColorBrush(c, b.put());
            ctx->DrawRoundedRectangle(rr(r, rad), b.get(), w);
        };

        auto text = [&](const std::wstring& str, IDWriteTextFormat* fmt, D2D1_RECT_F r, D2D1_COLOR_F c,
                        DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING) {
            if (str.empty() || !fmt) return 0.0f;
            fmt->SetTextAlignment(align);
            winrt::com_ptr<IDWriteTextLayout> layout;
            if (FAILED(m_gfx->DWriteFactory()->CreateTextLayout(str.c_str(), static_cast<UINT32>(str.size()),
                                                                fmt, r.right - r.left, r.bottom - r.top,
                                                                layout.put())) ||
                !layout) {
                return 0.0f;
            }
            winrt::com_ptr<ID2D1SolidColorBrush> b;
            ctx->CreateSolidColorBrush(c, b.put());
            ctx->DrawTextLayout(D2D1::Point2F(r.left, r.top), layout.get(), b.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
            DWRITE_TEXT_METRICS m{};
            layout->GetMetrics(&m);
            return m.width;
        };

        auto textW = [&](const std::wstring& str, IDWriteTextFormat* fmt) {
            if (str.empty() || !fmt) return 0.0f;
            fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            winrt::com_ptr<IDWriteTextLayout> layout;
            if (FAILED(m_gfx->DWriteFactory()->CreateTextLayout(str.c_str(), static_cast<UINT32>(str.size()),
                                                                fmt, 800.0f * s, 80.0f * s, layout.put())) ||
                !layout) {
                return 0.0f;
            }
            DWRITE_TEXT_METRICS m{};
            layout->GetMetrics(&m);
            return m.width;
        };

        // ---------- 外壳 ----------
        LiquidGlass::DrawGlassShell(ctx, D2D1::RectF(0, 0, static_cast<float>(wPx), static_cast<float>(hPx)),
                                    std::round(kRadius * s), dark, s);

        // ---------- 标题栏 ----------
        text(L"RainMem", m_title.get(), D2D1::RectF(kPad * s, 12.0f * s, 200.0f * s, 40.0f * s), textColor);
        {
            const D2D1_RECT_F minRc = D2D1::RectF((kW - kPad - 22.0f - 8.0f - 22.0f) * s, 14.0f * s,
                                                  (kW - kPad - 22.0f - 8.0f) * s, 36.0f * s);
            const D2D1_RECT_F closeRc =
                D2D1::RectF((kW - kPad - 22.0f) * s, 14.0f * s, (kW - kPad) * s, 36.0f * s);
            const float btnR = 6.0f * s;
            if (m_hover == kIdMinimize) fill(minRc, btnR, hoverFill);
            if (m_hover == kIdClose) {
                fill(closeRc, btnR, D2D1::ColorF(1.0f, 0.23f, 0.19f, m_pressed == kIdClose ? 0.95f : 0.80f));
            }
            winrt::com_ptr<ID2D1SolidColorBrush> ib;
            ctx->CreateSolidColorBrush(WithAlpha(textColor, m_hover == kIdMinimize ? 0.95f : 0.62f), ib.put());
            const float cy = 25.0f * s;
            const float mx = (minRc.left + minRc.right) * 0.5f;
            ctx->DrawLine(D2D1::Point2F(mx - 4.5f * s, cy), D2D1::Point2F(mx + 4.5f * s, cy), ib.get(),
                          std::max(1.0f, 1.3f * s));

            winrt::com_ptr<ID2D1SolidColorBrush> xb;
            ctx->CreateSolidColorBrush(WithAlpha(D2D1::ColorF(1, 1, 1), m_hover == kIdClose ? 1.0f : 0.72f),
                                       xb.put());
            const float xx = (closeRc.left + closeRc.right) * 0.5f;
            ctx->DrawLine(D2D1::Point2F(xx - 4.0f * s, cy - 4.0f * s), D2D1::Point2F(xx + 4.0f * s, cy + 4.0f * s),
                          xb.get(), std::max(1.0f, 1.3f * s));
            ctx->DrawLine(D2D1::Point2F(xx + 4.0f * s, cy - 4.0f * s), D2D1::Point2F(xx - 4.0f * s, cy + 4.0f * s),
                          xb.get(), std::max(1.0f, 1.3f * s));
        }

        // ---------- 内存卡片 ----------
        {
            const D2D1_RECT_F hero = D2D1::RectF(kPad * s, kHeroTop * s, (kW - kPad) * s, (kHeroTop + kHeroH) * s);
            fill(hero, 10.0f * s, cardFill);
            stroke(hero, 10.0f * s, cardEdge, std::max(1.0f, 1.0f * s));

            const D2D1_COLOR_F accent = st.percent >= 88 ? kRed : (st.percent >= 75 ? kAmber : kAccent);

            wchar_t num[16]{};
            swprintf_s(num, L"%u", st.percent);
            const float numW = textW(num, m_big.get());
            text(num, m_big.get(),
                 D2D1::RectF((kPad + 18.0f) * s, (kHeroTop + 16.0f) * s, (kW - kPad - 120.0f) * s,
                             (kHeroTop + 80.0f) * s),
                 textColor);
            text(L"%", m_unit.get(),
                 D2D1::RectF((kPad + 18.0f) * s + numW + 4.0f * s, (kHeroTop + 40.0f) * s,
                             (kW - kPad - 40.0f) * s, (kHeroTop + 70.0f) * s),
                 WithAlpha(textColor, 0.55f));

            wchar_t used[64]{};
            swprintf_s(used, L"已用 %.1f GB", st.usedGB);
            text(used, m_body.get(),
                 D2D1::RectF((kW - kPad - 190.0f) * s, (kHeroTop + 18.0f) * s, (kW - kPad - 18.0f) * s,
                             (kHeroTop + 40.0f) * s),
                 WithAlpha(textColor, 0.72f), DWRITE_TEXT_ALIGNMENT_TRAILING);

            wchar_t total[64]{};
            swprintf_s(total, L"总计 %.1f GB", st.totalGB);
            text(total, m_small.get(),
                 D2D1::RectF((kW - kPad - 190.0f) * s, (kHeroTop + 40.0f) * s, (kW - kPad - 18.0f) * s,
                             (kHeroTop + 60.0f) * s),
                 WithAlpha(textColor, 0.42f), DWRITE_TEXT_ALIGNMENT_TRAILING);

            // 进度条
            const float barL = (kPad + 18.0f) * s;
            const float barR = (kW - kPad - 18.0f) * s;
            const float barT = (kHeroTop + 92.0f) * s;
            const float barB = barT + 8.0f * s;
            const float barRad = 4.0f * s;
            fill(D2D1::RectF(barL, barT, barR, barB), barRad,
                 dark ? D2D1::ColorF(1, 1, 1, 0.10f) : D2D1::ColorF(0, 0, 0, 0.08f));
            const float v = ClampF(st.percent / 100.0f, 0.0f, 1.0f);
            const float fillR = barL + std::max(barRad * 2, (barR - barL) * v);
            fill(D2D1::RectF(barL, barT, fillR, barB), barRad, accent);

            text(L"备用列表 " + FormatBytes(st.standby), m_small.get(),
                 D2D1::RectF((kPad + 18.0f) * s, (kHeroTop + 106.0f) * s, (kW - kPad - 130.0f) * s,
                             (kHeroTop + 128.0f) * s),
                 WithAlpha(textColor, 0.42f));
            text(L"系统缓存 " + FormatBytes(st.cache), m_small.get(),
                 D2D1::RectF((kPad + 120.0f) * s, (kHeroTop + 106.0f) * s, (kW - kPad - 18.0f) * s,
                             (kHeroTop + 128.0f) * s),
                 WithAlpha(textColor, 0.42f), DWRITE_TEXT_ALIGNMENT_TRAILING);
        }

        // ---------- 主按钮 ----------
        {
            const D2D1_RECT_F rc = D2D1::RectF(kPad * s, kPrimaryTop * s, (kW - kPad) * s, (kPrimaryTop + kPrimaryH) * s);
            const bool hovered = m_hover == kWinCleanAll && !st.busy;
            const float rad = kPrimaryH * 0.5f * s;

            const D2D1_GRADIENT_STOP stops[2] = {
                {0.0f, D2D1::ColorF(std::min(1.0f, kAccent.r * 1.18f + 0.08f), std::min(1.0f, kAccent.g * 1.16f + 0.08f),
                                    std::min(1.0f, kAccent.b * 1.12f + 0.06f), st.busy ? 0.55f : (hovered ? 0.98f : 0.92f))},
                {1.0f, D2D1::ColorF(kAccent.r * 0.86f, kAccent.g * 0.86f, kAccent.b * 0.94f,
                                    st.busy ? 0.5f : (hovered ? 0.95f : 0.86f))},
            };
            winrt::com_ptr<ID2D1GradientStopCollection> cols;
            if (SUCCEEDED(ctx->CreateGradientStopCollection(stops, 2, cols.put())) && cols) {
                winrt::com_ptr<ID2D1LinearGradientBrush> bg;
                if (SUCCEEDED(ctx->CreateLinearGradientBrush(
                        D2D1::LinearGradientBrushProperties(D2D1::Point2F(rc.left, rc.top),
                                                            D2D1::Point2F(rc.left, rc.bottom)),
                        cols.get(), bg.put())) &&
                    bg) {
                    ctx->FillRoundedRectangle(rr(rc, rad), bg.get());
                }
            }
            // 顶面高光 + 棱镜描边
            {
                const D2D1_GRADIENT_STOP sheen[2] = {
                    {0.0f, D2D1::ColorF(1, 1, 1, hovered ? 0.26f : 0.16f)},
                    {1.0f, D2D1::ColorF(1, 1, 1, 0.0f)},
                };
                winrt::com_ptr<ID2D1GradientStopCollection> sc;
                if (SUCCEEDED(ctx->CreateGradientStopCollection(sheen, 2, sc.put())) && sc) {
                    winrt::com_ptr<ID2D1LinearGradientBrush> sb;
                    if (SUCCEEDED(ctx->CreateLinearGradientBrush(
                            D2D1::LinearGradientBrushProperties(D2D1::Point2F(rc.left, rc.top),
                                                                D2D1::Point2F(rc.left, rc.top + (rc.bottom - rc.top) * 0.7f)),
                            sc.get(), sb.put())) &&
                        sb) {
                        ctx->FillRoundedRectangle(rr(rc, rad), sb.get());
                    }
                }
                stroke(D2D1::RectF(rc.left + 0.5f * s, rc.top + 0.5f * s, rc.right - 0.5f * s, rc.bottom - 0.5f * s),
                       rad, D2D1::ColorF(1, 1, 1, hovered ? 0.40f : 0.22f), std::max(1.0f, 1.0f * s));
            }

            const std::wstring label = st.busy ? L"正在清理…" : L"立即清理物理内存";
            text(label, m_value.get(), D2D1::RectF(rc.left, rc.top, rc.right, rc.bottom), D2D1::ColorF(1, 1, 1, 1),
                 DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        // ---------- 三个分项 ----------
        {
            const float chipW = (kW - kPad * 2.0f - kChipGap * 2.0f) / 3.0f;
            const wchar_t* labels[3] = {L"清理工作集", L"清理系统缓存", L"清空备用列表"};
            for (int i = 0; i < 3; ++i) {
                const int id = kWinCleanWorkingSet + i;
                // 工作集和备用列表要管理员权限
                const bool needAdmin = (i == 0 || i == 2);
                const bool enabled = !st.busy && (!needAdmin || st.admin);
                const float x0 = kPad + i * (chipW + kChipGap);
                const D2D1_RECT_F rc = D2D1::RectF(x0 * s, kChipTop * s, (x0 + chipW) * s, (kChipTop + kChipH) * s);
                const float rad = 9.0f * s;
                const bool hovered = enabled && m_hover == id;
                fill(rc, rad, hovered ? hoverFill : chipFill);
                stroke(rc, rad, cardEdge, std::max(1.0f, 1.0f * s));
                const D2D1_COLOR_F fg = enabled ? WithAlpha(textColor, hovered ? 0.95f : 0.82f)
                                                : WithAlpha(textColor, 0.32f);
                text(needAdmin && !st.admin ? std::wstring(labels[i]) + L"*" : labels[i], m_small.get(),
                     D2D1::RectF(rc.left, rc.top, rc.right, rc.bottom), fg, DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        }

        // ---------- 设置 ----------
        text(L"设置", m_section.get(),
             D2D1::RectF(kPad * s, kSectionTop * s, (kW - kPad) * s, (kSectionTop + 18.0f) * s),
             WithAlpha(textColor, 0.45f));

        auto rowBg = [&](int id, float y0) {
            const D2D1_RECT_F rc = D2D1::RectF((kPad - 8.0f) * s, y0 * s, (kW - kPad + 8.0f) * s, (y0 + kRowH) * s);
            if (m_hover == id) fill(rc, 8.0f * s, hoverFill);
            return rc;
        };

        auto toggle = [&](D2D1_RECT_F rc, bool on) {
            const float h = 22.0f * s;
            const float w = 38.0f * s;
            const float y = (rc.top + rc.bottom) * 0.5f - h * 0.5f;
            const D2D1_RECT_F track = D2D1::RectF(rc.right - w, y, rc.right, y + h);
            const float rad = h * 0.5f;
            fill(track, rad, on ? WithAlpha(kAccent, 0.95f) : (dark ? D2D1::ColorF(1, 1, 1, 0.16f)
                                                                    : D2D1::ColorF(0, 0, 0, 0.14f)));
            const float knob = h - 4.0f * s;
            const float cx = on ? track.right - 2.0f * s - knob : track.left + 2.0f * s;
            fill(D2D1::RectF(cx, y + 2.0f * s, cx + knob, y + 2.0f * s + knob), knob * 0.5f,
                 D2D1::ColorF(1, 1, 1, 0.96f));
        };

        // 步进器：左减 / 中间数值（可点进去直接敲键盘）/ 右加
        auto stepper = [&](float y0, int value, const std::wstring& unit, bool enabled, int idMinus, int idValue,
                           int idPlus) {
            const float cy = y0 + kRowH * 0.5f;
            const float stepRight = kRowR - kCtrlInset - kToggleW - kCtrlGap;
            const float stepLeft = stepRight - kStepW;
            const D2D1_RECT_F rc = D2D1::RectF(stepLeft * s, (cy - kStepH * 0.5f) * s, stepRight * s,
                                               (cy + kStepH * 0.5f) * s);
            const float rad = kStepH * 0.5f * s;
            const float zone = kStepZone * s;
            fill(rc, rad, dark ? D2D1::ColorF(1, 1, 1, enabled ? 0.075f : 0.035f)
                               : D2D1::ColorF(0, 0, 0, enabled ? 0.05f : 0.025f));
            stroke(rc, rad, cardEdge, std::max(1.0f, 1.0f * s));
            if (enabled && m_hover == idMinus) {
                fill(D2D1::RectF(rc.left, rc.top, rc.left + zone, rc.bottom), rad, hoverFill);
            }
            if (enabled && m_hover == idPlus) {
                fill(D2D1::RectF(rc.right - zone, rc.top, rc.right, rc.bottom), rad, hoverFill);
            }

            winrt::com_ptr<ID2D1SolidColorBrush> gb;
            ctx->CreateSolidColorBrush(WithAlpha(textColor, enabled ? 0.72f : 0.26f), gb.put());
            const float cyPx = (rc.top + rc.bottom) * 0.5f;
            const float half = 4.5f * s;
            const float penW = std::max(1.0f, 1.4f * s);
            const float lx = rc.left + zone * 0.5f;
            const float rx = rc.right - zone * 0.5f;
            ctx->DrawLine(D2D1::Point2F(lx - half, cyPx), D2D1::Point2F(lx + half, cyPx), gb.get(), penW);
            ctx->DrawLine(D2D1::Point2F(rx - half, cyPx), D2D1::Point2F(rx + half, cyPx), gb.get(), penW);
            ctx->DrawLine(D2D1::Point2F(rx, cyPx - half), D2D1::Point2F(rx, cyPx + half), gb.get(), penW);

            const bool editing = m_editId == idValue;
            const std::wstring shown = editing ? (m_editText + L"|") : (std::to_wstring(value) + unit);
            text(shown, m_value.get(), D2D1::RectF(rc.left + zone, rc.top, rc.right - zone, rc.bottom),
                 WithAlpha(textColor, !enabled ? 0.32f : (editing ? 1.0f : 0.85f)), DWRITE_TEXT_ALIGNMENT_CENTER);
        };

        // 定时清理
        {
            const float y0 = kRowTop;
            const float cy = y0 + kRowH * 0.5f;
            const float toggleRight = kRowR - kCtrlInset;
            const float toggleLeft = toggleRight - kToggleW;
            const D2D1_RECT_F toggleRc = D2D1::RectF(toggleLeft * s, (cy - kToggleH * 0.5f) * s, toggleRight * s,
                                                     (cy + kToggleH * 0.5f) * s);
            text(L"定时清理", m_body.get(),
                 D2D1::RectF((kRowL + 14.0f) * s, y0 * s, (toggleLeft - 140.0f) * s, (y0 + kRowH) * s),
                 WithAlpha(textColor, st.intervalOn ? 0.92f : 0.55f));
            stepper(y0, st.intervalMinutes, L" 分钟", st.intervalOn, kIntervalMinus, kIntervalValue, kIntervalPlus);
            toggle(toggleRc, st.intervalOn);
        }

        // 阈值清理
        {
            const float y0 = kRowTop + kRowStep;
            const float cy = y0 + kRowH * 0.5f;
            const float toggleRight = kRowR - kCtrlInset;
            const float toggleLeft = toggleRight - kToggleW;
            const D2D1_RECT_F toggleRc = D2D1::RectF(toggleLeft * s, (cy - kToggleH * 0.5f) * s, toggleRight * s,
                                                     (cy + kToggleH * 0.5f) * s);
            text(L"阈值清理", m_body.get(),
                 D2D1::RectF((kRowL + 14.0f) * s, y0 * s, (toggleLeft - 140.0f) * s, (y0 + kRowH) * s),
                 WithAlpha(textColor, st.thresholdOn ? 0.92f : 0.55f));
            stepper(y0, st.threshold, L"%", st.thresholdOn, kThresholdMinus, kThresholdValue, kThresholdPlus);
            toggle(toggleRc, st.thresholdOn);
        }

        // 开机自启
        {
            const float y0 = kRowTop + kRowStep * 2.0f;
            const D2D1_RECT_F rc = rowBg(kWinToggleAutostart, y0);
            const float cy = y0 + kRowH * 0.5f;
            const float toggleRight = kRowR - kCtrlInset;
            const float toggleLeft = toggleRight - kToggleW;
            text(L"开机自启", m_body.get(), D2D1::RectF(rc.left + 14.0f * s, rc.top, rc.right - 150.0f * s, rc.bottom),
                 WithAlpha(textColor, 0.92f));
            text(L"登录即以管理员权限启动", m_small.get(),
                 D2D1::RectF(rc.left + 14.0f * s, rc.top, (toggleLeft - kCtrlGap) * s, rc.bottom),
                 WithAlpha(textColor, 0.35f), DWRITE_TEXT_ALIGNMENT_TRAILING);
            toggle(D2D1::RectF(toggleLeft * s, (cy - kToggleH * 0.5f) * s, toggleRight * s,
                               (cy + kToggleH * 0.5f) * s),
                   st.autostart);
        }

        // 权限
        {
            const float y0 = kRowTop + kRowStep * 3.0f;
            const D2D1_RECT_F rc = rowBg(kWinElevate, y0);
            if (st.admin) {
                text(L"已以管理员运行", m_body.get(),
                     D2D1::RectF(rc.left + 14.0f * s, rc.top, rc.right - 150.0f * s, rc.bottom),
                     WithAlpha(textColor, 0.55f));
                text(L"全部清理可用", m_small.get(), D2D1::RectF(rc.left, rc.top, rc.right - 14.0f * s, rc.bottom),
                     WithAlpha(textColor, 0.35f), DWRITE_TEXT_ALIGNMENT_TRAILING);
            } else {
                text(L"以管理员身份重启", m_body.get(),
                     D2D1::RectF(rc.left + 14.0f * s, rc.top, rc.right - 150.0f * s, rc.bottom),
                     WithAlpha(textColor, 0.92f));
                text(L"备用列表 / 工作集 需要", m_small.get(),
                     D2D1::RectF(rc.left + 14.0f * s, rc.top, rc.right - 34.0f * s, rc.bottom),
                     D2D1::ColorF(kAmber.r, kAmber.g, kAmber.b, 0.85f), DWRITE_TEXT_ALIGNMENT_TRAILING);
                winrt::com_ptr<ID2D1SolidColorBrush> cb;
                ctx->CreateSolidColorBrush(WithAlpha(textColor, 0.40f), cb.put());
                const float ax = (kW - kPad - 18.0f) * s;
                const float cy = (rc.top + rc.bottom) * 0.5f;
                ctx->DrawLine(D2D1::Point2F(ax - 3.0f * s, cy - 4.0f * s), D2D1::Point2F(ax + 1.0f * s, cy),
                              cb.get(), std::max(1.0f, 1.4f * s));
                ctx->DrawLine(D2D1::Point2F(ax + 1.0f * s, cy), D2D1::Point2F(ax - 3.0f * s, cy + 4.0f * s),
                              cb.get(), std::max(1.0f, 1.4f * s));
            }
        }

        // ---------- 页脚 ----------
        {
            const std::wstring left = st.lastResult.empty() ? L"双击托盘图标或 Ctrl+Alt+M 立即清理" : st.lastResult;
            text(left, m_small.get(),
                 D2D1::RectF(kPad * s, kFooterTop * s, (kW - kPad - 90.0f) * s, (kFooterTop + 20.0f) * s),
                 WithAlpha(textColor, 0.40f));
            text(L"RainMem " + st.version, m_small.get(),
                 D2D1::RectF((kW - kPad - 160.0f) * s, kFooterTop * s, (kW - kPad) * s, (kFooterTop + 20.0f) * s),
                 WithAlpha(textColor, 0.28f), DWRITE_TEXT_ALIGNMENT_TRAILING);
        }
    });
}

int MainWindow::ValueFor(int id) const {
    if (id == kIntervalValue) return m_state.intervalMinutes;
    if (id == kThresholdValue) return m_state.threshold;
    return 0;
}

void MainWindow::StepValue(int id, int delta) {
    if (id == kIntervalValue) {
        const int next = std::clamp(m_state.intervalMinutes + delta, 1, 1440);
        m_state.intervalMinutes = next;
        m_state.intervalOn = true;
        if (m_onAction) m_onAction(kWinSetInterval, next);
    } else if (id == kThresholdValue) {
        const int next = std::clamp(m_state.threshold + delta, 50, 95);
        m_state.threshold = next;
        m_state.thresholdOn = true;
        if (m_onAction) m_onAction(kWinSetThreshold, next);
    }
    RedrawContent();
}

void MainWindow::BeginEdit(int id) {
    if (id != kIntervalValue && id != kThresholdValue) return;
    m_editId = id;
    m_editText = std::to_wstring(ValueFor(id));
    m_editFresh = true;
    RedrawContent();
}

void MainWindow::CommitEdit() {
    if (m_editId == 0) return;
    const int id = m_editId;
    const std::wstring typed = m_editText;
    m_editId = 0;
    m_editText.clear();
    m_editFresh = true;

    if (!typed.empty()) {
        const int value = _wtoi(typed.c_str());
        if (id == kIntervalValue) {
            const int next = std::clamp(value, 1, 1440);
            m_state.intervalMinutes = next;
            m_state.intervalOn = true;
            if (m_onAction) m_onAction(kWinSetInterval, next);
        } else {
            const int next = std::clamp(value, 50, 95);
            m_state.threshold = next;
            m_state.thresholdOn = true;
            if (m_onAction) m_onAction(kWinSetThreshold, next);
        }
    }
    RedrawContent();
}

void MainWindow::CancelEdit() {
    if (m_editId == 0) return;
    m_editId = 0;
    m_editText.clear();
    m_editFresh = true;
    RedrawContent();
}

int MainWindow::HitAt(float xDip, float yDip) const {
    const float s = m_scale;
    const float x = xDip * s;
    const float y = yDip * s;
    for (const Hit& h : m_hits) {
        if (x >= h.x0 && x <= h.x1 && y >= h.y0 && y <= h.y1) return h.id;
    }
    return 0;
}

void MainWindow::UpdateHover(float xDip, float yDip) {
    const int id = HitAt(xDip, yDip);
    if (id == m_hover) return;
    m_hover = id;
    RedrawContent();
}

void MainWindow::ShowNearCursor() {
    if (!m_hwnd) return;

    POINT cursor{};
    GetCursorPos(&cursor);
    const float scale = std::max(1.0f, ScaleForCaret(cursor));
    const Theme theme = Theme::Detect();

    bool needRebuild = false;
    if (std::fabs(scale - m_scale) > 0.01f) {
        m_scale = scale;
        needRebuild = true;
        m_glassOk = false;
        if (m_host->HasBackdropBrush()) {
            try {
                m_glassBrush = RenderFx::CreateFrostedBackdropBrush(m_host->GetCompositor(), m_host->HostBackdrop(),
                                                                    28.0f * m_scale, 1.94f);
                m_glassOk = true;
            } catch (const winrt::hresult_error& e) {
                LOG(L"主界面玻璃画刷创建失败 0x%08X", static_cast<unsigned>(e.code().value));
            }
        }
    }
    if (theme.dark != m_theme.dark || theme.transparency != m_theme.transparency) {
        m_theme = theme;
        needRebuild = true;
    }
    m_theme = theme;

    if (needRebuild) RebuildTextFormats();

    ApplySize();
    m_hover = 0;
    m_pressed = 0;
    RedrawAll();

    m_visible = true;
    ShowWindow(m_hwnd, SW_SHOWNORMAL);
    ForceForeground(m_hwnd);
    LOG(L"主界面打开：scale=%.2f glass=%d", m_scale, m_glassOk ? 1 : 0);
}

void MainWindow::Hide() {
    if (!m_visible) return;
    m_visible = false;
    m_hover = 0;
    m_pressed = 0;
    m_editId = 0;
    m_editText.clear();
    ShowWindow(m_hwnd, SW_HIDE);
    LOG(L"主界面关闭");
}

void MainWindow::SetTheme(const Theme& theme) { m_theme = theme; }

void MainWindow::Sync(const MainState& state) {
    const bool changed = state.percent != m_state.percent || state.usedGB != m_state.usedGB ||
                         state.totalGB != m_state.totalGB || state.standby != m_state.standby ||
                         state.cache != m_state.cache || state.intervalOn != m_state.intervalOn ||
                         state.intervalMinutes != m_state.intervalMinutes ||
                         state.thresholdOn != m_state.thresholdOn ||
                         state.threshold != m_state.threshold || state.autostart != m_state.autostart ||
                         state.admin != m_state.admin || state.busy != m_state.busy ||
                         state.lastResult != m_state.lastResult || state.version != m_state.version;
    m_state = state;
    if (changed && m_visible) RedrawContent();
}

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(hwnd, msg, wParam, lParam)
                : DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT MainWindow::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_NCHITTEST: {
            const POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            POINT client = pt;
            ScreenToClient(hwnd, &client);
            const float s = m_scale;
            const float padPx = std::round(kShadowPad * s);
            const float xDip = (static_cast<float>(client.x) - padPx) / s;
            const float yDip = (static_cast<float>(client.y) - padPx) / s;
            if (yDip >= 0.0f && yDip <= kHeaderH && HitAt(xDip, yDip) == 0) return HTCAPTION;
            return HTCLIENT;
        }

        case WM_SETCURSOR: {
            if (LOWORD(lParam) == HTCLIENT) {
                POINT pt{};
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                const float s = m_scale;
                const float padPx = std::round(kShadowPad * s);
                const int id = HitAt((pt.x - padPx) / s, (pt.y - padPx) / s);
                if (id != 0) {
                    SetCursor(LoadCursorW(nullptr, IDC_HAND));
                    return TRUE;
                }
            }
            break;
        }

        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            const float s = m_scale;
            const float padPx = std::round(kShadowPad * s);
            UpdateHover((GET_X_LPARAM(lParam) - padPx) / s, (GET_Y_LPARAM(lParam) - padPx) / s);
            return 0;
        }

        case WM_MOUSELEAVE:
            if (m_hover != 0) {
                m_hover = 0;
                RedrawContent();
            }
            return 0;

        case WM_LBUTTONDOWN: {
            const float s = m_scale;
            const float padPx = std::round(kShadowPad * s);
            m_pressed = HitAt((GET_X_LPARAM(lParam) - padPx) / s, (GET_Y_LPARAM(lParam) - padPx) / s);
            if (m_pressed == kIdClose || m_pressed == kIdMinimize) RedrawContent();
            return 0;
        }

        case WM_LBUTTONUP: {
            const float s = m_scale;
            const float padPx = std::round(kShadowPad * s);
            const int id = HitAt((GET_X_LPARAM(lParam) - padPx) / s, (GET_Y_LPARAM(lParam) - padPx) / s);
            const int pressed = m_pressed;
            m_pressed = 0;
            if (id == 0 || id != pressed) {
                RedrawContent();
                return 0;
            }
            if (id == kIdClose || id == kIdMinimize) {
                CancelEdit();
                Hide();
                return 0;
            }
            if (m_editId != 0 && id != m_editId) CommitEdit();
            if (id == kIntervalMinus) {
                StepValue(kIntervalValue, -5);
                return 0;
            }
            if (id == kIntervalPlus) {
                StepValue(kIntervalValue, 5);
                return 0;
            }
            if (id == kThresholdMinus) {
                StepValue(kThresholdValue, -5);
                return 0;
            }
            if (id == kThresholdPlus) {
                StepValue(kThresholdValue, 5);
                return 0;
            }
            if (id == kIntervalValue || id == kThresholdValue) {
                BeginEdit(id);
                return 0;
            }
            if (id == kWinToggleInterval) {
                if (m_onAction) m_onAction(kWinToggleInterval, m_state.intervalOn ? 0 : 1);
                return 0;
            }
            if (id == kWinToggleThreshold) {
                if (m_onAction) m_onAction(kWinToggleThreshold, m_state.thresholdOn ? 0 : 1);
                return 0;
            }
            if (m_onAction) m_onAction(id, 0);
            return 0;
        }

        case WM_CHAR: {
            if (m_editId == 0) break;
            const wchar_t ch = static_cast<wchar_t>(wParam);
            if (ch >= L'0' && ch <= L'9') {
                if (m_editFresh) {
                    m_editText.clear();
                    m_editFresh = false;
                }
                if (m_editText.size() < 4) m_editText.push_back(ch);
                RedrawContent();
            } else if (ch == 8) {  // 退格
                if (m_editFresh) {
                    m_editText.clear();
                    m_editFresh = false;
                } else if (!m_editText.empty()) {
                    m_editText.pop_back();
                }
                RedrawContent();
            } else if (ch == 13) {
                CommitEdit();
            } else if (ch == 27) {
                CancelEdit();
            }
            return 0;
        }

        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                if (m_editId != 0) {
                    CancelEdit();
                    return 0;
                }
                Hide();
                return 0;
            }
            if (wParam == VK_RETURN && m_editId != 0) {
                CommitEdit();
                return 0;
            }
            break;

        case WM_KILLFOCUS:
            if (m_editId != 0) CommitEdit();
            return 0;

        case WM_CLOSE:
            Hide();
            return 0;

        case WM_DPICHANGED:
            if (m_visible) {
                const float scale = static_cast<float>(LOWORD(wParam)) / 96.0f;
                if (std::fabs(scale - m_scale) > 0.01f) {
                    m_scale = std::max(1.0f, scale);
                    RebuildTextFormats();
                    ApplySize();
                    RedrawAll();
                }
            }
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}