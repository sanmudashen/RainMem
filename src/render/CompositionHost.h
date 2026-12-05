#pragma once

#include "render/GraphicsDevice.h"

// Windows.UI.Composition 宿主（沿用 RainDock）：DispatcherQueue + DesktopWindowTarget + D2D 绘制表面。
class CompositionHost {
public:
    void Initialize(HWND hwnd, GraphicsDevice& gfx);

    const wuc::Compositor& GetCompositor() const { return m_compositor; }
    wuc::Desktop::DesktopWindowTarget CreateWindowTarget(HWND hwnd, bool isTopMost);
    wuc::CompositionDrawingSurface CreateDrawingSurface(int width, int height);

    template <typename Fn>
    bool Draw(const wuc::CompositionDrawingSurface& surface, int width, int height, Fn&& fn) {
        const auto interop = surface.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
        winrt::com_ptr<ID2D1DeviceContext> ctx;
        POINT offset{};
        HRESULT hr = interop->BeginDraw(nullptr, __uuidof(ID2D1DeviceContext), ctx.put_void(), &offset);
        if (FAILED(hr)) return false;
        ctx->SetDpi(96.0f, 96.0f);
        ctx->SetTransform(D2D1::Matrix3x2F::Translation(static_cast<float>(offset.x), static_cast<float>(offset.y)));
        ctx->PushAxisAlignedClip(D2D1::RectF(0, 0, static_cast<float>(width), static_cast<float>(height)),
                                 D2D1_ANTIALIAS_MODE_ALIASED);
        ctx->Clear(D2D1::ColorF(0, 0, 0, 0));
        fn(ctx.get());
        ctx->PopAxisAlignedClip();
        hr = interop->EndDraw();
        return SUCCEEDED(hr);
    }

    bool HasBackdropBrush() const { return m_backdropSupported; }
    wuc::CompositionBackdropBrush HostBackdrop() const { return m_hostBackdrop; }

private:
    winrt::Windows::System::DispatcherQueueController m_dispatcherController{nullptr};
    wuc::Compositor m_compositor{nullptr};
    wuc::CompositionGraphicsDevice m_graphicsDevice{nullptr};
    wuc::CompositionBackdropBrush m_hostBackdrop{nullptr};
    bool m_backdropSupported = false;
};