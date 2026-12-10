#include "pch.h"

#include "core/Log.h"
#include "render/CompositionHost.h"
#include "render/GraphicsDevice.h"

#include <wincodec.h>

namespace {

constexpr wchar_t kSetupClass[] = L"RainMemSetupWindow";
constexpr wchar_t kAppName[] = L"RainMem";
constexpr wchar_t kAppVersion[] = RAINMEM_SETUP_VERSION;

// 资源 id
constexpr int kRcIcon = 1;  // RCDATA：app.ico
constexpr int kRcExe = 2;   // RCDATA：RainMem.exe

// 卡片度量（dip）
constexpr float kW = 560.0f;
constexpr float kH = 420.0f;
constexpr float kRadius = 12.0f;
constexpr float kShadowPad = 26.0f;
constexpr float kPad = 32.0f;

constexpr float kLightCY = 22.0f;   // 三个小圆点
constexpr float kIconY = 46.0f;     // 图标顶
constexpr float kIconS = 92.0f;     // 图标边长
constexpr float kTitleY = 150.0f;
constexpr float kTitleH = 30.0f;
constexpr float kSubY = 182.0f;
constexpr float kSubH = 18.0f;
constexpr float kRuleY = 210.0f;
constexpr float kPathCY = 236.0f;
constexpr float kPathH = 26.0f;
constexpr float kCheck0 = 264.0f;
constexpr float kCheckStep = 28.0f;
constexpr float kCheckBox = 15.0f;
constexpr float kBtnY = 354.0f;
constexpr float kBtnH = 30.0f;
constexpr float kBarY = 280.0f;
constexpr float kBarH = 4.0f;

// 交互 id
constexpr int kIdCloseDot = 1001;
constexpr int kIdDesktop = 1002;
constexpr int kIdAutostart = 1003;
constexpr int kIdLaunch = 1004;
constexpr int kIdChangePath = 1005;
constexpr int kIdInstall = 1006;
constexpr int kIdCancel = 1007;
constexpr int kIdOpen = 1008;
constexpr int kIdDone = 1009;

enum class Phase { Welcome, Installing, Done };

struct Palette {
    D2D1_COLOR_F bgTop, bgBottom, edge, innerLight;
    D2D1_COLOR_F text, textDim, textFaint, rule;
    D2D1_COLOR_F primary, primaryHover, primaryPress, onPrimary;
    D2D1_COLOR_F btnBg, btnBgHover, btnEdge, btnText;
    D2D1_COLOR_F fieldBg, fieldEdge, fieldText;
    D2D1_COLOR_F track, shadow, err;
    D2D1_COLOR_F dotRed, dotYellow, dotGreen;
};

D2D1_COLOR_F C(float r, float g, float b, float a = 1.0f) { return D2D1::ColorF(r, g, b, a); }

Palette LightPalette() {
    Palette p{};
    p.bgTop = C(1.0f, 1.0f, 1.0f);
    p.bgBottom = C(0.949f, 0.949f, 0.961f);
    p.edge = C(0.0f, 0.0f, 0.0f, 0.10f);
    p.innerLight = C(1.0f, 1.0f, 1.0f, 0.72f);
    p.text = C(0.114f, 0.114f, 0.122f);
    p.textDim = C(0.42f, 0.42f, 0.44f);
    p.textFaint = C(0.60f, 0.60f, 0.62f);
    p.rule = C(0.0f, 0.0f, 0.0f, 0.09f);
    p.primary = C(0.0f, 0.478f, 1.0f);
    p.primaryHover = C(0.10f, 0.53f, 1.0f);
    p.primaryPress = C(0.0f, 0.40f, 0.88f);
    p.onPrimary = C(1.0f, 1.0f, 1.0f);
    p.btnBg = C(1.0f, 1.0f, 1.0f, 0.96f);
    p.btnBgHover = C(0.961f, 0.961f, 0.973f);
    p.btnEdge = C(0.0f, 0.0f, 0.0f, 0.14f);
    p.btnText = C(0.114f, 0.114f, 0.122f);
    p.fieldBg = C(0.0f, 0.0f, 0.0f, 0.045f);
    p.fieldEdge = C(0.0f, 0.0f, 0.0f, 0.08f);
    p.fieldText = C(0.27f, 0.27f, 0.29f);
    p.track = C(0.0f, 0.0f, 0.0f, 0.09f);
    p.shadow = C(0.0f, 0.0f, 0.0f, 0.20f);
    p.err = C(0.85f, 0.16f, 0.13f);
    p.dotRed = C(1.0f, 0.373f, 0.341f);
    p.dotYellow = C(0.996f, 0.737f, 0.180f);
    p.dotGreen = C(0.157f, 0.784f, 0.251f);
    return p;
}

Palette DarkPalette() {
    Palette p{};
    p.bgTop = C(0.145f, 0.145f, 0.153f);
    p.bgBottom = C(0.122f, 0.122f, 0.129f);
    p.edge = C(1.0f, 1.0f, 1.0f, 0.10f);
    p.innerLight = C(1.0f, 1.0f, 1.0f, 0.10f);
    p.text = C(0.961f, 0.961f, 0.969f);
    p.textDim = C(0.62f, 0.62f, 0.65f);
    p.textFaint = C(0.46f, 0.46f, 0.49f);
    p.rule = C(1.0f, 1.0f, 1.0f, 0.10f);
    p.primary = C(0.039f, 0.518f, 1.0f);
    p.primaryHover = C(0.16f, 0.58f, 1.0f);
    p.primaryPress = C(0.0f, 0.42f, 0.90f);
    p.onPrimary = C(1.0f, 1.0f, 1.0f);
    p.btnBg = C(0.220f, 0.220f, 0.230f);
    p.btnBgHover = C(0.270f, 0.270f, 0.282f);
    p.btnEdge = C(1.0f, 1.0f, 1.0f, 0.16f);
    p.btnText = C(0.961f, 0.961f, 0.969f);
    p.fieldBg = C(1.0f, 1.0f, 1.0f, 0.06f);
    p.fieldEdge = C(1.0f, 1.0f, 1.0f, 0.09f);
    p.fieldText = C(0.78f, 0.78f, 0.80f);
    p.track = C(1.0f, 1.0f, 1.0f, 0.12f);
    p.shadow = C(0.0f, 0.0f, 0.0f, 0.55f);
    p.err = C(1.0f, 0.36f, 0.33f);
    p.dotRed = C(1.0f, 0.373f, 0.341f);
    p.dotYellow = C(0.996f, 0.737f, 0.180f);
    p.dotGreen = C(0.157f, 0.784f, 0.251f);
    return p;
}

bool SystemUsesLightTheme() {
    // 仅用于截图核对：RAINMEM_SETUP_THEME=light|dark 强指定配色
    wchar_t forced[16]{};
    if (GetEnvironmentVariableW(L"RAINMEM_SETUP_THEME", forced, 16) > 0) {
        if (_wcsicmp(forced, L"light") == 0) return true;
        if (_wcsicmp(forced, L"dark") == 0) return false;
    }
    DWORD value = 1;
    DWORD size = sizeof(value);
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_QUERY_VALUE,
                      &key) == ERROR_SUCCESS) {
        RegQueryValueExW(key, L"AppsUseLightTheme", nullptr, nullptr, reinterpret_cast<LPBYTE>(&value), &size);
        RegCloseKey(key);
    }
    return value != 0;
}

