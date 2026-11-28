#pragma once
#include "DirectX.h"
#include <DirectXMath.h>

// Draw ground-hugging screen refraction into BloomEffect's HDR scene target.
// Call Begin once, DrawWave for each active wave, End once.
class GroundDistortionEffect
{
public:
    GroundDistortionEffect() = default;
    ~GroundDistortionEffect() { Shutdown(); }
    GroundDistortionEffect(const GroundDistortionEffect&) = delete;
    GroundDistortionEffect& operator=(const GroundDistortionEffect&) = delete;

    bool Initialize(UINT width, UINT height);
    void Shutdown();
    bool Begin(ID3D11Texture2D* hdrScene,
        ID3D11RenderTargetView* hdrRTV,
        ID3D11DepthStencilView* depth,
        const DirectX::XMFLOAT4X4& view,
        const DirectX::XMFLOAT4X4& projection);
    void DrawWave(const DirectX::XMFLOAT3& center,
        float maxRadius, float progress, float groundY,
        float strength = 1.0f);
    void End();

private:
    struct alignas(16) Constants
    {
        DirectX::XMFLOAT4X4 world;
        DirectX::XMFLOAT4X4 view;
        DirectX::XMFLOAT4X4 projection;
        DirectX::XMFLOAT4 params;     // x=progress, y=strength, z=1/width, w=1/height
    };

    ID3D11Texture2D* m_copyTexture = nullptr;
    ID3D11ShaderResourceView* m_copySRV = nullptr;
    ID3D11VertexShader* m_vs = nullptr;
    ID3D11PixelShader* m_ps = nullptr;
    ID3D11InputLayout* m_layout = nullptr;
    ID3D11Buffer* m_vb = nullptr;
    ID3D11Buffer* m_cb = nullptr;
    ID3D11SamplerState* m_sampler = nullptr;
    ID3D11BlendState* m_opaque = nullptr;
    ID3D11DepthStencilState* m_readDepth = nullptr;
    ID3D11RasterizerState* m_raster = nullptr;
    UINT m_width = 0;
    UINT m_height = 0;
    bool m_active = false;
    DirectX::XMFLOAT4X4 m_view = {};
    DirectX::XMFLOAT4X4 m_projection = {};

    // Saved D3D11 state (all returned Get* objects must be Release'd)
    ID3D11BlendState* m_oldBlend = nullptr;
    ID3D11DepthStencilState* m_oldDepth = nullptr;
    ID3D11RasterizerState* m_oldRaster = nullptr;
    ID3D11Buffer* m_oldVB = nullptr;
    ID3D11InputLayout* m_oldLayout = nullptr;
    ID3D11VertexShader* m_oldVS = nullptr;
    ID3D11PixelShader* m_oldPS = nullptr;
    ID3D11Buffer* m_oldVSCB = nullptr;
    ID3D11Buffer* m_oldPSCB = nullptr;
    ID3D11ShaderResourceView* m_oldSRV = nullptr;
    ID3D11SamplerState* m_oldSampler = nullptr;
    FLOAT m_oldFactor[4] = {};
    UINT m_oldMask = 0xffffffff;
    UINT m_oldStencil = 0;
    UINT m_oldStride = 0;
    UINT m_oldOffset = 0;
    D3D11_PRIMITIVE_TOPOLOGY m_oldTopology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
};
