#pragma once

// D3D11 + D2D 1.1 设备（沿用 RainDock 的实现）。
class GraphicsDevice {
public:
    GraphicsDevice() = default;
    GraphicsDevice(const GraphicsDevice&) = delete;
    GraphicsDevice& operator=(const GraphicsDevice&) = delete;
    ~GraphicsDevice();

    void Create();

    ID2D1Device* D2DDevice() const { return m_d2dDevice.get(); }
    ID2D1Factory1* D2DFactory() const { return m_factory.get(); }
    IDWriteFactory* DWriteFactory() const { return m_dwriteFactory.get(); }
    ID2D1DeviceContext* ResourceContext() const { return m_resourceContext.get(); }

private:
    void Release();

    winrt::com_ptr<ID3D11Device> m_d3d;
    winrt::com_ptr<ID2D1Factory1> m_factory;
    winrt::com_ptr<IDWriteFactory> m_dwriteFactory;
    winrt::com_ptr<ID2D1Device> m_d2dDevice;
    winrt::com_ptr<ID2D1DeviceContext> m_resourceContext;
};