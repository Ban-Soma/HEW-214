#include "TrajectoryRenderer.h"
#include "Camera.h"
#include "DirectX.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdint>
#include "Profiler.h"

namespace
{
    // Independent radius/height controls; no effect on the trajectory hit geometry.
    constexpr float GROUND_GLOW_WIDTH = 5.0f;
    constexpr float PLASMA_WIDTH = 2.7f;
    constexpr float PLASMA_HEIGHT = 0.24f;
    // Height is fixed: do not animate the center of the trajectory.
    const char* kTrailVS = R"HLSL(
struct VS_IN
{
    float3 center : POSITION0;
    float2 perpendicular : TEXCOORD0;
    float2 uv : TEXCOORD1;
    float age : TEXCOORD2;
    float width : TEXCOORD3;
    float kind : TEXCOORD4;
};
struct VS_OUT
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float age : TEXCOORD1;
    float kind : TEXCOORD2;
};
cbuffer TrailVS : register(b0)
{
    float4x4 view;
    float4x4 projection;
    float4 parameters; // camera xyz, elapsed time
    float4 parametersHeight;
};
VS_OUT main(VS_IN vin)
{
    VS_OUT v;
    float3 worldPos = vin.center;
    if (vin.kind < 0.5f)
    {
        // Projected glow on the ground (floor plane y=0.10).
        worldPos.y = 0.125f;
        worldPos.xz += vin.perpendicular * vin.uv.y * vin.width * 0.5f;
    }
    else
    {
        // Camera-facing cross section around the horizontal trail tangent.
        // The miter length on joints is carried by the perpendicular.
        float miter = max(length(vin.perpendicular),0.001f);
        float2 side = vin.perpendicular / miter;
        float3 tangent = float3(side.y,0.0f,-side.x);
        if (vin.kind > 1.5f)
        {
            worldPos.y = max(vin.center.y,0.15f) + parametersHeight.x;
        }
        float3 eye = parameters.xyz-worldPos;
        float3 axis = cross(tangent,eye);
        // Choose a consistent orientation with the ground perpendicular.
        if (dot(axis,float3(side.x,0.0f,side.y)) < 0.0f) axis = -axis;
        if (dot(axis,axis)<0.000001f) axis = float3(side.x,0.0f,side.y);
        axis *= rsqrt(max(dot(axis,axis),0.000001f));
        worldPos += axis * vin.uv.y * vin.width * 0.5f * miter;
    }
    v.position = mul(float4(worldPos, 1.0f), view);
    v.position = mul(v.position, projection);
    v.uv = vin.uv;
    v.age = vin.age;
    v.kind = vin.kind;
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
};
cbuffer TrailPS : register(b0)
{
    float4 parameters;
};
float4 main(PS_IN pin) : SV_TARGET0
{
    float t = parameters.x;
    float life = saturate(1.0f - pin.age / max(parameters.y, 0.001f));
    life = smoothstep(0.0f, 0.28f, life);
    float u = pin.uv.x;
    float y = pin.uv.y;
    float pending = smoothstep(1.0f, 3.0f, parameters.z);
    // Short highlights move along a fixed conductor (one every 7.0 world units).
    // Only brightness changes; neither the center nor the width oscillates.
    float phase = frac(u/7.0f - t*1.6f);
    float charge = 1.0f-smoothstep(0.015f,0.095f,abs(phase-0.5f));
    float pulse = 0.94f + 0.06f*charge;
    if (pin.kind < 0.5f)
    {
        // Wide blue underglow with a smooth falloff, without a flat white strip.
        float halo = 1.0f-smoothstep(0.0f,1.0f,abs(y));
        float3 color = float3(0.025f,0.28f,0.90f) * (0.55f+0.45f*pending);
        return float4(color * pulse, halo*halo*life*(0.25f+0.16f*pending));
    }
    if (pin.kind < 1.5f)
    {
        float edge = 1.0f-smoothstep(0.15f,1.0f,abs(y));
        float3 color = float3(0.30f,1.2f,2.65f)*(0.75f+0.5f*pending);
        return float4(color, edge*life*saturate(parameters.w));
    }
    // Stationary, narrow hot core and a soft blue envelope.
    // A round-looking cross section is shaded on the camera-facing sheet.
    float r = abs(y);
    float field = 1.0f-smoothstep(0.08f,1.0f,r);
    float shoulder = 1.0f-smoothstep(0.10f,0.52f,r);
    float core = 1.0f-smoothstep(0.035f,0.22f,r);
    float3 color = float3(0.035f,0.24f,0.96f)*field
        + float3(0.12f,0.62f,1.45f)*shoulder
        + float3(1.45f,2.25f,3.0f)*core;
    // Brief energy packets are a brightness accent, not a moving wavy mesh.
    float surge = 1.0f + 0.20f*charge
        + pending*(0.50f+0.25f*charge);
    float alpha = saturate((field*0.24f + shoulder*0.30f + core*0.78f)*life);
    return float4(color*pulse*surge,alpha);
}
)HLSL";

    DirectX::XMFLOAT2 TrailPerp(const DirectX::XMFLOAT3& a, const DirectX::XMFLOAT3& b)
    {
        const float x=b.x-a.x,z=b.z-a.z;
        const float len=std::sqrt(x*x+z*z);
        return len>0.0001f ? DirectX::XMFLOAT2(-z/len,x/len) : DirectX::XMFLOAT2(0,0);
    }

    DirectX::XMFLOAT2 JoinPerp(const std::vector<DirectX::XMFLOAT3>& p, size_t i,
        size_t first, const DirectX::XMFLOAT2& fallback)
    {
        if(i<=first || i+1>=p.size()) return fallback;
        const auto a=TrailPerp(p[i-1],p[i]),b=TrailPerp(p[i],p[i+1]);
        float x=a.x+b.x,y=a.y+b.y;
        const float len=std::sqrt(x*x+y*y);
        if(len<0.10f || a.x*b.x+a.y*b.y < -0.80f ||
            (a.x*a.x+a.y*a.y)<0.5f || (b.x*b.x+b.y*b.y)<0.5f) return fallback;
        x/=len; y/=len;
        const float scale = 1.0f/(std::max)(0.55f,x*b.x+y*b.y);
        return {x*scale,y*scale};
    }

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
    float width, float kind,
    float u0, float u1)
{
    if (m_vertices.size() + 6 > kMaxVertices) return;

    const float dx = b.x - a.x;
    const float dz = b.z - a.z;
    const float length = std::sqrt(dx * dx + dz * dz);
    if (length < 0.0001f) return;

    const DirectX::XMFLOAT2 perp(-dz / length, dx / length);
    AddRibbonJoined(a,b,perp,perp,ageA,ageB,width,kind,u0,u1);
}

