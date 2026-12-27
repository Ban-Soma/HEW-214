
#include "Rect2DRenderer.h"

#include <d3dcompiler.h>
#include <cstring>

#pragma comment(lib, "d3dcompiler.lib")

bool Rect2DRenderer::Initialize(ID3D11Device* device)
{
    Finalize();

    if (!device)
        return false;

    const char* shaderCode = R"(
        struct VS_IN
        {
            float2 pos : POSITION;
            float4 color : COLOR;
        };

        struct VS_OUT
        {
            float4 pos : SV_POSITION;
            float4 color : COLOR;
        };

        VS_OUT VSMain(VS_IN input)
        {
            VS_OUT output;
            output.pos = float4(input.pos, 0.0f, 1.0f);
            output.color = input.color;
            return output;
        }

        float4 PSMain(VS_OUT input) : SV_TARGET
        {
            return input.color;
        }
    )";

    Microsoft::WRL::ComPtr<ID3DBlob> vsBlob;
    Microsoft::WRL::ComPtr<ID3DBlob> psBlob;

    if (FAILED(D3DCompile(
        shaderCode, strlen(shaderCode),
        nullptr, nullptr, nullptr,
        "VSMain", "vs_5_0",
        0, 0, &vsBlob, nullptr)))
        return false;

    if (FAILED(D3DCompile(
        shaderCode, strlen(shaderCode),
        nullptr, nullptr, nullptr,
        "PSMain", "ps_5_0",
        0, 0, &psBlob, nullptr)))
        return false;

    if (FAILED(device->CreateVertexShader(
        vsBlob->GetBufferPointer(),
        vsBlob->GetBufferSize(),
        nullptr, &m_vs)))
        return false;

    if (FAILED(device->CreatePixelShader(
        psBlob->GetBufferPointer(),
        psBlob->GetBufferSize(),
        nullptr, &m_ps)))
        return false;

    D3D11_INPUT_ELEMENT_DESC elements[] =
    {
        {
            "POSITION", 0,
            DXGI_FORMAT_R32G32_FLOAT,
            0, 0,
            D3D11_INPUT_PER_VERTEX_DATA, 0
        },
        {
            "COLOR", 0,
            DXGI_FORMAT_R32G32B32A32_FLOAT,
            0, 8,
            D3D11_INPUT_PER_VERTEX_DATA, 0
        }
    };

    if (FAILED(device->CreateInputLayout(
        elements, 2,
        vsBlob->GetBufferPointer(),
        vsBlob->GetBufferSize(),
        &m_layout)))
        return false;

    D3D11_BUFFER_DESC vb = {};
    vb.ByteWidth = sizeof(Vertex) * 96;
    vb.Usage = D3D11_USAGE_DYNAMIC;
    vb.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    if (FAILED(device->CreateBuffer(
        &vb, nullptr, &m_vertexBuffer)))
        return false;

    D3D11_BLEND_DESC blend = {};
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend =
        D3D11_BLEND_SRC_ALPHA;
    blend.RenderTarget[0].DestBlend =
        D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp =
        D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha =
        D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha =
        D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOpAlpha =
        D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask =
        D3D11_COLOR_WRITE_ENABLE_ALL;

    if (FAILED(device->CreateBlendState(
        &blend, &m_blend)))
        return false;

    D3D11_DEPTH_STENCIL_DESC depth = {};
    depth.DepthEnable = FALSE;
    depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    depth.StencilEnable = FALSE;

    if (FAILED(device->CreateDepthStencilState(
        &depth, &m_depth)))
        return false;

    return true;
}

void Rect2DRenderer::Draw(
    ID3D11DeviceContext* context,
    float x, float y,
    float width, float height,
    float r, float g, float b, float a)
{
    if (!context || !m_vertexBuffer ||
        width <= 0.0f || height <= 0.0f)
        return;

    D3D11_VIEWPORT viewport = {};
    UINT count = 1;
    context->RSGetViewports(&count, &viewport);

    if (count == 0 ||
        viewport.Width <= 0.0f ||
        viewport.Height <= 0.0f)
        return;

    // ピクセル座標からNDCへ変換
    const float localX = x - viewport.TopLeftX;
    const float localY = y - viewport.TopLeftY;
    const float left =
        localX / viewport.Width * 2.0f - 1.0f;
    const float right =
        (localX + width) / viewport.Width * 2.0f - 1.0f;
    const float top =
        1.0f - localY / viewport.Height * 2.0f;
    const float bottom =
        1.0f - (localY + height) / viewport.Height * 2.0f;

    Vertex vertices[6] =
    {
        {left,  top,    r, g, b, a},
        {right, top,    r, g, b, a},
        {left,  bottom, r, g, b, a},

        {left,  bottom, r, g, b, a},
        {right, top,    r, g, b, a},
        {right, bottom, r, g, b, a}
    };

    DrawVertices(context,vertices,6);
}

