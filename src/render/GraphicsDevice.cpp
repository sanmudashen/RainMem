#include "pch.h"

#include "core/Log.h"
#include "render/GraphicsDevice.h"

GraphicsDevice::~GraphicsDevice() {
    Release();
}

void GraphicsDevice::Release() {
    m_resourceContext = nullptr;
    m_d2dDevice = nullptr;
    m_d3d = nullptr;
}

void GraphicsDevice::Create() {
    Release();

    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
                                        D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels,
                                   ARRAYSIZE(levels), D3D11_SDK_VERSION, m_d3d.put(), nullptr, nullptr);
    if (FAILED(hr)) {
        LOG(L"D3D11 硬件设备创建失败 0x%08X，回退 WARP", static_cast<unsigned>(hr));
        winrt::check_hresult(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels,
                                               ARRAYSIZE(levels), D3D11_SDK_VERSION, m_d3d.put(), nullptr,
                                               nullptr));
    }

    winrt::com_ptr<ID3D11DeviceContext> immediate;
    m_d3d->GetImmediateContext(immediate.put());
    if (auto mt = immediate.try_as<ID3D11Multithread>()) mt->SetMultithreadProtected(TRUE);

    if (!m_factory) {
        D2D1_FACTORY_OPTIONS options{};
        winrt::check_hresult(D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED, __uuidof(ID2D1Factory1),
                                               &options, m_factory.put_void()));
    }
    if (!m_dwriteFactory) {
        winrt::check_hresult(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                                 reinterpret_cast<IUnknown**>(m_dwriteFactory.put())));
    }

    const auto dxgiDevice = m_d3d.as<IDXGIDevice>();
    winrt::check_hresult(m_factory->CreateDevice(dxgiDevice.get(), m_d2dDevice.put()));
    winrt::check_hresult(
        m_d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, m_resourceContext.put()));
    LOG(L"GraphicsDevice 就绪");
}