std::wstring KnownFolder(REFKNOWNFOLDERID id) {
    PWSTR raw = nullptr;
    if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &raw)) || !raw) return std::wstring();
    std::wstring out(raw);
    CoTaskMemFree(raw);
    return out;
}

std::wstring SelfPath() {
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (n == 0) return std::wstring();
        if (n < path.size()) {
            path.resize(n);
            return path;
        }
        path.resize(path.size() * 2);
    }
}

std::wstring DirOf(const std::wstring& path) {
    const size_t pos = path.find_last_of(L"\\/");
    return pos == std::wstring::npos ? std::wstring() : path.substr(0, pos);
}

std::wstring Join(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    if (!a.empty() && (a.back() == L'\\' || a.back() == L'/')) return a + b;
    return a + L"\\" + b;
}

bool EnsureDirectory(const std::wstring& dir) {
    if (dir.empty()) return false;
    if (GetFileAttributesW(dir.c_str()) != INVALID_FILE_ATTRIBUTES) return true;
    const std::wstring parent = DirOf(dir);
    if (!parent.empty() && parent != dir) EnsureDirectory(parent);
    return CreateDirectoryW(dir.c_str(), nullptr) != FALSE || GetLastError() == ERROR_ALREADY_EXISTS;
}

bool ExtractResource(HINSTANCE inst, int id, const std::wstring& path, DWORD* errOut) {
    HRSRC res = FindResourceW(inst, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!res) {
        if (errOut) *errOut = ERROR_RESOURCE_NAME_NOT_FOUND;
        return false;
    }
    HGLOBAL glob = LoadResource(inst, res);
    if (!glob) {
        if (errOut) *errOut = GetLastError();
        return false;
    }
    const void* data = LockResource(glob);
    const DWORD size = SizeofResource(inst, res);
    if (!data || size == 0) {
        if (errOut) *errOut = ERROR_INVALID_DATA;
        return false;
    }
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        if (errOut) *errOut = GetLastError();
        return false;
    }
    DWORD written = 0;
    const BOOL ok = WriteFile(file, data, size, &written, nullptr);
    CloseHandle(file);
    if (!ok || written != size) {
        if (errOut) *errOut = ok ? ERROR_WRITE_FAULT : GetLastError();
        return false;
    }
    return true;
}

bool MakeShortcut(const std::wstring& lnkPath, const std::wstring& target, const std::wstring& workDir,
                  const std::wstring& desc) {
    winrt::com_ptr<IShellLinkW> link;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(link.put())))) {
        return false;
    }
    link->SetPath(target.c_str());
    if (!workDir.empty()) link->SetWorkingDirectory(workDir.c_str());
    if (!desc.empty()) link->SetDescription(desc.c_str());
    link->SetIconLocation(target.c_str(), 0);
    winrt::com_ptr<IPersistFile> file;
    if (FAILED(link->QueryInterface(IID_PPV_ARGS(file.put())))) return false;
    return SUCCEEDED(file->Save(lnkPath.c_str(), TRUE));
}

void RegisterUninstallEntry(const std::wstring& dir) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\RainMem", 0,
                        nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) {
        return;
    }
    auto setSz = [&](const wchar_t* name, const std::wstring& value) {
        RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                       static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    };
    setSz(L"DisplayName", L"RainMem");
    setSz(L"DisplayVersion", kAppVersion);
    setSz(L"Publisher", L"sanmudashen");
    setSz(L"InstallLocation", dir);
    setSz(L"DisplayIcon", Join(dir, L"RainMem.exe"));
    setSz(L"UninstallString", L"\"" + Join(dir, L"RainMemSetup.exe") + L"\" --uninstall");
    setSz(L"QuietUninstallString", L"\"" + Join(dir, L"RainMemSetup.exe") + L"\" --uninstall /quiet");
    const DWORD one = 1;
    RegSetValueExW(key, L"NoModify", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&one), sizeof(one));
    RegSetValueExW(key, L"NoRepair", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&one), sizeof(one));
    RegCloseKey(key);
}

void RemoveUninstallEntry() {
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\RainMem");
}

std::wstring StartMenuDir() {
    const std::wstring roaming = KnownFolder(FOLDERID_RoamingAppData);
    if (roaming.empty()) return std::wstring();
    return Join(roaming, L"Microsoft\\Windows\\Start Menu\\Programs");
}

std::wstring DesktopDir() { return KnownFolder(FOLDERID_Desktop); }

float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

float EaseOut(float t) {
    const float inv = 1.0f - Clamp01(t);
    return 1.0f - inv * inv * inv;
}

float ScaleForPoint(POINT pt) {
    HMONITOR monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    UINT dpiX = 96, dpiY = 96;
    if (SUCCEEDED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpiX, &dpiY)) && dpiX > 0) {
        return dpiX / 96.0f;
    }
    return 1.0f;
}

void ForceForeground(HWND hwnd) {
    const HWND fg = GetForegroundWindow();
    if (fg == hwnd) return;
    const DWORD fgThread = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
    const DWORD myThread = GetCurrentThreadId();
    bool attached = false;
    if (fgThread != 0 && fgThread != myThread) attached = AttachThreadInput(myThread, fgThread, TRUE) != FALSE;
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

struct HitRect {
    int id;
    float l, t, r, b;
};

}  // namespace

// ---------------------------------------------------------------------------

class SetupWindow {
public:
    void Initialize(HINSTANCE hInst, CompositionHost& host, GraphicsDevice& gfx);
    HWND Handle() const { return m_hwnd; }
    void ShowCentered();

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void RebuildTextFormats();
    void Layout();
    void ApplySize();
    void RedrawAll();
    void RedrawShadow();
    void RedrawContent();
    int HitAt(float xDip, float yDip) const;
    void UpdateHover(float xDip, float yDip);

    bool LoadIconFromResource(HINSTANCE hInst);
    std::wstring Elide(const std::wstring& text, IDWriteTextFormat* fmt, float maxDip) const;

