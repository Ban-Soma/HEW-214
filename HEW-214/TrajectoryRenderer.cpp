#include "TrajectoryRenderer.h"
#include "Camera.h"
#include "DirectX.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdint>

namespace
{
    const char* kTrailVS = R"HLSL(
struct VS_IN
{
    float3 center : POSITION0;
    float2 perpendicular : TEXCOORD0;
    float2 uv : TEXCOORD1;
    float age : TEXCOORD2;
    float width : TEXCOORD3;
    float kind : TEXCOORD4;
    float fadeAge : TEXCOORD5;
};
struct VS_OUT
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float age : TEXCOORD1;
    float kind : TEXCOORD2;
    float fadeAge : TEXCOORD3;
};
cbuffer TrailVS : register(b0)
{
    float4x4 view;
    float4x4 projection;
    float4 parameters;
};
VS_OUT main(VS_IN vin)
{
    VS_OUT v;
    float3 worldPos = vin.center;
    worldPos.xz += vin.perpendicular * vin.uv.y * vin.width * 0.5f;
    worldPos.y += 0.045f + vin.kind * 0.015f;
    v.position = mul(float4(worldPos, 1.0f), view);
    v.position = mul(v.position, projection);
    v.uv = vin.uv;
    v.age = vin.age;
    v.kind = vin.kind;
    v.fadeAge = vin.fadeAge;
    return v;

}
)HLSL";

    const char* kTrailPS = R"HLSL(
struct PS_IN
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float age : TEXCOORD1;
    float kind : TEXCOORD2;
    float fadeAge : TEXCOORD3;
};
cbuffer TrailPS : register(b0)
{
    float4 parameters;
    float4 fadeParameters;
};
float4 main(PS_IN pin) : SV_TARGET0
{
    float t = parameters.x;
    float life = saturate(1.0f - pin.age / max(parameters.y, 0.001f));
    float edge = abs(pin.uv.y);
    float glow = pow(saturate(1.0f - edge), 1.6f);
    float core = pow(saturate(1.0f - edge * 3.0f), 4.0f);
   float fade = 1.0f;

    if (fadeParameters.z > 0.5f)
    {
        float fadeBoundary = fadeParameters.x;
        float fadeWidth = max(fadeParameters.y, 0.001f);

        fade = smoothstep(
            fadeBoundary - fadeWidth,
            fadeBoundary,
            pin.uv.x
        );
    }
    if (pin.kind > 0.5f)
    {
        float3 color = float3(0.55f, 2.0f, 3.5f) * (0.55f + 0.45f * core)
                     * parameters.w * life;
        return float4(color, saturate((0.40f + 0.60f * core) * life));
    }
    float wave = sin(pin.uv.x * 29.0f - t * 21.0f +
                     sin(pin.uv.x * 7.0f + t * 10.0f));
    float flicker = 0.78f + 0.22f * wave;
    float3 glowColor = float3(0.02f, 0.44f, 1.35f) * glow;
    float3 coreColor = float3(1.4f, 2.5f, 3.1f) * core;
   float trailLife =
        (fadeParameters.z > 0.5f) ? 1.0f : life;

    float3 color =
        (glowColor + coreColor) * flicker * parameters.z * trailLife;

    float alpha =
        saturate((glow * 0.48f + core) * trailLife);

     return float4(color * fade, alpha * fade);
}
)HLSL";

    // 同じ位置と時間区間なら毎フレーム同じ分布になる軽量ハッシュ。
    float Hash01(std::uint32_t value)
    {
        value ^= value >> 16;
        value *= 0x7feb352du;
        value ^= value >> 15;
        value *= 0x846ca68bu;
        value ^= value >> 16;
        return static_cast<float>(value & 0x00ffffffu) / 16777216.0f;
    }

    DirectX::XMFLOAT3 Lerp(const DirectX::XMFLOAT3& a,
        const DirectX::XMFLOAT3& b, float t)
    {
        return { a.x + (b.x - a.x) * t,
                a.y + (b.y - a.y) * t,
                a.z + (b.z - a.z) * t };
    }
}

TrajectoryRenderer::~TrajectoryRenderer()
{
    Release();
}

void TrajectoryRenderer::Release()
{
    if (m_rasterizerState) { m_rasterizerState->Release(); m_rasterizerState = nullptr; }
    if (m_depthState) { m_depthState->Release(); m_depthState = nullptr; }
    if (m_blendState) { m_blendState->Release(); m_blendState = nullptr; }
    if (m_vertexBuffer) { m_vertexBuffer->Release(); m_vertexBuffer = nullptr; }
    m_initialized = false;
}