void TrajectoryRenderer::AddRibbonJoined(const DirectX::XMFLOAT3& a,
    const DirectX::XMFLOAT3& b, DirectX::XMFLOAT2 perpA, DirectX::XMFLOAT2 perpB,
    float ageA,float ageB,float width,float kind,float u0,float u1)
{
    if (m_vertices.size() + 6 > kMaxVertices) return;
    const Vertex aLeft = { a, perpA, {u0, -1.0f}, ageA, width, kind };
    const Vertex aRight = { a, perpA, {u0, 1.0f}, ageA, width, kind };
    const Vertex bLeft = { b, perpB, {u1, -1.0f}, ageB, width, kind };
    const Vertex bRight = { b, perpB, {u1, 1.0f}, ageB, width, kind };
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
            if (m_vertices.size() + 12 > sparkVertexLimit) return;
            const std::uint32_t seed =
                static_cast<std::uint32_t>(i * 2654435761u) ^
                static_cast<std::uint32_t>(j * 2246822519u) ^
                (frame * 3266489917u);
            // 放電は全部点灯させず半分程度に間引く。
            if (Hash01(seed) < 0.63f) continue;

            const float t0 = (static_cast<float>(j) + 0.15f +
                0.4f * Hash01(seed + 1u)) /
                static_cast<float>(count);
            const float span = (std::min)(0.25f, 0.23f / (std::max)(length, 0.01f));
            const float t1 = (std::min)(0.98f, t0 + span);
            const float tm = (t0 + t1) * 0.5f;
            const float side = Hash01(seed + 2u) < 0.5f ? -1.0f : 1.0f;
            const float offset = m_width * (0.6f + Hash01(seed + 3u) * 0.8f);
            const float kink = m_width * (0.3f + Hash01(seed + 4u) * 0.7f);

            DirectX::XMFLOAT3 p0 = Lerp(a, b, t0);
            DirectX::XMFLOAT3 p1 = Lerp(a, b, tm);
            DirectX::XMFLOAT3 p2 = Lerp(a, b, t1);
            p0.x += nx * side * offset * 0.10f;
            p0.z += nz * side * offset * 0.10f;
            p1.x += nx * side * (offset + kink);
            p1.z += nz * side * (offset + kink);
            p2.x += nx * side * offset * 0.55f;
            p2.z += nz * side * offset * 0.55f;
            p0.y = (std::max)(p0.y,0.15f) + PLASMA_HEIGHT;
            p1.y = (std::max)(p1.y,0.15f) + PLASMA_HEIGHT + 0.06f + Hash01(seed+6u)*0.20f;
            p2.y = (std::max)(p2.y,0.15f) + PLASMA_HEIGHT*0.5f;

            const float age = pointTimes[i] +
                (pointTimes[i + 1] - pointTimes[i]) * tm;
            const float width = 0.030f + Hash01(seed + 5u) * 0.035f;
            AddRibbonSegment(p0, p1, age, age, width, 1.0f, 0.0f, 0.5f);
            AddRibbonSegment(p1, p2, age, age, width, 1.0f, 0.5f, 1.0f);
        }
    }
}

