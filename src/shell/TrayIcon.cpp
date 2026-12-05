#include "pch.h"

#include "core/Log.h"
#include "shell/TrayIcon.h"

namespace {

struct Bgra {
    float b, g, r, a;
};

Bgra AccentFor(unsigned percent) {
    if (percent >= 88) return {0.19f, 0.23f, 1.00f, 1.0f};   // #FF3B30
    if (percent >= 75) return {0.00f, 0.58f, 1.00f, 1.0f};   // #FF9500
    return {1.00f, 0.52f, 0.04f, 1.0f};                      // #0A84FF
}

}  // namespace

TrayIcon::~TrayIcon() { Destroy(); }

HICON TrayIcon::RenderIcon(unsigned percent) {
    int size = GetSystemMetrics(SM_CXSMICON);
    if (size < 16) size = 16;
    if (size > 64) size = 64;

    BITMAPV5HEADER header{};
    header.bV5Size = sizeof(header);
    header.bV5Width = size;
    header.bV5Height = -size;  // 自上而下
    header.bV5Planes = 1;
    header.bV5BitCount = 32;
    header.bV5Compression = BI_BITFIELDS;
    header.bV5RedMask = 0x00FF0000;
    header.bV5GreenMask = 0x0000FF00;
    header.bV5BlueMask = 0x000000FF;
    header.bV5AlphaMask = 0xFF000000;

    HDC hdc = CreateCompatibleDC(nullptr);
    if (!hdc) return nullptr;

    void* bits = nullptr;
    HBITMAP color = CreateDIBSection(hdc, reinterpret_cast<BITMAPINFO*>(&header), DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!color || !bits) {
        DeleteDC(hdc);
        if (color) DeleteObject(color);
        return nullptr;
    }

    auto* pixels = static_cast<uint32_t*>(bits);
    std::memset(pixels, 0, sizeof(uint32_t) * static_cast<size_t>(size) * static_cast<size_t>(size));

    const float center = size * 0.5f;
    const float outer = size * 0.46f;
    const float thickness = std::max(2.0f, size * 0.17f);
    const float inner = outer - thickness;
    const float progress = std::min(100u, percent) / 100.0f;
    const Bgra accent = AccentFor(percent);
    const float trackA = 0.32f;

    constexpr int kSamples = 4;
    constexpr float kStep = 1.0f / kSamples;

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float sumB = 0, sumG = 0, sumR = 0, sumA = 0;
            for (int sy = 0; sy < kSamples; ++sy) {
                for (int sx = 0; sx < kSamples; ++sx) {
                    const float px = x + (sx + 0.5f) * kStep - center;
                    const float py = y + (sy + 0.5f) * kStep - center;
                    const float dist = std::sqrt(px * px + py * py);
                    const float edge = std::min(dist - inner, outer - dist);
                    if (edge <= 0.0f) continue;
                    const float coverage = std::min(1.0f, edge / 0.75f);

                    float angle = std::atan2(px, -py) * 57.2957795f;  // 0 = 12 点，顺时针
                    if (angle < 0.0f) angle += 360.0f;
                    const bool onArc = (angle / 360.0f) <= progress;

                    const float alpha = (onArc ? accent.a : trackA) * coverage;
                    if (onArc) {
                        sumB += accent.b * alpha;
                        sumG += accent.g * alpha;
                        sumR += accent.r * alpha;
                    } else {
                        sumB += 0.55f * alpha;
                        sumG += 0.55f * alpha;
                        sumR += 0.55f * alpha;
                    }
                    sumA += alpha;
                }
            }
            constexpr float norm = 1.0f / (kSamples * kSamples);
            const float a = sumA * norm;
            if (a <= 0.001f) continue;
            const uint8_t outB = static_cast<uint8_t>(std::min(255.0f, sumB * norm * 255.0f));
            const uint8_t outG = static_cast<uint8_t>(std::min(255.0f, sumG * norm * 255.0f));
            const uint8_t outR = static_cast<uint8_t>(std::min(255.0f, sumR * norm * 255.0f));
            const uint8_t outA = static_cast<uint8_t>(std::min(255.0f, a * 255.0f));
            pixels[static_cast<size_t>(y) * size + x] =
                (static_cast<uint32_t>(outA) << 24) | (static_cast<uint32_t>(outR) << 16) |
                (static_cast<uint32_t>(outG) << 8) | outB;
        }
    }

    HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);
    ICONINFO info{};
    info.fIcon = TRUE;
    info.hbmMask = mask;
    info.hbmColor = color;
    HICON icon = CreateIconIndirect(&info);

    DeleteObject(color);
    if (mask) DeleteObject(mask);
    DeleteDC(hdc);
    return icon;
}

bool TrayIcon::Create(HWND hwnd, UINT id, UINT callbackMessage) {
    m_nid = NOTIFYICONDATAW{};
    m_nid.cbSize = sizeof(m_nid);
    m_nid.hWnd = hwnd;
    m_nid.uID = id;
    m_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    m_nid.uCallbackMessage = callbackMessage;
    m_nid.hIcon = RenderIcon(0);
    wcscpy_s(m_nid.szTip, L"RainMem");

    if (!Shell_NotifyIconW(NIM_ADD, &m_nid)) {
        LOG(L"托盘图标添加失败 err=%lu", GetLastError());
        if (m_nid.hIcon) DestroyIcon(m_nid.hIcon);
        return false;
    }
    m_nid.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &m_nid);

    if (m_icon) DestroyIcon(m_icon);
    m_icon = m_nid.hIcon;
    m_bucket = 0;
    return true;
}

void TrayIcon::Destroy() {
    if (m_nid.hWnd) Shell_NotifyIconW(NIM_DELETE, &m_nid);
    if (m_icon) DestroyIcon(m_icon);
    if (m_nid.hIcon && m_nid.hIcon != m_icon) DestroyIcon(m_nid.hIcon);
    m_icon = nullptr;
    m_nid.hIcon = nullptr;
}

void TrayIcon::SetUsage(unsigned percent) {
    const unsigned bucket = percent / 5;
    if (bucket == m_bucket) return;
    m_bucket = bucket;

    HICON icon = RenderIcon(percent);
    if (!icon) return;
    HICON old = m_icon;
    m_icon = icon;
    m_nid.hIcon = icon;
    m_nid.uFlags = NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    Shell_NotifyIconW(NIM_MODIFY, &m_nid);
    if (old) DestroyIcon(old);
}

void TrayIcon::SetTooltip(const std::wstring& text) {
    wcsncpy_s(m_nid.szTip, text.c_str(), _TRUNCATE);
    m_nid.hIcon = m_icon;
    m_nid.uFlags = NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    Shell_NotifyIconW(NIM_MODIFY, &m_nid);
}

void TrayIcon::ShowBalloon(const std::wstring& title, const std::wstring& text, DWORD flags) {
    m_nid.uFlags = NIF_INFO;
    m_nid.dwInfoFlags = flags;
    m_nid.uTimeout = 4000;
    wcsncpy_s(m_nid.szInfoTitle, title.c_str(), _TRUNCATE);
    wcsncpy_s(m_nid.szInfo, text.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &m_nid);
}

void TrayIcon::SetVisible(bool visible) {
    m_nid.uFlags = 0;
    Shell_NotifyIconW(visible ? NIM_ADD : NIM_DELETE, &m_nid);
    if (visible) {
        m_nid.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &m_nid);
    }
}