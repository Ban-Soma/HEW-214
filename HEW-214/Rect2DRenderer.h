
#pragma once

#include <d3d11.h>
#include <wrl/client.h>

class Rect2DRenderer
{
public:
    bool Initialize(ID3D11Device* device);
    void Finalize();

    void Draw(
        ID3D11DeviceContext* context,
        float x, float y,
        float width, float height,
        float r, float g, float b, float a
    );

    struct Triangle { float x[3],y[3]; float r,g,b,a; };
    void DrawTriangles(ID3D11DeviceContext* context,const Triangle* triangles,UINT count);
private:
    struct Vertex
    {
        float x, y;
        float r, g, b, a;
    };

    void DrawVertices(ID3D11DeviceContext* context,const Vertex* vertices,UINT count);
    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_layout;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_vertexBuffer;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blend;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depth;
};
