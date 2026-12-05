#include "pch.h"

#include "app/Theme.h"

namespace {

bool ReadPersonalizeDword(const wchar_t* name, DWORD fallback) {
    DWORD val = fallback;
    DWORD size = sizeof(val);
    const LSTATUS st = RegGetValueW(HKEY_CURRENT_USER,
                                    L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", name,
                                    RRF_RT_REG_DWORD, nullptr, &val, &size);
    if (st != ERROR_SUCCESS) return fallback != 0;
    return val != 0;
}

bool IsHighContrastActive() {
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof(hc);
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) &&
           (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
}

}  // namespace

Theme Theme::Dark(bool transparency) {
    Theme t;
    t.dark = true;
    t.transparency = transparency;
    t.tint = {20, 24, 34, 118};
    t.solidTint = {34, 36, 44, 242};
    t.separator = {255, 255, 255, 76};
    t.text = {248, 250, 255, 255};
    return t;
}

Theme Theme::Light(bool transparency) {
    Theme t;
    t.dark = false;
    t.transparency = transparency;
    t.tint = {246, 250, 255, 142};
    t.solidTint = {246, 248, 252, 246};
    t.separator = {18, 24, 38, 52};
    t.text = {20, 22, 28, 255};
    return t;
}

Theme Theme::Detect() {
    const bool lightApps = ReadPersonalizeDword(L"AppsUseLightTheme", 1);
    bool transparency = ReadPersonalizeDword(L"EnableTransparency", 1);
    if (IsHighContrastActive()) transparency = false;
    return lightApps ? Light(transparency) : Dark(transparency);
}