void Rect2DRenderer::DrawTriangles(ID3D11DeviceContext* context,const Triangle* triangles,UINT count)
{
    if(!context || !triangles || !count)return;
    D3D11_VIEWPORT vp={};UINT n=1;context->RSGetViewports(&n,&vp);
    if(!n || vp.Width<=0 || vp.Height<=0)return;
    Vertex vertices[96];count=count>32?32:count;
    for(UINT i=0;i<count;++i)for(UINT j=0;j<3;++j)
    {
        const Triangle& t=triangles[i];
        vertices[i*3+j]={(t.x[j]-vp.TopLeftX)/vp.Width*2-1,
            1-(t.y[j]-vp.TopLeftY)/vp.Height*2,t.r,t.g,t.b,t.a};
    }
    DrawVertices(context,vertices,count*3);
}
void Rect2DRenderer::DrawVertices(ID3D11DeviceContext* context,const Vertex* vertices,UINT vertexCount)
{
    if(!context || !m_vertexBuffer || !vertexCount || vertexCount>96)return;
    D3D11_MAPPED_SUBRESOURCE mapped = {};

    if (FAILED(context->Map(
        m_vertexBuffer.Get(), 0,
        D3D11_MAP_WRITE_DISCARD,
        0, &mapped)))
        return;

    memcpy(mapped.pData, vertices, sizeof(Vertex)*vertexCount);
    context->Unmap(m_vertexBuffer.Get(), 0);

    // 使用中の描画ステートを保存
    Microsoft::WRL::ComPtr<ID3D11InputLayout> oldLayout;
    Microsoft::WRL::ComPtr<ID3D11Buffer> oldVB;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> oldVS;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> oldPS;
    Microsoft::WRL::ComPtr<ID3D11GeometryShader> oldGS;
    Microsoft::WRL::ComPtr<ID3D11HullShader> oldHS;
    Microsoft::WRL::ComPtr<ID3D11DomainShader> oldDS;
    Microsoft::WRL::ComPtr<ID3D11BlendState> oldBlend;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> oldDepth;

    UINT oldStride = 0, oldOffset = 0;
    UINT oldStencilRef = 0, oldSampleMask = 0;
    FLOAT oldBlendFactor[4] = {};
    D3D11_PRIMITIVE_TOPOLOGY oldTopology;

    context->IAGetInputLayout(&oldLayout);
    context->IAGetVertexBuffers(
        0, 1, &oldVB, &oldStride, &oldOffset);
    context->IAGetPrimitiveTopology(&oldTopology);
    context->VSGetShader(&oldVS, nullptr, nullptr);
    context->PSGetShader(&oldPS, nullptr, nullptr);
    context->GSGetShader(&oldGS, nullptr, nullptr);
    context->HSGetShader(&oldHS, nullptr, nullptr);
    context->DSGetShader(&oldDS, nullptr, nullptr);
    context->OMGetBlendState(
        &oldBlend, oldBlendFactor, &oldSampleMask);
    context->OMGetDepthStencilState(
        &oldDepth, &oldStencilRef);

    UINT stride = sizeof(Vertex);
    UINT offset = 0;

    context->IASetInputLayout(m_layout.Get());
    ID3D11Buffer* vb = m_vertexBuffer.Get();
    context->IASetVertexBuffers(
        0, 1, &vb, &stride, &offset);
    context->IASetPrimitiveTopology(
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    context->VSSetShader(m_vs.Get(), nullptr, 0);
    context->PSSetShader(m_ps.Get(), nullptr, 0);
    context->GSSetShader(nullptr, nullptr, 0);
    context->HSSetShader(nullptr, nullptr, 0);
    context->DSSetShader(nullptr, nullptr, 0);

    FLOAT factor[4] = {};
    context->OMSetBlendState(
        m_blend.Get(), factor, 0xffffffff);
    context->OMSetDepthStencilState(m_depth.Get(), 0);

    context->Draw(vertexCount, 0);

    // 元の描画ステートに戻す
    context->IASetInputLayout(oldLayout.Get());
    ID3D11Buffer* restoreVB = oldVB.Get();
    context->IASetVertexBuffers(
        0, 1, &restoreVB, &oldStride, &oldOffset);
    context->IASetPrimitiveTopology(oldTopology);
    context->VSSetShader(oldVS.Get(), nullptr, 0);
    context->PSSetShader(oldPS.Get(), nullptr, 0);
    context->GSSetShader(oldGS.Get(), nullptr, 0);
    context->HSSetShader(oldHS.Get(), nullptr, 0);
    context->DSSetShader(oldDS.Get(), nullptr, 0);
    context->OMSetBlendState(
        oldBlend.Get(), oldBlendFactor, oldSampleMask);
    context->OMSetDepthStencilState(
        oldDepth.Get(), oldStencilRef);
}

void Rect2DRenderer::Finalize()
{
    m_vs.Reset();
    m_ps.Reset();
    m_layout.Reset();
    m_vertexBuffer.Reset();
    m_blend.Reset();
    m_depth.Reset();
}
