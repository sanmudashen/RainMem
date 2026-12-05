#pragma once

// RainMem：托盘内存清理工具。菜单外壳 / 液态玻璃渲染沿用 RainDock (GPL-3.0) 的实现。

#ifndef NOMINMAX
#define NOMINMAX
#endif

// ---- Win32 ----
#include <winsock2.h>
#include <windows.h>
#include <windowsx.h>
#include <unknwn.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellscalingapi.h>
#include <dwmapi.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <powrprof.h>

// ---- Graphics ----
#include <d3d11_4.h>
#include <dxgi1_6.h>
#include <d2d1_3.h>
#include <d2d1effects.h>
#include <d2d1helper.h>
#include <dwrite_3.h>

// ---- WinRT / Composition ----
#include <DispatcherQueue.h>
#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.Effects.h>
#include <windows.graphics.effects.interop.h>
#include <windows.graphics.interop.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.Composition.Desktop.h>
#include <windows.ui.composition.interop.h>

// ---- STL ----
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace wuc = winrt::Windows::UI::Composition;
namespace wf = winrt::Windows::Foundation;