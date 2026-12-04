#include "ImpactParticleRenderer.h"
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace DirectX;

namespace
{
    const char* kVS = R"HLSL(
        cbuffer Matrix : register(b0)
        {
            float4x4 world;
            float4x4 view;
            float4x4 projection;
        };
        struct VS_IN
        {
            float3 pos : POSITION0;
            float2 uv : TEXCOORD0;
            float4 color : COLOR0;
            float seed : TEXCOORD1;
        };
        struct VS_OUT
        {
            float4 pos : SV_POSITION;
            float2 uv : TEXCOORD0;
            float4 color : COLOR0;
            float seed : TEXCOORD1;
        };
        VS_OUT main(VS_IN vin)
        {
            VS_OUT v;
            float4 p = float4(vin.pos, 1.0f);
            v.pos = mul(mul(mul(p, world), view), projection);
            v.uv = vin.uv;
            v.color = vin.color;
            v.seed = vin.seed;
            return v;
        }
    )HLSL";

    // Soft procedural dust. Can be replaced with alpha PNG later.
    const char* kDustPS = R"HLSL(
        struct PS_IN
        {
            float4 pos : SV_POSITION;
            float2 uv : TEXCOORD0;
            float4 color : COLOR0;
            float seed : TEXCOORD1;
        };
        float hash(float2 p)
        {
            return frac(sin(dot(p, float2(127.1,311.7))) * 43758.5453);
        }
        float noise(float2 p)
        {
            float2 i = floor(p), f = frac(p);
            f = f*f*(3.0-2.0*f);
            float a = hash(i);
            float b = hash(i + float2(1,0));
            float c = hash(i + float2(0,1));
            float d = hash(i + float2(1,1));
            return lerp(lerp(a,b,f.x),lerp(c,d,f.x),f.y);
        }
        float4 main(PS_IN p) : SV_TARGET0
        {
            float2 q = p.uv*2.0-1.0;
            float r = length(q);
            float n = noise(p.uv*5.0 + p.seed*13.1);
            n = n*0.65 + noise(p.uv*11.0 + p.seed*4.7)*0.35;
            float boundary = 0.65 + (n-0.5)*0.32;
            float a = 1.0 - smoothstep(boundary-0.28, boundary+0.15, r);
            a *= saturate(0.45 + n*0.8);
            return float4(p.color.rgb, p.color.a * a);
        }
    )HLSL";

    const char* kSparkPS = R"HLSL(
        struct PS_IN
        {
            float4 pos : SV_POSITION;
            float2 uv : TEXCOORD0;
            float4 color : COLOR0;
            float seed : TEXCOORD1;
        };
        float4 main(PS_IN p) : SV_TARGET0
        {
            float core = 1.0 - smoothstep(0.05, 0.48, abs(p.uv.x-0.5));
            float taper = 1.0 - smoothstep(0.0, 1.0, p.uv.y);
            float a = p.color.a * core * taper;
            // HDR emission value above 1 improves Bloom response.
            return float4(p.color.rgb * 2.2, a);
        }
    )HLSL";

    inline XMVECTOR Load3(const XMFLOAT3& p) { return XMLoadFloat3(&p); }
    XMFLOAT3 Store3(FXMVECTOR v)
    {
        XMFLOAT3 out; XMStoreFloat3(&out, v); return out;
    }
    XMVECTOR SafeNormalize(FXMVECTOR v, FXMVECTOR fallback)
    {
        if (XMVectorGetX(XMVector3LengthSq(v)) < 1e-8f) return fallback;
        return XMVector3Normalize(v);
    }
}

bool ImpactParticleRenderer::Init()
{
    Uninit();
    m_vs = new VertexShader();
    m_dustPS = new PixelShader();
    m_sparkPS = new PixelShader();
    if (FAILED(m_vs->Compile(kVS)) || FAILED(m_dustPS->Compile(kDustPS)) ||
        FAILED(m_sparkPS->Compile(kSparkPS))) {
        Uninit(); return false;
    }

    D3D11_BUFFER_DESC desc = {};
    desc.ByteWidth = static_cast<UINT>(MaxVertices * sizeof(Vertex));
    desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    desc.Usage = D3D11_USAGE_DYNAMIC;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(GetDevice()->CreateBuffer(&desc, nullptr, &m_vb))) { Uninit(); return false; }

    D3D11_BLEND_DESC blend = {};
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(GetDevice()->CreateBlendState(&blend, &m_alphaBlend))) { Uninit(); return false; }
    blend.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    if (FAILED(GetDevice()->CreateBlendState(&blend, &m_addBlend))) { Uninit(); return false; }

    D3D11_DEPTH_STENCIL_DESC depth = {};
    depth.DepthEnable = TRUE;
    depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    depth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(GetDevice()->CreateDepthStencilState(&depth, &m_depth))) { Uninit(); return false; }

    D3D11_RASTERIZER_DESC raster = {};
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE;
    raster.DepthClipEnable = TRUE;
    if (FAILED(GetDevice()->CreateRasterizerState(&raster, &m_raster))) { Uninit(); return false; }
    return true;
}

