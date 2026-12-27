
#include "LightningRenderer.h"
#include "ElectricPalette.h"
#include <algorithm>
#include <cmath>
#include <cstring>
using namespace DirectX;

namespace
{
    const char* VS_CODE = R"HLSL(
cbuffer Matrix : register(b0) {
    float4x4 world;
    float4x4 view;
    float4x4 proj;
};
struct VSIn { float3 pos : POSITION0; float4 color : COLOR0; };
struct VSOut { float4 pos : SV_POSITION; float4 color : COLOR0; };
VSOut main(VSIn input) {
    VSOut o;
    float4 p = float4(input.pos, 1);
    p = mul(p, world);
    p = mul(p, view);
    o.pos = mul(p, proj);
    o.color = input.color;
    return o;
}
)HLSL";
    const char* PS_CODE = R"HLSL(
struct PSIn { float4 pos : SV_POSITION; float4 color : COLOR0; };
float4 main(PSIn input) : SV_TARGET0 { return input.color; }
)HLSL";
}

LightningRenderer::~LightningRenderer() { Uninit(); }

bool LightningRenderer::Init()
{
    Uninit();
    m_vs = new VertexShader();
    m_ps = new PixelShader();
    if (FAILED(m_vs->Compile(VS_CODE)) || FAILED(m_ps->Compile(PS_CODE)))
    {
        Uninit(); return false;
    }

    D3D11_BUFFER_DESC vb = {};
    vb.ByteWidth = sizeof(Vertex) * MAX_VERTICES;
    vb.Usage = D3D11_USAGE_DYNAMIC;
    vb.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(GetDevice()->CreateBuffer(&vb, nullptr, &m_vertexBuffer)))
    {
        Uninit(); return false;
    }

    D3D11_BLEND_DESC bs = {};
    auto& rt = bs.RenderTarget[0];
    rt.BlendEnable = TRUE;
    rt.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    rt.DestBlend = D3D11_BLEND_ONE;
    rt.BlendOp = D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha = D3D11_BLEND_ONE;
    rt.DestBlendAlpha = D3D11_BLEND_ONE;
    rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(GetDevice()->CreateBlendState(&bs, &m_blend)))
    {
        Uninit(); return false;
    }

    D3D11_DEPTH_STENCIL_DESC ds = {};
    ds.DepthEnable = TRUE;
    ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    ds.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(GetDevice()->CreateDepthStencilState(&ds, &m_depth)))
    {
        Uninit(); return false;
    }

    D3D11_RASTERIZER_DESC rs = {};
    rs.FillMode = D3D11_FILL_SOLID;
    rs.CullMode = D3D11_CULL_NONE;
    rs.DepthClipEnable = TRUE;
    if (FAILED(GetDevice()->CreateRasterizerState(&rs, &m_raster)))
    {
        Uninit(); return false;
    }

    m_glow.reserve(MAX_VERTICES);
    m_core.reserve(MAX_VERTICES);
    return true;
}

void LightningRenderer::Uninit()
{
    m_glow.clear();
    m_core.clear();
    SAFE_RELEASE(m_raster);
    SAFE_RELEASE(m_depth);
    SAFE_RELEASE(m_blend);
    SAFE_RELEASE(m_vertexBuffer);
    SAFE_DELETE(m_ps);
    SAFE_DELETE(m_vs);
}

void LightningRenderer::AppendSegment(std::vector<Vertex>& out,
    const XMFLOAT3& p0, const XMFLOAT3& p1,
    const XMFLOAT3& cameraPos, float width, const XMFLOAT4& color)
{
    if (out.size() + 6 > MAX_VERTICES) return;
    XMVECTOR a = XMLoadFloat3(&p0);
    XMVECTOR b = XMLoadFloat3(&p1);
    XMVECTOR direction = XMVectorSubtract(b, a);
    float distance = XMVectorGetX(XMVector3Length(direction));
    if (distance < 0.00001f) return;
    direction = XMVectorScale(direction, 1.0f / distance);

    XMVECTOR middle = XMVectorScale(XMVectorAdd(a, b), 0.5f);
    XMVECTOR eye = XMVectorSubtract(XMLoadFloat3(&cameraPos), middle);
    XMVECTOR right = XMVector3Cross(direction, eye);
    float rightLength = XMVectorGetX(XMVector3Length(right));
    if (rightLength < 0.00001f)
    {
        right = XMVector3Cross(direction, XMVectorSet(0, 1, 0, 0));
        rightLength = XMVectorGetX(XMVector3Length(right));
        if (rightLength < 0.00001f)
            right = XMVector3Cross(direction, XMVectorSet(1, 0, 0, 0));
    }
    right = XMVectorScale(XMVector3Normalize(right), width * 0.5f);

    XMFLOAT3 v0, v1, v2, v3;
    XMStoreFloat3(&v0, XMVectorSubtract(a, right));
    XMStoreFloat3(&v1, XMVectorAdd(a, right));
    XMStoreFloat3(&v2, XMVectorSubtract(b, right));
    XMStoreFloat3(&v3, XMVectorAdd(b, right));
    out.push_back({ v0, color });
    out.push_back({ v1, color });
    out.push_back({ v2, color });
    out.push_back({ v2, color });
    out.push_back({ v1, color });
    out.push_back({ v3, color });
}

