#pragma once
#include "LightningArc.h"
#include "Shader.h"
#include <DirectXMath.h>
#include <d3d11.h>
#include <vector>

class LightningRenderer
{
public:
    LightningRenderer() = default;
    ~LightningRenderer();
    LightningRenderer(const LightningRenderer&) = delete;
    LightningRenderer& operator=(const LightningRenderer&) = delete;

    bool Init();
    void Uninit();
    // Add as many arcs as needed before Flush; one draw per layer.
    void Add(const LightningArc& arc, const DirectX::XMFLOAT3& cameraPos);
    void Flush(const DirectX::XMFLOAT4X4& view,
        const DirectX::XMFLOAT4X4& projection);
private:
    struct Vertex
    {
        DirectX::XMFLOAT3 pos;
        DirectX::XMFLOAT4 color;
    };
    struct Matrices
    {
        DirectX::XMFLOAT4X4 world, view, proj;
    };
    static const UINT MAX_VERTICES = 32768;
    void AppendSegment(std::vector<Vertex>& out,
        const DirectX::XMFLOAT3& p0,
        const DirectX::XMFLOAT3& p1,
        const DirectX::XMFLOAT3& cameraPos,
        float width,
        const DirectX::XMFLOAT4& color);
    void DrawLayer(const std::vector<Vertex>& vertices);

    VertexShader* m_vs = nullptr;
    PixelShader* m_ps = nullptr;
    ID3D11Buffer* m_vertexBuffer = nullptr;
    ID3D11BlendState* m_blend = nullptr;
    ID3D11DepthStencilState* m_depth = nullptr;
    ID3D11RasterizerState* m_raster = nullptr;
    std::vector<Vertex> m_glow;
    std::vector<Vertex> m_core;
};