void ImpactParticleRenderer::Uninit()
{
    SAFE_RELEASE(m_raster);
    SAFE_RELEASE(m_depth);
    SAFE_RELEASE(m_addBlend);
    SAFE_RELEASE(m_alphaBlend);
    SAFE_RELEASE(m_vb);
    SAFE_DELETE(m_sparkPS);
    SAFE_DELETE(m_dustPS);
    SAFE_DELETE(m_vs);
}

void ImpactParticleRenderer::DrawBatch(const Vertex* vertices, unsigned count,
    PixelShader* ps, ID3D11BlendState* blend)
{
    if (count == 0) return;
    ID3D11DeviceContext* context = GetContext();
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (FAILED(context->Map(m_vb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
    std::memcpy(mapped.pData, vertices, count * sizeof(Vertex));
    context->Unmap(m_vb, 0);
    const FLOAT factor[4] = { 0,0,0,0 };
    context->OMSetBlendState(blend, factor, 0xffffffff);
    ps->Bind();
    context->Draw(count, 0);
    HRESULT hr = context->Map(
        m_vb,
        0,
        D3D11_MAP_WRITE_DISCARD,
        0,
        &mapped
    );

    if (FAILED(hr))
    {
        // ここにブレークポイント
        return;
    }
}

void ImpactParticleRenderer::Draw(const std::array<DustParticle, MaxDust>& dust,
    const std::array<SparkParticle, MaxSparks>& sparks,
    const XMFLOAT3& cameraPos,
    const XMFLOAT4X4& view,
    const XMFLOAT4X4& projection)
{
    if (!m_vs || !m_vb) return;
    ID3D11DeviceContext* context = GetContext();

    // Snapshot the pipeline states that will be changed.
    ID3D11BlendState* oldBlend = nullptr;
    ID3D11DepthStencilState* oldDepth = nullptr;
    ID3D11RasterizerState* oldRaster = nullptr;
    ID3D11Buffer* oldVB = nullptr;
    ID3D11InputLayout* oldLayout = nullptr;
    ID3D11VertexShader* oldVS = nullptr;
    ID3D11PixelShader* oldPS = nullptr;
    ID3D11Buffer* oldVSCB = nullptr;
    FLOAT oldFactor[4] = {}; UINT oldMask = 0, oldStencil = 0;
    UINT oldStride = 0, oldOffset = 0;
    D3D11_PRIMITIVE_TOPOLOGY oldTopology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    context->OMGetBlendState(&oldBlend, oldFactor, &oldMask);
    context->OMGetDepthStencilState(&oldDepth, &oldStencil);
    context->RSGetState(&oldRaster);
    context->IAGetVertexBuffers(0, 1, &oldVB, &oldStride, &oldOffset);
    context->IAGetInputLayout(&oldLayout);
    context->IAGetPrimitiveTopology(&oldTopology);
    context->VSGetShader(&oldVS, nullptr, nullptr);
    context->PSGetShader(&oldPS, nullptr, nullptr);
    context->VSGetConstantBuffers(0, 1, &oldVSCB);

    context->OMSetDepthStencilState(nullptr, 0);
    context->RSSetState(m_raster);
    UINT stride = sizeof(Vertex), offset = 0;
    context->IASetVertexBuffers(0, 1, &m_vb, &stride, &offset);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    XMFLOAT4X4 matrices[3];
    XMStoreFloat4x4(&matrices[0], XMMatrixIdentity());
    matrices[1] = view;
    matrices[2] = projection;
    m_vs->WriteBuffer(0, matrices);
    m_vs->Bind();

    std::array<Vertex, MaxVertices> batch;
    unsigned count = 0;
    auto appendQuad = [&](XMVECTOR a, XMVECTOR b, XMVECTOR c, XMVECTOR d,
        const XMFLOAT4& color, float seed)
        {
            // a: bottom-left b: bottom-right c: top-left d: top-right
            const XMFLOAT3 pa = Store3(a), pb = Store3(b), pc = Store3(c), pd = Store3(d);
            batch[count++] = { pa,{0,1},color,seed };
            batch[count++] = { pb,{1,1},color,seed };
            batch[count++] = { pc,{0,0},color,seed };
            batch[count++] = { pc,{0,0},color,seed };
            batch[count++] = { pb,{1,1},color,seed };
            batch[count++] = { pd,{1,0},color,seed };
        };

    // Dust requires back-to-front sorting for correct alpha compositing.
    std::array<const DustParticle*, MaxDust> orderedDust = {};
    size_t orderedCount = 0;
    for (const DustParticle& p : dust) if (p.IsActive()) orderedDust[orderedCount++] = &p;
    const XMVECTOR eye = Load3(cameraPos);
    std::sort(orderedDust.begin(), orderedDust.begin() + orderedCount, [&](const DustParticle* a, const DustParticle* b)
        {
            const XMVECTOR da = XMVectorSubtract(Load3(a->GetPosition()), eye);
            const XMVECTOR db = XMVectorSubtract(Load3(b->GetPosition()), eye);
            return XMVectorGetX(XMVector3LengthSq(da)) > XMVectorGetX(XMVector3LengthSq(db));
        });
    const XMVECTOR upAxis = XMVectorSet(0, 1, 0, 0);
    unsigned dustIndex = 0;
    for (size_t i = 0; i < orderedCount; ++i)
    {
        const DustParticle* p = orderedDust[i];
        const XMVECTOR center = Load3(p->GetPosition());
        const XMVECTOR forward = SafeNormalize(XMVectorSubtract(eye, center), XMVectorSet(0, 0, -1, 0));
        const XMVECTOR right = SafeNormalize(XMVector3Cross(upAxis, forward), XMVectorSet(1, 0, 0, 0));
        const XMVECTOR up = SafeNormalize(XMVector3Cross(forward, right), upAxis);
        const float half = p->GetSize() * 0.5f;
        const XMVECTOR x = XMVectorScale(right, half), y = XMVectorScale(up, half);
        const XMFLOAT4 color(0.45f, 0.43f, 0.40f, p->GetAlpha());
        const float seed = float((dustIndex * 73) % 101) / 101.0f;
        appendQuad(center - x - y, center + x - y, center - x + y, center + x + y, color, seed);
        ++dustIndex;
    }
    DrawBatch(batch.data(), count, m_dustPS, m_alphaBlend);

    count = 0;
    for (const SparkParticle& p : sparks)
    {
        if (!p.IsActive()) continue;
        const XMVECTOR center = Load3(p.GetPosition());
        const XMVECTOR vel = Load3(p.GetVelocity());
        const XMVECTOR dir = SafeNormalize(vel, XMVectorSet(0, 1, 0, 0));
        const XMVECTOR forward = SafeNormalize(XMVectorSubtract(eye, center), XMVectorSet(0, 0, -1, 0));
        const XMVECTOR side = SafeNormalize(XMVector3Cross(dir, forward), XMVectorSet(1, 0, 0, 0));
        const float speed = XMVectorGetX(XMVector3Length(vel));
        const float length = (std::min)(0.28f, (std::max)(p.GetWidth() * 3.0f, speed * 0.024f));
        const XMVECTOR bottom = XMVectorSubtract(center, XMVectorScale(dir, length));
        const XMVECTOR x = XMVectorScale(side, p.GetWidth() * 0.5f);
        // UV y=0 is the bright head, y=1 is the tail.
        appendQuad(bottom - x, bottom + x, center - x, center + x, p.GetColor(), 0.0f);
    }
    DrawBatch(batch.data(), count, m_sparkPS, m_addBlend);

    context->OMSetBlendState(oldBlend, oldFactor, oldMask);
    context->OMSetDepthStencilState(oldDepth, oldStencil);
    context->RSSetState(oldRaster);
    context->IASetVertexBuffers(0, 1, &oldVB, &oldStride, &oldOffset);
    context->IASetInputLayout(oldLayout);
    context->IASetPrimitiveTopology(oldTopology);
    context->VSSetShader(oldVS, nullptr, 0);
    context->PSSetShader(oldPS, nullptr, 0);
    context->VSSetConstantBuffers(0, 1, &oldVSCB);
    SAFE_RELEASE(oldVSCB); SAFE_RELEASE(oldPS); SAFE_RELEASE(oldVS);
    SAFE_RELEASE(oldLayout); SAFE_RELEASE(oldVB);
    SAFE_RELEASE(oldRaster); SAFE_RELEASE(oldDepth); SAFE_RELEASE(oldBlend);
}