bool TrajectoryRenderer::Init()
{
    m_attempted = true;
    ID3D11Device* device = GetDevice();
    if (!device) return false;

    if (FAILED(m_vs.Compile(kTrailVS)) || FAILED(m_ps.Compile(kTrailPS)))
    {
        OutputDebugStringA("TrajectoryRenderer: shader compilation failed.\n");
        return false;
    }

    D3D11_BUFFER_DESC bufferDesc = {};
    bufferDesc.ByteWidth = sizeof(Vertex) * kMaxVertices;
    bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
    bufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(device->CreateBuffer(&bufferDesc, nullptr, &m_vertexBuffer)))
    {
        Release();
        return false;
    }

    D3D11_BLEND_DESC blendDesc = {};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(device->CreateBlendState(&blendDesc, &m_blendState)))
    {
        Release();
        return false;
    }

    D3D11_DEPTH_STENCIL_DESC depthDesc = {};
    depthDesc.DepthEnable = TRUE;
    depthDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    depthDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(device->CreateDepthStencilState(&depthDesc, &m_depthState)))
    {
        Release();
        return false;
    }

    D3D11_RASTERIZER_DESC rasterDesc = {};
    rasterDesc.FillMode = D3D11_FILL_SOLID;
    rasterDesc.CullMode = D3D11_CULL_NONE;
    rasterDesc.DepthClipEnable = TRUE;
    if (FAILED(device->CreateRasterizerState(&rasterDesc, &m_rasterizerState)))
    {
        Release();
        return false;
    }

    m_vertices.reserve(kMaxVertices);
    m_initialized = true;
    return true;
}

void TrajectoryRenderer::AddRibbonSegment(
    const DirectX::XMFLOAT3& a,
    const DirectX::XMFLOAT3& b,
    float ageA, float ageB,
    float fadeAgeA, float fadeAgeB,
    float width, float kind,
    float u0, float u1)
{
    if (m_vertices.size() + 6 > kMaxVertices) return;

    const float dx = b.x - a.x;
    const float dz = b.z - a.z;
    const float length = std::sqrt(dx * dx + dz * dz);
    if (length < 0.0001f) return;

    const DirectX::XMFLOAT2 perp(-dz / length, dx / length);
    const Vertex aLeft = { a, perp, {u0, -1.0f}, ageA, width, kind, fadeAgeA };
    const Vertex aRight = { a, perp, {u0, 1.0f}, ageA, width, kind, fadeAgeA };
    const Vertex bLeft = { b, perp, {u1, -1.0f}, ageB, width, kind, fadeAgeB };
    const Vertex bRight = { b, perp, {u1, 1.0f}, ageB, width, kind, fadeAgeB };
    m_vertices.push_back(aLeft);
    m_vertices.push_back(aRight);
    m_vertices.push_back(bLeft);
    m_vertices.push_back(bLeft);
    m_vertices.push_back(aRight);
    m_vertices.push_back(bRight);
}

void TrajectoryRenderer::AddSparks(
    const std::vector<DirectX::XMFLOAT3>& points,
    const std::vector<float>& pointTimes,
    size_t firstSegment,
    float elapsedTime)
{
    if (m_sparkIntensity <= 0.0f || m_sparkSpacing <= 0.01f) return;

    // 放電の形状を0.08秒ごとに変更する。
    const std::uint32_t frame = static_cast<std::uint32_t>(
        (std::max)(0.0f, elapsedTime) * 12.5f);
    const size_t baseVertices = m_vertices.size();
    const size_t sparkVertexLimit = (std::min)(
        static_cast<size_t>(kMaxVertices),
        baseVertices + static_cast<size_t>(kMaxSparkSegments) * 6);

    for (size_t i = firstSegment; i + 1 < points.size(); ++i)
    {
        const DirectX::XMFLOAT3& a = points[i];
        const DirectX::XMFLOAT3& b = points[i + 1];
        const float dx = b.x - a.x;
        const float dz = b.z - a.z;
        const float length = std::sqrt(dx * dx + dz * dz);
        if (length < 0.0001f) continue;

        const float nx = -dz / length;
        const float nz = dx / length;
        // 間隔ごとに最大数を制限して、大量の短い線分でも負荷を一定にする。
        const int count = (std::min)(4, static_cast<int>(length / m_sparkSpacing));
        for (int j = 0; j < count; ++j)
        {
            if (m_vertices.size() + 18 > sparkVertexLimit) return;
            const std::uint32_t seed =
                static_cast<std::uint32_t>(i * 2654435761u) ^
                static_cast<std::uint32_t>(j * 2246822519u) ^
                (frame * 3266489917u);
            // 放電は全部点灯させず半分程度に間引く。
            if (Hash01(seed) < 0.38f) continue;

            const float t0 = (static_cast<float>(j) + 0.15f +
                0.4f * Hash01(seed + 1u)) /
                static_cast<float>(count);
            const float span = (std::min)(0.25f, 0.10f / (std::max)(length, 0.01f));
            const float t1 = (std::min)(0.98f, t0 + span);
            const float tm = (t0 + t1) * 0.5f;
            const float side = Hash01(seed + 2u) < 0.5f ? -1.0f : 1.0f;
            const float offset = m_width * (0.6f + Hash01(seed + 3u) * 0.8f);
            const float kink = m_width * (0.3f + Hash01(seed + 4u) * 0.7f);

            DirectX::XMFLOAT3 p0 = Lerp(a, b, t0);
            DirectX::XMFLOAT3 p1 = Lerp(a, b, tm);
            DirectX::XMFLOAT3 p2 = Lerp(a, b, t1);
            p0.x += nx * side * offset * 0.30f;
            p0.z += nz * side * offset * 0.30f;
            p1.x += nx * side * (offset + kink);
            p1.z += nz * side * (offset + kink);
            p2.x += nx * side * offset * 0.55f;
            p2.z += nz * side * offset * 0.55f;

            const float age = pointTimes[i] +
                (pointTimes[i + 1] - pointTimes[i]) * tm;
            const float width = 0.012f + Hash01(seed + 5u) * 0.018f;
            AddRibbonSegment(p0, p1, age, age, 0.0f, 0.0f, width, 1.0f, 0.0f, 0.5f);
            AddRibbonSegment(p1, p2, age, age, 0.0f, 0.0f, width, 1.0f, 0.5f, 1.0f);
        }
    }
}

