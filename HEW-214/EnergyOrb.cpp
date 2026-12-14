#include "EnergyOrb.h"
#include "Energy.h"
#include "Camera.h"
#include "DirectX.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
    struct Vertex { float x, y, z, u, v; };
    const char* ORB_VS = R"(
        struct In { float3 pos:POSITION0; float2 uv:TEXCOORD0; };
        struct Out { float4 pos:SV_POSITION; float3 normal:TEXCOORD0; };
        cbuffer Matrices : register(b0) { float4x4 world; float4x4 view; float4x4 proj; };
        Out main(In v) {
            Out o;
            o.pos = mul(float4(v.pos,1), world);
            o.pos = mul(o.pos, view);
            o.pos = mul(o.pos, proj);
            o.normal = normalize(v.pos);
            return o;
        })";
    const char* ORB_PS = R"(
        cbuffer OrbTint : register(b0) { float4 tint; };
        struct In { float4 pos:SV_POSITION; float3 normal:TEXCOORD0; };
        float4 main(In i) : SV_TARGET {
            float facing = saturate(i.normal.y * 0.25 + 0.75);
            return float4(tint.rgb * facing, tint.a);
        })";
}

bool EnergyOrb::Initialize()
{
    Shutdown();
    m_vs.reset(new VertexShader());
    m_ps.reset(new PixelShader());
    if (FAILED(m_vs->Compile(ORB_VS)) || FAILED(m_ps->Compile(ORB_PS)))
    {
        Shutdown(); return false;
    }
    // UV sphere, fixed low-poly mesh. No per-frame allocation.
    const int slices = 16, stacks = 10;
    const float pi = DirectX::XM_PI;
    std::vector<Vertex> v;
    v.reserve(slices * stacks * 6);
    auto at = [=](int lat, int lon) -> Vertex {
        const float a = pi * lat / stacks;
        const float b = 2.0f * pi * lon / slices;
        return { sinf(a) * cosf(b), cosf(a), sinf(a) * sinf(b),
                 static_cast<float>(lon) / slices, static_cast<float>(lat) / stacks };
        };
    for (int a = 0; a < stacks; ++a) for (int b = 0; b < slices; ++b)
    {
        const Vertex p00 = at(a, b), p01 = at(a, b + 1);
        const Vertex p10 = at(a + 1, b), p11 = at(a + 1, b + 1);
        v.push_back(p00); v.push_back(p01); v.push_back(p10);
        v.push_back(p10); v.push_back(p01); v.push_back(p11);
    }
    MeshBuffer::Description desc = {};
    desc.pVtx = v.data();
    desc.vtxCount = static_cast<UINT>(v.size());
    desc.vtxSize = sizeof(Vertex);
    desc.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    desc.isWrite = false;
    m_sphere.reset(new MeshBuffer());
    if (FAILED(m_sphere->Create(desc))) { Shutdown(); return false; }
    return true;
}

void EnergyOrb::Update(float dt)
{
    m_orbitTime += (std::max)(0.0f, dt);
}

void EnergyOrb::Draw(const Energy& energy, Camera& camera,
    const DirectX::XMFLOAT3& playerPos)
{
    if (!m_vs || !m_ps || !m_sphere) return;
    const int count = energy.GetLampCapacity();
    if (count <= 0) return;
    const int lit = energy.GetLitLampCount();
    const bool overheat = energy.IsOverheated();
    const float blink = energy.GetOverheatBlink();
    ID3D11DeviceContext* ctx = GetContext();
    ID3D11BlendState* oldBlend = nullptr;
    ID3D11DepthStencilState* oldDepth = nullptr;
    FLOAT factor[4] = {};
    UINT mask = 0, stencil = 0;
    ctx->OMGetBlendState(&oldBlend, factor, &mask);
    ctx->OMGetDepthStencilState(&oldDepth, &stencil);
    SetBlendMode(BLEND_ADD);
    SetDepthTest(DEPTH_READONLY);

    DirectX::XMFLOAT4X4 matrices[3];
    matrices[1] = camera.GetViewMatrix();
    matrices[2] = camera.GetProjectionMatrix();
    for (int i = 0; i < count; ++i)
    {
        const float angle = m_orbitTime * 1.4f + DirectX::XM_2PI * i / count;
        const float x = playerPos.x + cosf(angle) * 0.60f;
        const float y = playerPos.y + 1.35f + 0.07f * sinf(m_orbitTime * 2.0f + i);
        const float z = playerPos.z + sinf(angle) * 0.60f;
        // Player scale does not affect orb size.
        const auto S = DirectX::XMMatrixScaling(0.105f, 0.105f, 0.105f);
        const auto T = DirectX::XMMatrixTranslation(x, y, z);
        DirectX::XMStoreFloat4x4(&matrices[0], DirectX::XMMatrixTranspose(S * T));
        DirectX::XMFLOAT4 tint;
        if (overheat)
            tint = { 1.3f * blink, 0.14f * blink, 0.1f * blink, 1.0f };
        else if (i < lit)
            tint = { 0.35f, 1.25f, 1.75f, 1.0f };
        else
            tint = { 0.17f, 0.21f, 0.24f, 1.0f };
        m_vs->WriteBuffer(0, matrices);
        m_ps->WriteBuffer(0, &tint);
        m_vs->Bind();
        m_ps->Bind();
        m_sphere->Draw();
    }
    ctx->OMSetBlendState(oldBlend, factor, mask);
    ctx->OMSetDepthStencilState(oldDepth, stencil);
    if (oldBlend) oldBlend->Release();
    if (oldDepth) oldDepth->Release();
}

void EnergyOrb::Shutdown()
{
    m_sphere.reset();
    m_ps.reset();
    m_vs.reset();
}