    void StartInstall();
    void RunStage(int stage);
    void FinishInstall();
    void ChooseFolder();
    void LaunchApp();

    HWND m_hwnd = nullptr;
    HINSTANCE m_hInst = nullptr;
    CompositionHost* m_host = nullptr;
    GraphicsDevice* m_gfx = nullptr;

    wuc::Desktop::DesktopWindowTarget m_target{nullptr};
    wuc::ContainerVisual m_root{nullptr};
    wuc::SpriteVisual m_shadow{nullptr};
    wuc::ContainerVisual m_plate{nullptr};
    wuc::CompositionRoundedRectangleGeometry m_clip{nullptr};
    wuc::SpriteVisual m_content{nullptr};

    winrt::com_ptr<ID2D1Bitmap> m_icon;
    winrt::com_ptr<ID2D1CommandList> m_iconShadowList;
    float m_iconShadowScale = 0.0f;

    wuc::CompositionDrawingSurface m_shadowSurface{nullptr};
    wuc::CompositionDrawingSurface m_contentSurface{nullptr};
    int m_shadowW = 0, m_shadowH = 0;
    int m_contentW = 0, m_contentH = 0;

    winrt::com_ptr<IDWriteTextFormat> m_title;
    winrt::com_ptr<IDWriteTextFormat> m_sub;
    winrt::com_ptr<IDWriteTextFormat> m_body;
    winrt::com_ptr<IDWriteTextFormat> m_btn;
    winrt::com_ptr<IDWriteTextFormat> m_small;

    Palette m_pal = LightPalette();
    float m_scale = 1.0f;
    std::vector<HitRect> m_hits;

    Phase m_phase = Phase::Welcome;
    int m_hover = 0;
    int m_pressed = 0;

    bool m_optDesktop = true;
    bool m_optAutostart = false;
    bool m_optLaunch = true;

    std::wstring m_installDir;
    std::wstring m_stepText;
    std::wstring m_error;
    int m_stage = -1;
    bool m_installFailed = false;
    unsigned long long m_installStart = 0;
    float m_progress = 0.0f;
    float m_shownProgress = 0.0f;
    bool m_visible = false;
};

void SetupWindow::Initialize(HINSTANCE hInst, CompositionHost& host, GraphicsDevice& gfx) {
    m_hInst = hInst;
    m_host = &host;
    m_gfx = &gfx;
    m_pal = SystemUsesLightTheme() ? LightPalette() : DarkPalette();

    m_installDir = Join(KnownFolder(FOLDERID_LocalAppData), L"Programs\\RainMem");

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpfnWndProc = &SetupWindow::WndProc;
    wc.lpszClassName = kSetupClass;
    RegisterClassExW(&wc);

    m_hwnd = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP, kSetupClass, L"安装 RainMem", WS_POPUP, 0, 0, 10, 10,
                             nullptr, nullptr, hInst, this);
    if (!m_hwnd) winrt::throw_last_error();

    const int corner = 1;  // DoNotRound：圆角自己画
    DwmSetWindowAttribute(m_hwnd, 33, &corner, sizeof(corner));

    m_target = host.CreateWindowTarget(m_hwnd, false);
    const auto& compositor = host.GetCompositor();

    m_root = compositor.CreateContainerVisual();
    m_root.RelativeSizeAdjustment({1.0f, 1.0f});
    m_target.Root(m_root);

    m_shadow = compositor.CreateSpriteVisual();
    m_root.Children().InsertAtTop(m_shadow);

    m_plate = compositor.CreateContainerVisual();
    m_clip = compositor.CreateRoundedRectangleGeometry();
    m_plate.Clip(compositor.CreateGeometricClip(m_clip));
    m_root.Children().InsertAtTop(m_plate);

    m_content = compositor.CreateSpriteVisual();
    m_root.Children().InsertAtTop(m_content);

    LoadIconFromResource(hInst);

    POINT cursor{};
    GetCursorPos(&cursor);
    m_scale = std::max(1.0f, ScaleForPoint(cursor));
    RebuildTextFormats();
    ApplySize();
    RedrawAll();
}

bool SetupWindow::LoadIconFromResource(HINSTANCE hInst) {
    HRSRC res = FindResourceW(hInst, MAKEINTRESOURCEW(kRcIcon), RT_RCDATA);
    if (!res) return false;
    HGLOBAL glob = LoadResource(hInst, res);
    if (!glob) return false;
    const void* data = LockResource(glob);
    const DWORD size = SizeofResource(hInst, res);
    if (!data || size == 0) return false;

    IStream* stream = SHCreateMemStream(static_cast<const BYTE*>(data), size);
    if (!stream) return false;

    winrt::com_ptr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put())))) {
        stream->Release();
        return false;
    }

    winrt::com_ptr<IWICBitmapDecoder> decoder;
    HRESULT hr = wic->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, decoder.put());
    stream->Release();
    if (FAILED(hr) || !decoder) return false;

    UINT frames = 0;
    if (FAILED(decoder->GetFrameCount(&frames)) || frames == 0) return false;

    winrt::com_ptr<IWICBitmapFrameDecode> best;
    UINT bestPixels = 0;
    for (UINT i = 0; i < frames; ++i) {
        winrt::com_ptr<IWICBitmapFrameDecode> frame;
        if (FAILED(decoder->GetFrame(i, frame.put())) || !frame) continue;
        UINT w = 0, h = 0;
        if (FAILED(frame->GetSize(&w, &h))) continue;
        const UINT pixels = w * h;
        if (pixels > bestPixels) {
            bestPixels = pixels;
            best = frame;
        }
    }
    if (!best) return false;

    winrt::com_ptr<IWICFormatConverter> converter;
    if (FAILED(wic->CreateFormatConverter(converter.put()))) return false;
    if (FAILED(converter->Initialize(best.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                     WICBitmapPaletteTypeCustom))) {
        return false;
    }

    auto* ctx = m_gfx->ResourceContext();
    if (!ctx) return false;
    return SUCCEEDED(ctx->CreateBitmapFromWicBitmap(converter.get(), nullptr, m_icon.put()));
}