void TrajectoryRenderer::Draw(const std::vector<DirectX::XMFLOAT3>& points,const std::vector<float>& pointTimes,float lifeTime,float elapsedTime,Camera* camera,float brightness)
{
    PROFILE_SCOPE("Trajectory.Draw");
    if (!camera || points.size() < 2 || points.size() != pointTimes.size()) return;
    if (!m_initialized)
    {
        if (m_attempted || !Init()) return;
    }

    m_vertices.clear();
    const size_t numSegments = points.size() - 1;
    const size_t firstSegment = numSegments > kMaxSegments ? numSegments - kMaxSegments : 0;
    float distanceAlongTrail = 0.0f;

    // The fixed-height trail needs no extra subdivisions for vertex animation.
    // Along each straight segment, UV.x still carries the full world distance.
    for (size_t i = firstSegment; i < numSegments; ++i)
    {
        const auto& a=points[i]; const auto& b=points[i+1];
        const float dx=b.x-a.x,dz=b.z-a.z;
        const float length=std::sqrt(dx*dx+dz*dz);
        if(length<0.0001f) continue;
        const auto perp=TrailPerp(a,b);
        const auto start=JoinPerp(points,i,firstSegment,perp);
        const auto end=JoinPerp(points,i+1,firstSegment,perp);
        const float u0=distanceAlongTrail,u1=distanceAlongTrail+length;
        AddRibbonJoined(a,b,start,end,pointTimes[i],pointTimes[i+1],
            m_width*GROUND_GLOW_WIDTH,0.0f,u0,u1);
        AddRibbonJoined(a,b,start,end,pointTimes[i],pointTimes[i+1],
            m_width*PLASMA_WIDTH,2.0f,u0,u1);
        distanceAlongTrail+=length;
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
    const auto eye=camera->GetPos();
    vsConstants.parameters = DirectX::XMFLOAT4(eye.x,eye.y,eye.z,elapsedTime);
    vsConstants.parametersHeight = DirectX::XMFLOAT4(PLASMA_HEIGHT,0.0f,0.0f,0.0f);
    PSConstants psConstants = {};
    psConstants.parameters = DirectX::XMFLOAT4(
        elapsedTime, lifeTime, brightness, m_sparkIntensity*brightness);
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