void LightningRenderer::Add(const LightningArc& arc, const XMFLOAT3& cameraPos)
{
    if (!arc.IsActive()) return;
    const auto& points = arc.GetPoints();
    if (points.size() < 2) return;
    float alpha = arc.GetAlpha();
    XMFLOAT3 base = arc.GetColor();
    XMFLOAT4 glow=ElectricPalette::Halo(alpha);
    // Default arc color uses exactly the same halo as the player's electricity.
    // Preserve any explicitly configured custom tint relative to the default.
    glow.x *= base.x/0.25f;
    glow.y *= base.y/0.85f;
    glow.z *= base.z;
    const XMFLOAT4 core=ElectricPalette::Core(alpha);
    for (size_t i = 1; i < points.size(); ++i)
    {
        const float t = static_cast<float>(i)/static_cast<float>(points.size()-1);
        const float width = arc.GetWidth()*(1.0f-0.25f*t);
        AppendSegment(m_glow, points[i - 1], points[i], cameraPos,
            width * ElectricPalette::HaloWidth, glow);
        AppendSegment(m_core, points[i - 1], points[i], cameraPos,
            width, core);
    }

    // Thin secondary discharges branching off the main lightning.
    const float branchWidth = arc.GetWidth() * arc.GetBranchWidthScale();
    XMFLOAT4 branchGlow=glow;
    branchGlow.w *= 0.72f;
    XMFLOAT4 branchCore=ElectricPalette::Core(alpha*0.72f);
    for (const auto& branch : arc.GetBranches())
    {
        for (size_t i = 1; i < branch.size(); ++i)
        {
            const float t=static_cast<float>(i)/static_cast<float>(branch.size()-1);
            const float width=branchWidth*(1.0f-0.5f*t);
            AppendSegment(m_glow, branch[i - 1], branch[i], cameraPos,
                width*ElectricPalette::HaloWidth, branchGlow);
            AppendSegment(m_core, branch[i - 1], branch[i], cameraPos,
                width, branchCore);
        }
    }
}

void LightningRenderer::DrawLayer(const std::vector<Vertex>& vertices)
{
    if (vertices.empty()) return;
    auto* ctx = GetContext();
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (FAILED(ctx->Map(m_vertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
        return;
    std::memcpy(mapped.pData, vertices.data(), vertices.size() * sizeof(Vertex));
    ctx->Unmap(m_vertexBuffer, 0);
    ctx->Draw(static_cast<UINT>(vertices.size()), 0);
}

void LightningRenderer::Flush(const XMFLOAT4X4& view, const XMFLOAT4X4& projection)
{
    if (m_glow.empty() && m_core.empty()) return;
    if (!m_vs || !m_ps || !m_vertexBuffer)
    {
        m_glow.clear(); m_core.clear(); return;
    }
    auto* ctx = GetContext();

    ID3D11BlendState* oldBlend = nullptr;
    ID3D11DepthStencilState* oldDepth = nullptr;
    ID3D11RasterizerState* oldRaster = nullptr;
    FLOAT oldBlendFactor[4] = {};
    UINT oldMask = 0, oldStencil = 0;
    ctx->OMGetBlendState(&oldBlend, oldBlendFactor, &oldMask);
    ctx->OMGetDepthStencilState(&oldDepth, &oldStencil);
    ctx->RSGetState(&oldRaster);

    const FLOAT factor[4] = {};
    ctx->OMSetBlendState(m_blend, factor, 0xffffffff);
    ctx->OMSetDepthStencilState(m_depth, 0);
    ctx->RSSetState(m_raster);

    Matrices matrices;
    XMStoreFloat4x4(&matrices.world, XMMatrixIdentity());
    matrices.view = view;
    matrices.proj = projection;
    m_vs->WriteBuffer(0, &matrices);
    m_vs->Bind();
    m_ps->Bind();

    const UINT stride = sizeof(Vertex), offset = 0;
    ctx->IASetVertexBuffers(0, 1, &m_vertexBuffer, &stride, &offset);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    DrawLayer(m_glow);
    DrawLayer(m_core);

    ctx->OMSetBlendState(oldBlend, oldBlendFactor, oldMask);
    ctx->OMSetDepthStencilState(oldDepth, oldStencil);
    ctx->RSSetState(oldRaster);
    SAFE_RELEASE(oldBlend);
    SAFE_RELEASE(oldDepth);
    SAFE_RELEASE(oldRaster);
    m_glow.clear();
    m_core.clear();
}