void SetupWindow::RebuildTextFormats() {
    const auto factory = m_gfx->DWriteFactory();
    const float s = m_scale;

    auto make = [&](float dip, DWRITE_FONT_WEIGHT weight, winrt::com_ptr<IDWriteTextFormat>& out) {
        out = nullptr;
        factory->CreateTextFormat(L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                  dip * s, L"", out.put());
        if (!out) return;
        out->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        out->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    };

    make(22.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, m_title);
    make(11.5f, DWRITE_FONT_WEIGHT_NORMAL, m_sub);
    make(11.5f, DWRITE_FONT_WEIGHT_NORMAL, m_body);
    make(12.5f, DWRITE_FONT_WEIGHT_NORMAL, m_btn);
    make(10.0f, DWRITE_FONT_WEIGHT_NORMAL, m_small);

    for (auto* fmt : {m_title.get(), m_sub.get(), m_body.get(), m_btn.get(), m_small.get()}) {
        if (!fmt) continue;
        winrt::com_ptr<IDWriteInlineObject> ellipsis;
        if (SUCCEEDED(factory->CreateEllipsisTrimmingSign(fmt, ellipsis.put()))) {
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            fmt->SetTrimming(&trim, ellipsis.get());
        }
    }

    m_iconShadowScale = 0.0f;
    m_iconShadowList = nullptr;
}

void SetupWindow::ApplySize() {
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
    const int top = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - winH) / 2 - static_cast<int>(24 * s);
    SetWindowPos(m_hwnd, HWND_TOP, left, top, winW, winH, SWP_NOACTIVATE);

    m_shadow.Offset({0.0f, 0.0f, 0.0f});
    m_shadow.Size({static_cast<float>(winW), static_cast<float>(winH)});

    m_plate.Offset({static_cast<float>(padPx), static_cast<float>(padPx), 0.0f});
    m_plate.Size({static_cast<float>(contentW), static_cast<float>(contentH)});
    m_clip.Size({static_cast<float>(contentW), static_cast<float>(contentH)});
    const float rPx = std::round(kRadius * s);
    m_clip.CornerRadius({rPx, rPx});

    m_content.Offset({static_cast<float>(padPx), static_cast<float>(padPx), 0.0f});
    m_content.Size({static_cast<float>(contentW), static_cast<float>(contentH)});

    Layout();
}

void SetupWindow::Layout() {
    const float s = m_scale;
    m_hits.clear();

    m_hits.push_back({kIdCloseDot, 18.0f * s, (kLightCY - 7.0f) * s, 34.0f * s, (kLightCY + 7.0f) * s});

    if (m_phase == Phase::Welcome) {
        const float fieldRight = kW - kPad - 92.0f - 8.0f;
        m_hits.push_back({kIdChangePath, (kW - kPad - 92.0f) * s, (kPathCY - kPathH * 0.5f) * s, (kW - kPad) * s,
                          (kPathCY + kPathH * 0.5f) * s});

        static const int kCheckIds[3] = {kIdDesktop, kIdAutostart, kIdLaunch};
        for (int i = 0; i < 3; ++i) {
            const float cy = kCheck0 + i * kCheckStep;
            m_hits.push_back({kCheckIds[i], kPad * s, (cy - 9.0f) * s, (kW - kPad) * s, (cy + 9.0f) * s});
        }

        const float installW = 100.0f, cancelW = 86.0f, gap = 10.0f;
        const float installRight = kW - kPad;
        const float installLeft = installRight - installW;
        const float cancelRight = installLeft - gap;
        const float cancelLeft = cancelRight - cancelW;
        m_hits.push_back({kIdInstall, installLeft * s, kBtnY * s, installRight * s, (kBtnY + kBtnH) * s});
        m_hits.push_back({kIdCancel, cancelLeft * s, kBtnY * s, cancelRight * s, (kBtnY + kBtnH) * s});
        (void)fieldRight;
    } else if (m_phase == Phase::Done) {
        const float doneW = 86.0f, openW = 118.0f, gap = 10.0f;
        const float doneRight = kW - kPad;
        const float doneLeft = doneRight - doneW;
        const float openRight = doneLeft - gap;
        const float openLeft = openRight - openW;
        m_hits.push_back({kIdOpen, openLeft * s, kBtnY * s, openRight * s, (kBtnY + kBtnH) * s});
        m_hits.push_back({kIdDone, doneLeft * s, kBtnY * s, doneRight * s, (kBtnY + kBtnH) * s});
    }
}

int SetupWindow::HitAt(float xDip, float yDip) const {
    const float x = xDip * m_scale;
    const float y = yDip * m_scale;
    for (const auto& h : m_hits) {
        if (x >= h.l && x <= h.r && y >= h.t && y <= h.b) return h.id;
    }
    return 0;
}

void SetupWindow::UpdateHover(float xDip, float yDip) {
    const int id = HitAt(xDip, yDip);
    if (id != m_hover) {
        m_hover = id;
        RedrawContent();
        SetCursor(LoadCursorW(nullptr, id ? IDC_HAND : IDC_ARROW));
    }
}

std::wstring SetupWindow::Elide(const std::wstring& text, IDWriteTextFormat* fmt, float maxDip) const {
    if (text.empty() || !fmt) return text;
    auto width = [&](const std::wstring& value) {
        winrt::com_ptr<IDWriteTextLayout> layout;
        if (FAILED(m_gfx->DWriteFactory()->CreateTextLayout(value.c_str(), static_cast<UINT32>(value.size()), fmt,
                                                            2000.0f, 60.0f, layout.put())) ||
            !layout) {
            return 0.0f;
        }
        DWRITE_TEXT_METRICS m{};
        layout->GetMetrics(&m);
        return m.width / m_scale;
    };
    if (width(text) <= maxDip) return text;
    std::wstring cut = text;
    while (cut.size() > 3) {
        cut.pop_back();
        const std::wstring probe = cut + L"…";
        if (width(probe) <= maxDip) return probe;
    }
    return L"…";
}

void SetupWindow::RedrawAll() {
    RedrawShadow();
    RedrawContent();
}

void SetupWindow::RedrawShadow() {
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

    m_host->Draw(m_shadowSurface, winW, winH, [&](ID2D1DeviceContext* ctx) {
        if (!cmd) return;
        winrt::com_ptr<ID2D1Effect> fx;
        if (SUCCEEDED(ctx->CreateEffect(CLSID_D2D1Shadow, fx.put())) && fx) {
            fx->SetInput(0, cmd.get());
            fx->SetValue(D2D1_SHADOW_PROP_BLUR_STANDARD_DEVIATION, 11.0f * s);
            const D2D1_COLOR_F sc = m_pal.shadow;
            fx->SetValue(D2D1_SHADOW_PROP_COLOR, D2D1::Vector4F(sc.r, sc.g, sc.b, sc.a));
            fx->SetValue(D2D1_SHADOW_PROP_OPTIMIZATION, D2D1_SHADOW_OPTIMIZATION_BALANCED);
            ctx->DrawImage(fx.get(), D2D1::Point2F(0.0f, 5.0f * s));
        }
    });
}

