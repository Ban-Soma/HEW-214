#pragma once
#include "Shader.h"
#include <DirectXMath.h>
#include <d3d11.h>

// Shadow map of ONE selected spotlight. Does not draw models itself.
// Draw the shadow casters between BeginDepthPass() and EndDepthPass().
class SpotShadowMap
{
public:
    SpotShadowMap() = default;
    ~SpotShadowMap() { Uninit(); }
    SpotShadowMap(const SpotShadowMap&) = delete;
    SpotShadowMap& operator=(const SpotShadowMap&) = delete;

    bool Init(unsigned resolution = 1024);
    void Uninit();
    void Configure(const DirectX::XMFLOAT3& position,
        const DirectX::XMFLOAT3& direction,
        float outerHalfAngleDegrees, float nearZ, float farZ);
    bool BeginDepthPass();
    void EndDepthPass();

    ID3D11ShaderResourceView* GetSRV() const { return m_srv; }
    const DirectX::XMFLOAT4X4& GetLightViewProjection() const { return m_lightVP; }
    const DirectX::XMFLOAT4X4& GetLightView() const { return m_lightView; }
    const DirectX::XMFLOAT4X4& GetLightProjection() const { return m_lightProj; }
    unsigned GetResolution() const { return m_resolution; }
private:
    ID3D11Texture2D* m_texture = nullptr;
    ID3D11DepthStencilView* m_dsv = nullptr;
    ID3D11ShaderResourceView* m_srv = nullptr;
    ID3D11RasterizerState* m_shadowRaster = nullptr;
    ID3D11DepthStencilState* m_shadowDepthState = nullptr;
    ID3D11DepthStencilState* m_oldDepthState = nullptr;
    UINT m_oldStencilRef = 0;
    ID3D11RenderTargetView* m_oldRTVs[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
    ID3D11DepthStencilView* m_oldDSV = nullptr;
    ID3D11RasterizerState* m_oldRaster = nullptr;
    D3D11_VIEWPORT m_oldViewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE] = {};
    UINT m_oldViewportCount = 0;
    DirectX::XMFLOAT4X4 m_lightView = {}, m_lightProj = {}, m_lightVP = {};
    unsigned m_resolution = 0;
    bool m_inPass = false;
};
