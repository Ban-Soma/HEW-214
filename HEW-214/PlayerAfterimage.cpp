#include "PlayerAfterimage.h"
#include "Model.h"
#include "Camera.h"
#include "ShaderList.h"
#include "DirectX.h"
#include <algorithm>
#include <cmath>

namespace
{
    const char* GHOST_PS = R"(
        cbuffer GhostColor : register(b0)
        {
            float4 tint;
        };
        float4 main(float4 pos : SV_POSITION) : SV_TARGET
        {
            return tint;
        }
    )";
}

bool PlayerAfterimage::Initialize()
{

    ID3D11Device* device = GetDevice();

    printf("Afterimage device: %p\n",static_cast<void*>(device));
    Shutdown();
    m_pixelShader.reset(new PixelShader());
    if (FAILED(m_pixelShader->Compile(GHOST_PS)))
    {
        Shutdown();
        return false;
    }

    D3D11_BLEND_DESC bd = {};
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(GetDevice()->CreateBlendState(&bd, &m_blend)))
    {
        Shutdown();
        return false;
    }

    D3D11_DEPTH_STENCIL_DESC dd = {};
    dd.DepthEnable = TRUE;
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    dd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(GetDevice()->CreateDepthStencilState(&dd, &m_depthState)))
    {
        Shutdown();
        return false;
    }
    return true;
}

void PlayerAfterimage::Shutdown()
{
    Clear();
    m_pixelShader.reset();
    if (m_blend) { m_blend->Release(); m_blend = nullptr; }
    if (m_depthState) { m_depthState->Release(); m_depthState = nullptr; }
}

void PlayerAfterimage::Clear()
{
    m_ghosts.clear();
    m_carryDistance = 0.0f;
}

void PlayerAfterimage::Update(float dt)
{
    dt = (std::max)(0.0f, dt);
    for (auto& ghost : m_ghosts) ghost.age += dt;
    while (!m_ghosts.empty() && m_ghosts.front().age >= LIFE)
        m_ghosts.pop_front();
}

void PlayerAfterimage::RecordSegment(
    const DirectX::XMFLOAT3& from,
    const DirectX::XMFLOAT3& to,
    const DirectX::XMFLOAT3& rotation)
{
    const float dx = to.x - from.x;
    const float dy = to.y - from.y;
    const float dz = to.z - from.z;
    const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len < 0.0001f) return;

    float travelled = SPACING - m_carryDistance;
    while (travelled <= len)
    {
        const float t = travelled / len;
        Ghost ghost;
        ghost.pos = { from.x + dx * t, from.y + dy * t, from.z + dz * t };
        ghost.rotation = rotation;
        ghost.age = 0.0f;
        m_ghosts.push_back(ghost);
        if (m_ghosts.size() > MAX_GHOSTS) m_ghosts.pop_front();
        travelled += SPACING;
    }
    // Keep spacing continuous across updates, including when the next segment is short.
    m_carryDistance = std::fmod(m_carryDistance + len, SPACING);
}