void SetupWindow::RedrawContent() {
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

    if (m_icon && m_iconShadowScale != s) {
        const float cx = kW * 0.5f;
        const float x0 = (cx - kIconS * 0.5f - 12.0f) * s;
        const float y0 = (kIconY - 12.0f) * s;
        winrt::com_ptr<ID2D1CommandList> list;
        if (auto* resCtx = m_gfx->ResourceContext()) {
            if (SUCCEEDED(resCtx->CreateCommandList(list.put())) && list) {
                resCtx->SetTarget(list.get());
                resCtx->BeginDraw();
                resCtx->Clear(D2D1::ColorF(0, 0, 0, 0));
                resCtx->DrawBitmap(m_icon.get(),
                                   D2D1::RectF((cx - kIconS * 0.5f) * s, kIconY * s, (cx + kIconS * 0.5f) * s,
                                               (kIconY + kIconS) * s),
                                   1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                resCtx->EndDraw();
                resCtx->SetTarget(nullptr);
                list->Close();
                m_iconShadowList = list;
                m_iconShadowScale = s;
            }
        }
        (void)x0;
        (void)y0;
    }

    const Palette pal = m_pal;
    const Phase phase = m_phase;
    const float progress = m_shownProgress;
    const std::wstring stepText = m_stepText;
    const std::wstring error = m_error;
    const std::wstring dirText = m_installDir;
    const bool optDesktop = m_optDesktop;
    const bool optAutostart = m_optAutostart;
    const bool optLaunch = m_optLaunch;
    const int hover = m_hover;
    const int pressed = m_pressed;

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
            if (str.empty() || !fmt) return;
            fmt->SetTextAlignment(align);
            winrt::com_ptr<IDWriteTextLayout> layout;
            if (FAILED(m_gfx->DWriteFactory()->CreateTextLayout(str.c_str(), static_cast<UINT32>(str.size()), fmt,
                                                                r.right - r.left, r.bottom - r.top, layout.put())) ||
                !layout) {
                return;
            }
            winrt::com_ptr<ID2D1SolidColorBrush> b;
            ctx->CreateSolidColorBrush(c, b.put());
            ctx->DrawTextLayout(D2D1::Point2F(r.left, r.top), layout.get(), b.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        };

        // ---------- 卡片底 ----------
        {
            const D2D1_RECT_F card = D2D1::RectF(0, 0, static_cast<float>(wPx), static_cast<float>(hPx));
            const D2D1_GRADIENT_STOP stops[2] = {
                {0.0f, pal.bgTop},
                {1.0f, pal.bgBottom},
            };
            winrt::com_ptr<ID2D1GradientStopCollection> col;
            if (SUCCEEDED(ctx->CreateGradientStopCollection(stops, 2, col.put())) && col) {
                winrt::com_ptr<ID2D1LinearGradientBrush> brush;
                if (SUCCEEDED(ctx->CreateLinearGradientBrush(
                        D2D1::LinearGradientBrushProperties(D2D1::Point2F(0.0f, 0.0f), D2D1::Point2F(0.0f, static_cast<float>(hPx))), col.get(),
                        brush.put())) &&
                    brush) {
                    ctx->FillRoundedRectangle(rr(card, std::round(kRadius * s)), brush.get());
                }
            }
            stroke(D2D1::RectF(0.5f, 0.5f, wPx - 0.5f, hPx - 0.5f), std::round(kRadius * s), pal.edge,
                   std::max(1.0f, 1.0f * s));

            const D2D1_GRADIENT_STOP hl[2] = {
                {0.0f, D2D1::ColorF(1, 1, 1, pal.innerLight.a)},
                {1.0f, D2D1::ColorF(1, 1, 1, 0.0f)},
            };
            winrt::com_ptr<ID2D1GradientStopCollection> hlCol;
            if (SUCCEEDED(ctx->CreateGradientStopCollection(hl, 2, hlCol.put())) && hlCol) {
                winrt::com_ptr<ID2D1LinearGradientBrush> hlBrush;
                if (SUCCEEDED(ctx->CreateLinearGradientBrush(
                        D2D1::LinearGradientBrushProperties(D2D1::Point2F(0.0f, 0.0f),
                                                            D2D1::Point2F(0.0f, hPx * 0.30f)),
                        hlCol.get(), hlBrush.put())) &&
                    hlBrush) {
                    ctx->DrawRoundedRectangle(
                        rr(D2D1::RectF(1.0f * s, 1.0f * s, wPx - 1.0f * s, hPx - 1.0f * s), std::round(kRadius * s)),
                        hlBrush.get(), std::max(1.0f, 1.0f * s));
                }
            }
        }

        // ---------- 交通灯 ----------
        {
            const float cy = kLightCY * s;
            const float r = 6.0f * s;
            const float xs[3] = {26.0f * s, 46.0f * s, 66.0f * s};
            const D2D1_COLOR_F colors[3] = {pal.dotRed, pal.dotYellow, pal.dotGreen};
            for (int i = 0; i < 3; ++i) {
                D2D1_COLOR_F c = colors[i];
                if (i == 0 && hover == kIdCloseDot) {
                    c.r = std::min(1.0f, c.r + 0.1f);
                    c.g = std::min(1.0f, c.g + 0.05f);
                    c.b = std::min(1.0f, c.b + 0.05f);
                }
                winrt::com_ptr<ID2D1SolidColorBrush> b;
                ctx->CreateSolidColorBrush(c, b.put());
                ctx->FillEllipse(D2D1::Ellipse(D2D1::Point2F(xs[i], cy), r, r), b.get());
            }
        }

        // ---------- 图标 ----------
        if (m_icon) {
            const float cx = kW * 0.5f;
            if (m_iconShadowList) {
                winrt::com_ptr<ID2D1Effect> fx;
                if (SUCCEEDED(ctx->CreateEffect(CLSID_D2D1Shadow, fx.put())) && fx) {
                    fx->SetInput(0, m_iconShadowList.get());
                    fx->SetValue(D2D1_SHADOW_PROP_BLUR_STANDARD_DEVIATION, 7.0f * s);
                    fx->SetValue(D2D1_SHADOW_PROP_COLOR,
                                 D2D1::Vector4F(0.0f, 0.0f, 0.0f, pal.bgTop.r > 0.5f ? 0.22f : 0.55f));
                    fx->SetValue(D2D1_SHADOW_PROP_OPTIMIZATION, D2D1_SHADOW_OPTIMIZATION_BALANCED);
                    ctx->DrawImage(fx.get(), D2D1::Point2F(0.0f, 3.0f * s));
                }
            }
            ctx->DrawBitmap(m_icon.get(),
                            D2D1::RectF((cx - kIconS * 0.5f) * s, kIconY * s, (cx + kIconS * 0.5f) * s,
                                        (kIconY + kIconS) * s),
                            1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        }

        // ---------- 标题 / 副标题 ----------
        const wchar_t* title =
            phase == Phase::Done ? L"安装完成" : (phase == Phase::Installing ? L"正在安装" : L"安装 RainMem");
        text(title, m_title.get(), D2D1::RectF(0, kTitleY * s, static_cast<float>(wPx), (kTitleY + kTitleH) * s),
             pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);

        std::wstring sub;
        if (phase == Phase::Done) {
            sub = L"RainMem " + std::wstring(kAppVersion) + L" 已装到本机";
        } else if (phase == Phase::Installing) {
            sub = stepText;
        } else {
            sub = std::wstring(L"内存清理工具 · 版本 ") + kAppVersion;
        }
        text(sub, m_sub.get(), D2D1::RectF(0, kSubY * s, static_cast<float>(wPx), (kSubY + kSubH) * s), pal.textDim,
             DWRITE_TEXT_ALIGNMENT_CENTER);

        // ---------- 分隔线 ----------
        {
            winrt::com_ptr<ID2D1SolidColorBrush> b;
            ctx->CreateSolidColorBrush(pal.rule, b.put());
            ctx->DrawLine(D2D1::Point2F(kPad * s, kRuleY * s), D2D1::Point2F((kW - kPad) * s, kRuleY * s), b.get(),
                          std::max(1.0f, 1.0f * s));
        }

        if (phase == Phase::Welcome) {
            // ---------- 安装位置 ----------
            const float fieldLeft = kPad;
            const float fieldRight = kW - kPad - 92.0f - 8.0f;
            text(L"安装到", m_small.get(),
                 D2D1::RectF(fieldLeft * s, (kPathCY - kPathH * 0.5f) * s, (fieldLeft + 52.0f) * s,
                             (kPathCY + kPathH * 0.5f) * s),
                 pal.textDim);

            const float boxLeft = fieldLeft + 52.0f;
            const D2D1_RECT_F field = D2D1::RectF(boxLeft * s, (kPathCY - kPathH * 0.5f) * s, fieldRight * s,
                                                  (kPathCY + kPathH * 0.5f) * s);
            fill(field, 6.0f * s, pal.fieldBg);
            stroke(field, 6.0f * s, pal.fieldEdge, std::max(1.0f, 1.0f * s));
            const std::wstring shown =
                Elide(dirText, m_small.get(), fieldRight - boxLeft - 16.0f);
            text(shown, m_small.get(),
                 D2D1::RectF((boxLeft + 8.0f) * s, field.top, (fieldRight - 8.0f) * s, field.bottom), pal.fieldText);

            // 更改按钮
            {
                const D2D1_RECT_F rc = D2D1::RectF((kW - kPad - 92.0f) * s, (kPathCY - kPathH * 0.5f) * s,
                                                   (kW - kPad) * s, (kPathCY + kPathH * 0.5f) * s);
                const bool hot = hover == kIdChangePath;
                fill(rc, 6.0f * s, hot ? pal.btnBgHover : pal.btnBg);
                stroke(rc, 6.0f * s, pal.btnEdge, std::max(1.0f, 1.0f * s));
                text(L"更改…", m_small.get(), rc, pal.btnText, DWRITE_TEXT_ALIGNMENT_CENTER);
            }

            // ---------- 选项 ----------
            struct Row {
                const wchar_t* label;
                bool on;
                int id;
                bool enabled;
            };
            const Row rows[3] = {
                {L"创建桌面快捷方式", optDesktop, kIdDesktop, true},
                {L"开机自动启动（会请求一次管理员权限）", optAutostart, kIdAutostart, true},
                {L"安装完成后启动 RainMem", optLaunch, kIdLaunch, true},
            };
            for (int i = 0; i < 3; ++i) {
                const float cy = kCheck0 + i * kCheckStep;
                const D2D1_RECT_F box = D2D1::RectF(kPad * s, (cy - kCheckBox * 0.5f) * s,
                                                    (kPad + kCheckBox) * s, (cy + kCheckBox * 0.5f) * s);
                if (rows[i].on) {
                    fill(box, 4.0f * s, pal.primary);
                    winrt::com_ptr<ID2D1SolidColorBrush> b;
                    ctx->CreateSolidColorBrush(pal.onPrimary, b.put());
                    const float x0 = box.left + 3.6f * s;
                    const float y0 = box.top + 5.6f * s;
                    ctx->DrawLine(D2D1::Point2F(x0, y0), D2D1::Point2F(x0 + 2.9f * s, y0 + 3.0f * s), b.get(),
                                  std::max(1.0f, 1.8f * s));
                    ctx->DrawLine(D2D1::Point2F(x0 + 2.9f * s, y0 + 3.0f * s),
                                  D2D1::Point2F(x0 + 7.8f * s, y0 - 3.4f * s), b.get(), std::max(1.0f, 1.8f * s));
                } else {
                    fill(box, 4.0f * s, pal.fieldBg);
                    stroke(box, 4.0f * s, pal.btnEdge, std::max(1.0f, 1.3f * s));
                }
                text(rows[i].label, m_body.get(),
                     D2D1::RectF((kPad + kCheckBox + 10.0f) * s, (cy - 9.0f) * s, (kW - kPad) * s,
                                 (cy + 9.0f) * s),
                     pal.text);
            }

            // ---------- 错误行 ----------
            if (!error.empty()) {
                text(error, m_small.get(),
                     D2D1::RectF(kPad * s, (kBtnY - 26.0f) * s, (kW - kPad) * s, (kBtnY - 8.0f) * s), pal.err);
            }

            // ---------- 按钮 ----------
            {
                const float installW = 100.0f, cancelW = 86.0f, gap = 10.0f;
                const float installRight = kW - kPad;
                const float installLeft = installRight - installW;
                const float cancelRight = installLeft - gap;
                const float cancelLeft = cancelRight - cancelW;

                const D2D1_RECT_F cancelRc =
                    D2D1::RectF(cancelLeft * s, kBtnY * s, cancelRight * s, (kBtnY + kBtnH) * s);
                fill(cancelRc, 6.0f * s, hover == kIdCancel ? pal.btnBgHover : pal.btnBg);
                stroke(cancelRc, 6.0f * s, pal.btnEdge, std::max(1.0f, 1.0f * s));
                text(L"取消", m_btn.get(), cancelRc, pal.btnText, DWRITE_TEXT_ALIGNMENT_CENTER);

                const D2D1_RECT_F okRc =
                    D2D1::RectF(installLeft * s, kBtnY * s, installRight * s, (kBtnY + kBtnH) * s);
                D2D1_COLOR_F bg = pal.primary;
                if (pressed == kIdInstall) bg = pal.primaryPress;
                else if (hover == kIdInstall) bg = pal.primaryHover;
                fill(okRc, 6.0f * s, bg);
                text(L"安装", m_btn.get(), okRc, pal.onPrimary, DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        } else if (phase == Phase::Installing) {

            const D2D1_RECT_F track = D2D1::RectF(kPad * s, kBarY * s, (kW - kPad) * s, (kBarY + kBarH) * s);
            fill(track, kBarH * 0.5f * s, pal.track);
            const float fillW = (kW - kPad * 2.0f) * progress;
            if (fillW > 0.5f) {
                const D2D1_RECT_F bar =
                    D2D1::RectF(kPad * s, kBarY * s, (kPad + fillW) * s, (kBarY + kBarH) * s);
                fill(bar, kBarH * 0.5f * s, pal.primary);
            }

        } else {
            // ---------- 完成 ----------
            const std::wstring shown = Elide(dirText, m_small.get(), kW - kPad * 2.0f - 80.0f);
            text(L"位置", m_small.get(),
                 D2D1::RectF(kPad * s, (kRuleY + 58.0f) * s, (kPad + 36.0f) * s, (kRuleY + 80.0f) * s),
                 pal.textDim);
            text(shown, m_small.get(),
                 D2D1::RectF((kPad + 40.0f) * s, (kRuleY + 58.0f) * s, (kW - kPad) * s, (kRuleY + 80.0f) * s),
                 D2D1::ColorF(pal.text.r, pal.text.g, pal.text.b, 0.85f));
            text(L"已创建桌面与开始菜单快捷方式，可从托盘图标打开主界面。", m_small.get(),
                 D2D1::RectF(kPad * s, (kRuleY + 88.0f) * s, (kW - kPad) * s, (kRuleY + 110.0f) * s), pal.textFaint);

            if (!error.empty()) {
                text(error, m_small.get(),
                     D2D1::RectF(kPad * s, (kBtnY - 26.0f) * s, (kW - kPad) * s, (kBtnY - 8.0f) * s), pal.err);
            }

            const float doneW = 86.0f, openW = 118.0f, gap = 10.0f;
            const float doneRight = kW - kPad;
            const float doneLeft = doneRight - doneW;
            const float openRight = doneLeft - gap;
            const float openLeft = openRight - openW;

            const D2D1_RECT_F doneRc = D2D1::RectF(doneLeft * s, kBtnY * s, doneRight * s, (kBtnY + kBtnH) * s);
            fill(doneRc, 6.0f * s, hover == kIdDone ? pal.btnBgHover : pal.btnBg);
            stroke(doneRc, 6.0f * s, pal.btnEdge, std::max(1.0f, 1.0f * s));
            text(L"完成", m_btn.get(), doneRc, pal.btnText, DWRITE_TEXT_ALIGNMENT_CENTER);

            const D2D1_RECT_F openRc = D2D1::RectF(openLeft * s, kBtnY * s, openRight * s, (kBtnY + kBtnH) * s);
            D2D1_COLOR_F bg = pal.primary;
            if (pressed == kIdOpen) bg = pal.primaryPress;
            else if (hover == kIdOpen) bg = pal.primaryHover;
            fill(openRc, 6.0f * s, bg);
            text(L"打开 RainMem", m_btn.get(), openRc, pal.onPrimary, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    });
}

void SetupWindow::ChooseFolder() {
    winrt::com_ptr<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(dialog.put())))) {
        return;
    }
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dialog->SetTitle(L"选择 RainMem 的安装位置");
    if (FAILED(dialog->Show(m_hwnd))) return;

    winrt::com_ptr<IShellItem> item;
    if (FAILED(dialog->GetResult(item.put())) || !item) return;
    PWSTR raw = nullptr;
    if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &raw)) || !raw) return;
    std::wstring picked(raw);
    CoTaskMemFree(raw);

    if (DirOf(picked) == picked) {
        m_installDir = Join(picked, L"RainMem");
    } else {
        // 用户选中的目录本身就当安装目录
        m_installDir = picked;
    }
    RedrawContent();
}

