#pragma once
#include "DustParticle.h"
#include "SparkParticle.h"
#include "Shader.h"
#include <array>
#include <DirectXMath.h>

class ImpactParticleRenderer
{
public:
    static const size_t MaxDust = 128;
    static const size_t MaxSparks = 256;

    ImpactParticleRenderer() = default;
    ~ImpactParticleRenderer() { Uninit(); }
    ImpactParticleRenderer(const ImpactParticleRenderer&) = delete;
    ImpactParticleRenderer& operator=(const ImpactParticleRenderer&) = delete;

    bool Init();
    void Uninit();
    void Draw(const std::array<DustParticle, MaxDust>& dust,
        const std::array<SparkParticle, MaxSparks>& sparks,
        const DirectX::XMFLOAT3& cameraPos,
        const DirectX::XMFLOAT4X4& view,
        const DirectX::XMFLOAT4X4& projection);

private:
    struct Vertex
    {
        DirectX::XMFLOAT3 pos;
        DirectX::XMFLOAT2 uv;
        DirectX::XMFLOAT4 color;
        float seed;
    };
    static const unsigned MaxVertices = static_cast<unsigned>(MaxSparks * 6);
    VertexShader* m_vs = nullptr;
    PixelShader* m_dustPS = nullptr;
    PixelShader* m_sparkPS = nullptr;
    ID3D11Buffer* m_vb = nullptr;
    ID3D11BlendState* m_alphaBlend = nullptr;
    ID3D11BlendState* m_addBlend = nullptr;
    ID3D11DepthStencilState* m_depth = nullptr;
    ID3D11RasterizerState* m_raster = nullptr;

    void DrawBatch(const Vertex* vertices, unsigned count,
        PixelShader* ps, ID3D11BlendState* blend);
};
