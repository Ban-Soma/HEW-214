#pragma once
#include "LightningArc.h"
#include "Shader.h"
#include <DirectXMath.h>
#include <d3d11.h>
#include <vector>
#include <cstdint>

class LightningRenderer
{
public:
    LightningRenderer()=default;
    ~LightningRenderer();
    LightningRenderer(const LightningRenderer&)=delete;
    LightningRenderer& operator=(const LightningRenderer&)=delete;
    bool Init();
    void Uninit();
    void Add(const LightningArc& arc,const DirectX::XMFLOAT3& cameraPos);
    // Fractal path + tapered branches and tiny detached sparks; works in world or pixel units.
    void AddBolt(DirectX::XMFLOAT3 a,DirectX::XMFLOAT3 b,DirectX::XMFLOAT3 eye,
        uint32_t seed,int segments,float jitter,float width,float intensity,
        DirectX::XMFLOAT3 tint={.12f,.55f,1.f},int branches=2,
        float front=1.f,float tail=0.f,bool planar=false,int frame=-1);
    void Flush(const DirectX::XMFLOAT4X4& view,const DirectX::XMFLOAT4X4& projection,
        bool depthTest=true);
private:
    struct Vertex {DirectX::XMFLOAT3 pos;DirectX::XMFLOAT4 color;DirectX::XMFLOAT2 uv;float frame;};
    struct Matrices {DirectX::XMFLOAT4X4 world,view,proj;};
    static const UINT MAX_VERTICES=32768;
    void Path(const DirectX::XMFLOAT3* p,int count,DirectX::XMFLOAT3 eye,float width,
        DirectX::XMFLOAT3 tint,float intensity,float front,float tail,int frame,bool branch);
    VertexShader* m_vs=nullptr;
    PixelShader* m_ps=nullptr;
    ID3D11Buffer* m_vertexBuffer=nullptr;
    ID3D11BlendState* m_blend=nullptr;
    ID3D11DepthStencilState* m_depth=nullptr;
    ID3D11DepthStencilState* m_noDepth=nullptr;
    ID3D11RasterizerState* m_raster=nullptr;
    std::vector<Vertex> m_vertices;
};