void SetupWindow::StartInstall() {
    if (m_phase == Phase::Installing) return;
    m_error.clear();
    m_installFailed = false;
    m_stage = -1;
    m_progress = 0.0f;
    m_shownProgress = 0.0f;
    m_stepText = L"正在准备…";
    m_phase = Phase::Installing;
    m_installStart = GetTickCount64();
    Layout();
    RedrawContent();
    SetTimer(m_hwnd, 1, 16, nullptr);
}

void SetupWindow::RunStage(int stage) {
    const std::wstring exePath = Join(m_installDir, L"RainMem.exe");
    switch (stage) {
        case 0: {
            m_stepText = L"正在解压文件…";
            if (!EnsureDirectory(m_installDir)) {
                m_error = L"无法创建安装目录，请换一个位置。";
                m_installFailed = true;
                return;
            }
            DWORD err = 0;
            if (!ExtractResource(m_hInst, kRcExe, exePath, &err)) {
                m_error = err == ERROR_SHARING_VIOLATION || err == ERROR_ACCESS_DENIED
                              ? L"文件被占用：请先从托盘退出正在运行的 RainMem。"
                              : L"写入 RainMem.exe 失败（错误码 " + std::to_wstring(err) + L"）。";
                m_installFailed = true;
            }
            return;
        }
        case 1: {
            m_stepText = L"正在创建快捷方式…";
            const std::wstring menu = StartMenuDir();
            if (!menu.empty()) {
                MakeShortcut(Join(menu, L"RainMem.lnk"), exePath, m_installDir, L"RainMem 内存清理");
            }
            if (m_optDesktop) {
                const std::wstring desktop = DesktopDir();
                if (!desktop.empty()) {
                    MakeShortcut(Join(desktop, L"RainMem.lnk"), exePath, m_installDir, L"RainMem 内存清理");
                }
            }
            return;
        }
        case 2: {
            m_stepText = L"正在登记卸载信息…";
            const std::wstring selfDest = Join(m_installDir, L"RainMemSetup.exe");
            const std::wstring self = SelfPath();
            if (!self.empty()) CopyFileW(self.c_str(), selfDest.c_str(), FALSE);
            RegisterUninstallEntry(m_installDir);
            return;
        }
        case 3: {
            m_stepText = L"正在收尾…";
            if (m_optAutostart) {
                ShellExecuteW(nullptr, L"runas", exePath.c_str(), L"--install-autostart", nullptr, SW_SHOWNORMAL);
            }
            return;
        }
        default:
            return;
    }
}