void TrajectoryRenderer::Draw(const std::vector<DirectX::XMFLOAT3>& points,const std::vector<float>& pointTimes, const std::vector<float>& fadePointTimes, float lifeTime,float elapsedTime,Camera* camera,float brightness, float fadeDistance, float fadeWidth, bool useFade, float trailDistanceOffset)
{
    if (!camera || points.size() < 2 || points.size() != pointTimes.size() || points.size() != fadePointTimes.size()) return;
    if (!m_initialized)
    {
        if (m_attempted || !Init()) return;
    }

    m_vertices.clear();
    const size_t numSegments = points.size() - 1;
    const size_t firstSegment = numSegments > kMaxSegments ? numSegments - kMaxSegments : 0;
    float distanceAlongTrail = trailDistanceOffset;

    // 描画対象外の古い線分も距離に加算
    for (size_t i = 0; i < firstSegment; ++i)
    {
        const float dx = points[i + 1].x - points[i].x;
        const float dz = points[i + 1].z - points[i].z;

        distanceAlongTrail += sqrtf(dx * dx + dz * dz);
    }


    for (size_t i = firstSegment; i < numSegments; ++i)
    {
        const float dx = points[i + 1].x - points[i].x;
        const float dz = points[i + 1].z - points[i].z;
        const float length = sqrtf(dx * dx + dz * dz);
        if (length < 0.0001f) continue;
        AddRibbonSegment(points[i], points[i + 1],
            pointTimes[i], pointTimes[i + 1],
            fadePointTimes[i], fadePointTimes[i + 1],
            m_width*5, 0.0f,
            distanceAlongTrail, distanceAlongTrail + length);
        distanceAlongTrail += length;
    }

    AddSparks(points, pointTimes, firstSegment, elapsedTime);
    if (m_vertices.empty()) return;

    ID3D11DeviceContext* context = GetContext();
    if (!context) return;

    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (FAILED(context->Map(m_vertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
    std::memcpy(mapped.pData, m_vertices.data(), sizeof(Vertex) * m_vertices.size());
    context->Unmap(m_vertexBuffer, 0);

    VSConstants vsConstants = {};
    vsConstants.view = camera->GetViewMatrix();
    vsConstants.projection = camera->GetProjectionMatrix();
    vsConstants.parameters = DirectX::XMFLOAT4(m_width, 0.0f, 0.0f, 0.0f);
    PSConstants psConstants = {};
    psConstants.parameters = DirectX::XMFLOAT4(
        elapsedTime, lifeTime, brightness, m_sparkIntensity*brightness);
    psConstants.fadeParameters = DirectX::XMFLOAT4(
        fadeDistance, fadeWidth, useFade ? 1.0f : 0.0f, 0.0f);
    m_vs.WriteBuffer(0, &vsConstants);
    m_ps.WriteBuffer(0, &psConstants);

    ID3D11BlendState* oldBlend = nullptr;
    FLOAT oldBlendFactor[4] = {};
    UINT oldSampleMask = 0;
    context->OMGetBlendState(&oldBlend, oldBlendFactor, &oldSampleMask);
    ID3D11DepthStencilState* oldDepth = nullptr;
    UINT oldStencilRef = 0;
    context->OMGetDepthStencilState(&oldDepth, &oldStencilRef);
    ID3D11RasterizerState* oldRasterizer = nullptr;
    context->RSGetState(&oldRasterizer);

    const FLOAT blendFactor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    context->OMSetBlendState(m_blendState, blendFactor, 0xffffffff);
    context->OMSetDepthStencilState(m_depthState, 0);
    context->RSSetState(m_rasterizerState);

    m_vs.Bind();
    m_ps.Bind();
    UINT stride = sizeof(Vertex);
    UINT offset = 0;
    context->IASetVertexBuffers(0, 1, &m_vertexBuffer, &stride, &offset);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->Draw(static_cast<UINT>(m_vertices.size()), 0);

    context->OMSetBlendState(oldBlend, oldBlendFactor, oldSampleMask);
    context->OMSetDepthStencilState(oldDepth, oldStencilRef);
    context->RSSetState(oldRasterizer);
    if (oldBlend) oldBlend->Release();
    if (oldDepth) oldDepth->Release();
    if (oldRasterizer) oldRasterizer->Release();
}
