#pragma once

// 与 RainDock 同一套主题色（液态玻璃 dark / light）。

#include <d2d1.h>
#include <winrt/Windows.UI.h>

#include <cstdint>

struct RgbaColor {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 255;

    D2D1_COLOR_F ToD2D() const {
        return D2D1::ColorF(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
    }

    winrt::Windows::UI::Color ToWinRT() const {
        return winrt::Windows::UI::ColorHelper::FromArgb(a, r, g, b);
    }
};

struct Theme {
    bool dark = true;
    bool transparency = true;

    RgbaColor tint{};
    RgbaColor solidTint{};
    RgbaColor separator{};
    RgbaColor text{};

    static Theme Detect();
    static Theme Dark(bool transparency);
    static Theme Light(bool transparency);
};