void SetupWindow::FinishInstall() {
    KillTimer(m_hwnd, 1);
    m_shownProgress = 1.0f;
    m_phase = Phase::Done;
    m_stepText.clear();
    Layout();
    RedrawContent();
}

void SetupWindow::LaunchApp() {
    const std::wstring exePath = Join(m_installDir, L"RainMem.exe");
    ShellExecuteW(nullptr, L"open", exePath.c_str(), nullptr, m_installDir.c_str(), SW_SHOWNORMAL);
}

void SetupWindow::ShowCentered() {
    ShowWindow(m_hwnd, SW_SHOW);
    m_visible = true;
    ForceForeground(m_hwnd);
    RedrawAll();
}

LRESULT CALLBACK SetupWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    SetupWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<SetupWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<SetupWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(hwnd, msg, wParam, lParam) : DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT SetupWindow::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_NCHITTEST: {
            const LRESULT base = DefWindowProcW(hwnd, msg, wParam, lParam);
            if (base != HTCLIENT) return base;
            POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(hwnd, &pt);
            const float s = m_scale;
            const float padPx = std::round(kShadowPad * s);
            const float xDip = (pt.x - padPx) / s;
            const float yDip = (pt.y - padPx) / s;
            if (yDip >= 0.0f && yDip <= 44.0f && xDip >= 0.0f && xDip <= kW) {
                if (HitAt(xDip, yDip) == kIdCloseDot) return HTCLIENT;
                return HTCAPTION;
            }
            return HTCLIENT;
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
            if (m_pressed) RedrawContent();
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
            switch (id) {
                case kIdCloseDot:
                case kIdCancel:
                    if (m_phase != Phase::Installing) DestroyWindow(hwnd);
                    return 0;
                case kIdDesktop:
                    m_optDesktop = !m_optDesktop;
                    RedrawContent();
                    return 0;
                case kIdAutostart:
                    m_optAutostart = !m_optAutostart;
                    RedrawContent();
                    return 0;
                case kIdLaunch:
                    m_optLaunch = !m_optLaunch;
                    RedrawContent();
                    return 0;
                case kIdChangePath:
                    ChooseFolder();
                    return 0;
                case kIdInstall:
                    StartInstall();
                    return 0;
                case kIdOpen:
                    LaunchApp();
                    DestroyWindow(hwnd);
                    return 0;
                case kIdDone:
                    if (m_optLaunch) LaunchApp();
                    DestroyWindow(hwnd);
                    return 0;
                default:
                    return 0;
            }
        }

        case WM_TIMER: {
            if (wParam != 1) break;
            const unsigned long long elapsed = GetTickCount64() - m_installStart;
            const int wantStage = static_cast<int>(elapsed / 260ull);
            while (m_stage < wantStage && m_stage < 3 && !m_installFailed) {
                ++m_stage;
                RunStage(m_stage);
                if (m_installFailed) break;
            }

            const float target = m_installFailed ? 0.0f : static_cast<float>(m_stage + 1) / 4.0f;
            m_progress = target;
            const float eased = EaseOut(m_progress);
            if (std::fabs(eased - m_shownProgress) > 0.001f) {
                m_shownProgress = eased;
                RedrawContent();
            }

            if (m_installFailed) {
                KillTimer(hwnd, 1);
                m_phase = Phase::Welcome;
                m_shownProgress = 0.0f;
                Layout();
                RedrawContent();
                return 0;
            }

            if (m_stage >= 3 && elapsed >= 1040ull) {
                FinishInstall();
            }
            return 0;
        }

        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE && m_phase != Phase::Installing) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (wParam == VK_RETURN && m_phase == Phase::Welcome) {
                StartInstall();
                return 0;
            }
            if (wParam == VK_RETURN && m_phase == Phase::Done) {
                if (m_optLaunch) LaunchApp();
                DestroyWindow(hwnd);
                return 0;
            }
            break;

        case WM_DPICHANGED: {
            const float scale = static_cast<float>(LOWORD(wParam)) / 96.0f;
            if (std::fabs(scale - m_scale) > 0.01f) {
                m_scale = std::max(1.0f, scale);
                RebuildTextFormats();
                ApplySize();
                RedrawAll();
            }
            return 0;
        }

        case WM_CLOSE:
            if (m_phase == Phase::Installing) return 0;
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------

