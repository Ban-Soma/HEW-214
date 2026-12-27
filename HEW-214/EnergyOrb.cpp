#include "EnergyOrb.h"
#include "Energy.h"
#include "Camera.h"
#include "DirectX.h"
#include "Geometory.h"
#include "ElectricVisual.h"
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
    for(size_t i=0;i<m_spent.size();++i)
    {
        if(m_spent[i]>0.0f)m_spent[i]=(std::max)(0.0f,m_spent[i]-dt);
        else m_gained[i]=(std::max)(0.0f,m_gained[i]-dt);
    }
}

void EnergyOrb::Sync(const Energy& energy)
{
    const int count=energy.GetLampCapacity();
    const int lit=energy.GetLitLampCount();
    if(m_lit<0 || static_cast<int>(m_spent.size())!=count)
    {
        m_spent.assign(count,0.0f); m_gained.assign(count,0.0f);
        m_spendSerial.resize(count);m_gainSerial.resize(count);
        for(int i=0;i<count;++i){m_spendSerial[i]=energy.GetSpendSerial(i);m_gainSerial[i]=energy.GetGainSerial(i);}
        m_lit=lit;return;
    }
    for(int i=0;i<count;++i)
    {
        if(m_spendSerial[i]!=energy.GetSpendSerial(i)){m_spent[i]=0.22f;m_gained[i]=0.0f;}
        if(m_gainSerial[i]!=energy.GetGainSerial(i) && i<lit && !energy.IsOverheated())m_gained[i]=0.36f;
        m_spendSerial[i]=energy.GetSpendSerial(i);m_gainSerial[i]=energy.GetGainSerial(i);
    }
    m_lit=lit;
}
void EnergyOrb::Draw(const Energy& energy, Camera& camera,
    const DirectX::XMFLOAT3& playerPos)
{
    if (!m_vs || !m_ps || !m_sphere) return;
    const int count = energy.GetLampCapacity();
    if (count <= 0) return;
    if (m_lit < 0) Sync(energy);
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
        const float spend=m_spent[i]/0.22f, gain=spend>0?0.0f:m_gained[i]/0.36f;
        if (i>=lit && spend<=0.0f && !overheat) continue;
        // Fixed X positions: only vertical bobbing, no revolution.
        const float x=playerPos.x+(i-(count-1)*0.5f)*0.65f;
        const float y=playerPos.y+1.28f+0.15f*sinf(m_orbitTime*3.2f+i*1.5f);
        const float z=playerPos.z+0.05f;
        float size=0.12f;
        DirectX::XMFLOAT4 tint={0.35f,1.25f,1.75f,1.0f};
        if (overheat) { tint={1.3f*blink,0.14f*blink,0.1f*blink,1.0f}; }
        else if (spend>0.0f)
        {
            size*=0.7f+1.6f*spend;
            tint={2.6f*spend,3.5f*spend,4.0f*spend,1.0f};
        }
        else if (gain>0.0f)
        {
            const float t=1.0f-gain;
            const float flash=(std::max)(0.0f,1.0f-std::abs(t-0.78f)/0.22f);
            size*=0.30f+0.70f*t+0.35f*flash;
            tint={0.35f+1.2f*flash,1.25f+1.5f*flash,1.75f+1.65f*flash,1.0f};
        }
        if (gain>0.0f || spend>0.0f)
        {
            // Charge gain gathers irregular blue-white bolts into the orb.
            const float radius=gain>0.0f?0.12f+0.68f*gain:0.16f+0.58f*(1.0f-spend);
            const float alpha=gain>0.0f?(std::min)(1.0f,gain*2.0f):spend;
            const auto eye=camera.GetPos();
            const auto tick=ElectricVisual::Tick(m_orbitTime);
            for(int j=0;j<5;++j)
            {
                const float a=j*DirectX::XM_2PI/5 + m_orbitTime*3.0f;
                const DirectX::XMFLOAT3 q{x+cosf(a)*radius,y+0.30f*sinf(a*2.0f)*radius,z+sinf(a)*radius};
                const DirectX::XMFLOAT3 v{x+cosf(a+0.15f)*0.10f,y,z+sinf(a+0.15f)*0.10f};
                ElectricVisual::Bolt(q,v,eye,tick*389u+std::uint32_t(j)*71u,4,0.12f,0.028f,alpha,false,false);
            }
        }
        const auto S=DirectX::XMMatrixScaling(size,size,size);
        const auto T=DirectX::XMMatrixTranslation(x,y,z);
        DirectX::XMStoreFloat4x4(&matrices[0],DirectX::XMMatrixTranspose(S*T));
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
    m_lit=-1; m_spent.clear(); m_gained.clear();
    m_sphere.reset();
    m_ps.reset();
    m_vs.reset();
}