void PlayerAfterimage::Draw(
    Model* model, Camera* camera, const DirectX::XMFLOAT3& scale)
{
    if (!model || !camera || !m_pixelShader || m_ghosts.empty()) return;

    ID3D11DeviceContext* ctx = GetContext();
    ID3D11BlendState* oldBlend = nullptr;
    ID3D11DepthStencilState* oldDepth = nullptr;
    FLOAT oldFactor[4] = {};
    UINT oldMask = 0;
    UINT oldStencilRef = 0;
    ctx->OMGetBlendState(&oldBlend, oldFactor, &oldMask);
    ctx->OMGetDepthStencilState(&oldDepth, &oldStencilRef);

    ctx->OMSetBlendState(m_blend, nullptr, 0xffffffffu);
    ctx->OMSetDepthStencilState(m_depthState, 0);

    model->SetVertexShader(ShaderList::GetVS(ShaderList::VS_ANIME));
    model->SetPixelShader(m_pixelShader.get());
    ShaderList::SetView(camera->GetViewMatrix());
    ShaderList::SetProjection(camera->GetProjectionMatrix());
    if (model->UsesGlobalBones()) model->SetGlobalBones();

    for (const Ghost& ghost : m_ghosts)
    {
        const float ratio = (std::max)(0.0f, 1.0f - ghost.age / LIFE);
        DirectX::XMFLOAT4 tint(0.5f, 0.95f, 1.3f, 0.40f * ratio);
        m_pixelShader->WriteBuffer(0, &tint);

        const auto s = DirectX::XMMatrixScaling(scale.x, scale.y, scale.z);
        const auto rx = DirectX::XMMatrixRotationX(ghost.rotation.x);
        const auto ry = DirectX::XMMatrixRotationY(ghost.rotation.y);
        const auto rz = DirectX::XMMatrixRotationZ(ghost.rotation.z);
        const auto t = DirectX::XMMatrixTranslation(ghost.pos.x, ghost.pos.y, ghost.pos.z);
        DirectX::XMFLOAT4X4 world;
        DirectX::XMStoreFloat4x4(&world, DirectX::XMMatrixTranspose(s * rx * ry * rz * t));
        ShaderList::SetWorld(world);
        model->Draw();
    }

    ctx->OMSetBlendState(oldBlend, oldFactor, oldMask);
    ctx->OMSetDepthStencilState(oldDepth, oldStencilRef);
    if (oldBlend) oldBlend->Release();
    if (oldDepth) oldDepth->Release();
}


void PlayerAfterimage::DrawPreview(
    Model* model, Camera* camera,
    const DirectX::XMFLOAT3& scale,
    const DirectX::XMFLOAT3& pos,
    const DirectX::XMFLOAT3& rotation)
{
    if (!model || !camera || !m_pixelShader || !m_blend || !m_depthState)
        return;

    ID3D11DeviceContext* ctx = GetContext();
    if (!ctx) return;

    ID3D11BlendState* oldBlend = nullptr;
    ID3D11DepthStencilState* oldDepth = nullptr;
    FLOAT oldFactor[4] = {};
    UINT oldMask = 0;
    UINT oldStencilRef = 0;
    ctx->OMGetBlendState(&oldBlend, oldFactor, &oldMask);
    ctx->OMGetDepthStencilState(&oldDepth, &oldStencilRef);

    ctx->OMSetBlendState(m_blend, nullptr, 0xffffffffu);
    ctx->OMSetDepthStencilState(m_depthState, 0);

    model->SetVertexShader(ShaderList::GetVS(ShaderList::VS_ANIME));
    model->SetPixelShader(m_pixelShader.get());
    ShaderList::SetView(camera->GetViewMatrix());
    ShaderList::SetProjection(camera->GetProjectionMatrix());
    if (model->UsesGlobalBones()) model->SetGlobalBones();

    DirectX::XMFLOAT4 tint(0.52f, 0.94f, 1.0f, 0.25f);
    m_pixelShader->WriteBuffer(0, &tint);

    const auto s = DirectX::XMMatrixScaling(scale.x, scale.y, scale.z);
    const auto rx = DirectX::XMMatrixRotationX(rotation.x);
    const auto ry = DirectX::XMMatrixRotationY(rotation.y);
    const auto rz = DirectX::XMMatrixRotationZ(rotation.z);
    const auto t = DirectX::XMMatrixTranslation(pos.x, pos.y, pos.z);
    DirectX::XMFLOAT4X4 world;
    DirectX::XMStoreFloat4x4(&world,
        DirectX::XMMatrixTranspose(s * rx * ry * rz * t));
    ShaderList::SetWorld(world);
    model->Draw();

    ctx->OMSetBlendState(oldBlend, oldFactor, oldMask);
    ctx->OMSetDepthStencilState(oldDepth, oldStencilRef);
    if (oldBlend) oldBlend->Release();
    if (oldDepth) oldDepth->Release();

    // Leave the model configured for its regular PBR draw path.
    model->SetPixelShader(ShaderList::GetPS(ShaderList::PS_PBR));
}