namespace {

void RunUninstall() {
    const std::wstring self = SelfPath();
    const std::wstring dir = DirOf(self);
    const std::wstring menu = Join(StartMenuDir(), L"RainMem.lnk");
    const std::wstring desktop = Join(DesktopDir(), L"RainMem.lnk");
    if (!menu.empty()) DeleteFileW(menu.c_str());
    if (!desktop.empty()) DeleteFileW(desktop.c_str());
    RemoveUninstallEntry();

    // 删掉计划任务（自启），失败就静默放手——没权限时任务本来也没建
    {
        std::wstring cmd = L"schtasks /delete /tn RainMem /f";
        STARTUPINFOW si{sizeof(si)};
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si,
                           &pi)) {
            WaitForSingleObject(pi.hProcess, 5000);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
    }

    // 自己是正在运行的 exe，删不掉，交给 cmd 延迟收尾
    const std::wstring cmd = L"cmd.exe /c timeout /t 2 /nobreak >nul & rd /s /q \"" + dir + L"\"";
    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::wstring mutableCmd = cmd;
    if (CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si,
                       &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }

    MessageBoxW(nullptr, L"RainMem 已卸载。", L"RainMem", MB_ICONINFORMATION | MB_OK);
}

bool HasArg(const wchar_t* name) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return false;
    bool found = false;
    for (int i = 1; i < argc; ++i) {
        if (_wcsicmp(argv[i], name) == 0) {
            found = true;
            break;
        }
    }
    LocalFree(argv);
    return found;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);

    winrt::init_apartment(winrt::apartment_type::single_threaded);
    Log::Init();
    LOG(L"RainMem 安装器 %s 启动", kAppVersion);

    if (HasArg(L"--uninstall")) {
        RunUninstall();
        CoUninitialize();
        return 0;
    }

    int code = 0;
    try {
        GraphicsDevice gfx;
        gfx.Create();
        CompositionHost host;
        host.Initialize(nullptr, gfx);

        SetupWindow window;
        window.Initialize(hInst, host, gfx);
        window.ShowCentered();

        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    } catch (const winrt::hresult_error& e) {
        MessageBoxW(nullptr, e.message().c_str(), L"RainMem 安装失败", MB_ICONERROR | MB_OK);
        code = 1;
    } catch (const std::exception& e) {
        MessageBoxA(nullptr, e.what(), "RainMem setup failed", MB_ICONERROR | MB_OK);
        code = 1;
    }

    return code;
}
