#pragma once

// 取自 RainDock (GPL-3.0)：iOS 26 / macOS Tahoe 液态玻璃外壳绘制。
// 无生硬外框线，靠顶部弧面高光 + 底部环境反光 + 对角菲涅耳棱镜描边撑体积感。

#include <algorithm>
#include <cmath>

namespace LiquidGlass {

inline void DrawGlassShell(ID2D1DeviceContext* ctx, const D2D1_RECT_F& rect, float radius, bool dark,
                           float dpiScale) {
    if (!ctx) return;
    const float w = rect.right - rect.left;
    const float h = rect.bottom - rect.top;
    if (w <= 2.0f || h <= 2.0f) return;

    const float r = std::min(radius, std::min(w, h) * 0.49f);
    const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rect, r, r);

    // 1. 顶部曲面光学折射高光
    {
        const D2D1_GRADIENT_STOP sheenStops[3] = {
            {0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, dark ? 0.16f : 0.42f)},
            {0.34f, D2D1::ColorF(0.92f, 0.96f, 1.0f, dark ? 0.04f : 0.12f)},
            {1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f)},
        };
        winrt::com_ptr<ID2D1GradientStopCollection> col;
        if (SUCCEEDED(ctx->CreateGradientStopCollection(sheenStops, 3, col.put())) && col) {
            winrt::com_ptr<ID2D1LinearGradientBrush> sheen;
            if (SUCCEEDED(ctx->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(D2D1::Point2F(rect.left, rect.top),
                                                        D2D1::Point2F(rect.left, rect.top + h * 0.62f)),
                    col.get(), sheen.put())) &&
                sheen) {
                ctx->FillRoundedRectangle(rr, sheen.get());
            }
        }
    }

    // 2. 底部柔光回弹
    {
        const D2D1_GRADIENT_STOP botStops[2] = {
            {0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f)},
            {1.0f, D2D1::ColorF(0.84f, 0.92f, 1.0f, dark ? 0.055f : 0.16f)},
        };
        winrt::com_ptr<ID2D1GradientStopCollection> col;
        if (SUCCEEDED(ctx->CreateGradientStopCollection(botStops, 2, col.put())) && col) {
            winrt::com_ptr<ID2D1LinearGradientBrush> bot;
            if (SUCCEEDED(ctx->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(D2D1::Point2F(rect.left, rect.bottom - h * 0.28f),
                                                        D2D1::Point2F(rect.left, rect.bottom)),
                    col.get(), bot.put())) &&
                bot) {
                ctx->FillRoundedRectangle(rr, bot.get());
            }
        }
    }

    // 3. 对角菲涅耳棱镜高光描边
    const float stroke = std::max(1.0f, 1.15f * dpiScale);
    const float inset = stroke * 0.55f;
    const D2D1_ROUNDED_RECT rimRR = D2D1::RoundedRect(
        D2D1::RectF(rect.left + inset, rect.top + inset, rect.right - inset, rect.bottom - inset),
        std::max(1.0f, r - inset), std::max(1.0f, r - inset));

    const D2D1_GRADIENT_STOP rimStops[4] = {
        {0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, dark ? 0.58f : 0.90f)},
        {0.34f, D2D1::ColorF(0.88f, 0.94f, 1.0f, dark ? 0.14f : 0.34f)},
        {0.70f, D2D1::ColorF(0.86f, 0.92f, 1.0f, dark ? 0.10f : 0.28f)},
        {1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, dark ? 0.34f : 0.72f)},
    };
    winrt::com_ptr<ID2D1GradientStopCollection> col;
    if (SUCCEEDED(ctx->CreateGradientStopCollection(rimStops, 4, col.put())) && col) {
        winrt::com_ptr<ID2D1LinearGradientBrush> rim;
        if (SUCCEEDED(ctx->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(rect.left, rect.top),
                                                    D2D1::Point2F(rect.right, rect.bottom)),
                col.get(), rim.put())) &&
            rim) {
            ctx->DrawRoundedRectangle(rimRR, rim.get(), stroke);
        }
    }
}

}  // namespace LiquidGlass