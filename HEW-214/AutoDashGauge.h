#pragma once
#include <d3d11.h>
#include <DirectXMath.h>

class Player;
class Camera;

// Ground-aligned 3D auto-dash countdown rings (XZ plane).
// Call Initialize after the D3D11 device has been created.
class AutoDashGauge
{
public:
    AutoDashGauge() = default;
    ~AutoDashGauge() { Finalize(); }
    AutoDashGauge(const AutoDashGauge&) = delete;
    AutoDashGauge& operator=(const AutoDashGauge&) = delete;

    bool Initialize(ID3D11Device* device);
    void Draw(ID3D11DeviceContext* context, Player& player, Camera& camera);
    void Finalize();

private:
    struct alignas(16) RingParams
    {
        DirectX::XMFLOAT4X4 worldViewProjection;
        DirectX::XMFLOAT4 color;
        float radius;
        float thickness;
        float segments;
        float padding;
    };

    void DrawRing(ID3D11DeviceContext* context,
        const DirectX::XMMATRIX& viewProjection,
        float x, float y, float z,
        float radius, float thickness,
        float r, float g, float b, float alpha);

    ID3D11VertexShader* m_vertexShader = nullptr;
    ID3D11PixelShader* m_pixelShader = nullptr;
    ID3D11Buffer* m_constantBuffer = nullptr;
    ID3D11BlendState* m_alphaBlend = nullptr;
    ID3D11DepthStencilState* m_readOnlyDepth = nullptr;
    ID3D11RasterizerState* m_noCull = nullptr;
};
