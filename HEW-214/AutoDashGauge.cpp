#include "AutoDashGauge.h"
#include "Player.h"
#include "Camera.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <wrl/client.h>

#pragma comment(lib, "d3dcompiler.lib")

using Microsoft::WRL::ComPtr;

namespace
{
    constexpr int RING_SEGMENTS = 64;
    constexpr float INNER_RADIUS = 0.35f;
    constexpr float OUTER_RADIUS = 1.0f;
    constexpr float RING_THICKNESS = 0.035f;
    constexpr float GROUND_OFFSET = 0.035f;    // Prevent ground z-fighting

    const char* kRingShader = R"HLSL(
        cbuffer RingParams : register(b0)
        {
            row_major float4x4 worldViewProjection;
            float4 ringColor;
            float radius;
            float thickness;
            float segments;
            float padding;
        };

        struct VSOutput
        {
            float4 position : SV_POSITION;
        };

        VSOutput VSMain(uint vertexID : SV_VertexID)
        {
            VSOutput o;
            uint segment = vertexID / 6;
            uint corner = vertexID % 6;

            // Two triangles connecting inner/outer radii between angle 0 and 1.
            uint atEnd = (corner == 1 || corner == 2 || corner == 4) ? 1 : 0;
            uint onOuter = (corner == 2 || corner == 4 || corner == 5) ? 1 : 0;

            float angle = (float(segment + atEnd) / segments) * 6.28318530718f;
            float ringRadius = radius + (onOuter != 0 ? thickness * 0.5f : -thickness * 0.5f);
            float3 local = float3(cos(angle) * ringRadius, 0.0f, sin(angle) * ringRadius);
            o.position = mul(float4(local, 1.0f), worldViewProjection);
            return o;
        }

        float4 PSMain(VSOutput input) : SV_TARGET
        {
            return ringColor;
        }
    )HLSL";

    bool CompileShader(const char* entry, const char* target, ComPtr<ID3DBlob>& result)
    {
        ComPtr<ID3DBlob> errors;
        HRESULT hr = D3DCompile(
            kRingShader, std::strlen(kRingShader), nullptr,
            nullptr, nullptr, entry, target,
            D3DCOMPILE_ENABLE_STRICTNESS, 0,
            result.GetAddressOf(), errors.GetAddressOf());
        if (errors)
            OutputDebugStringA(static_cast<const char*>(errors->GetBufferPointer()));
        return SUCCEEDED(hr);
    }
}

bool AutoDashGauge::Initialize(ID3D11Device* device)
{
    Finalize();
    if (!device) return false;

    ComPtr<ID3DBlob> vsBlob, psBlob;
    if (!CompileShader("VSMain", "vs_5_0", vsBlob) ||
        !CompileShader("PSMain", "ps_5_0", psBlob)) return false;

    if (FAILED(device->CreateVertexShader(vsBlob->GetBufferPointer(),
        vsBlob->GetBufferSize(), nullptr, &m_vertexShader))) goto fail;
    if (FAILED(device->CreatePixelShader(psBlob->GetBufferPointer(),
        psBlob->GetBufferSize(), nullptr, &m_pixelShader))) goto fail;

    {
        D3D11_BUFFER_DESC cb = {};
        cb.ByteWidth = sizeof(RingParams); // Multiple of 16 bytes
        cb.Usage = D3D11_USAGE_DEFAULT;
        cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (FAILED(device->CreateBuffer(&cb, nullptr, &m_constantBuffer))) goto fail;
    }
    {
        D3D11_BLEND_DESC blend = {};
        auto& rt = blend.RenderTarget[0];
        rt.BlendEnable = TRUE;
        rt.SrcBlend = D3D11_BLEND_SRC_ALPHA;
        rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        rt.BlendOp = D3D11_BLEND_OP_ADD;
        rt.SrcBlendAlpha = D3D11_BLEND_ONE;
        rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        if (FAILED(device->CreateBlendState(&blend, &m_alphaBlend))) goto fail;
    }
    {
        D3D11_DEPTH_STENCIL_DESC ds = {};
        ds.DepthEnable = TRUE;
        ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        ds.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
        
        if (FAILED(device->CreateDepthStencilState(&ds, &m_readOnlyDepth))) goto fail;
    }
    {
        D3D11_RASTERIZER_DESC rs = {};
        rs.FillMode = D3D11_FILL_SOLID;
        rs.CullMode = D3D11_CULL_NONE;
        rs.DepthClipEnable = TRUE;
        if (FAILED(device->CreateRasterizerState(&rs, &m_noCull))) goto fail;
    }
    return true;

fail:
    Finalize();
    return false;
}

void AutoDashGauge::DrawRing(ID3D11DeviceContext* context,
    const DirectX::XMMATRIX& viewProjection,
    float x, float y, float z,
    float radius, float thickness,
    float r, float g, float b, float alpha)
{
    using namespace DirectX;
    RingParams params = {};
    // row_major HLSL matrix: direct storage, no transpose.
    const XMMATRIX wvp = XMMatrixTranslation(x, y, z) * viewProjection;
    XMStoreFloat4x4(&params.worldViewProjection, wvp);
    params.color = XMFLOAT4(r, g, b, alpha);
    params.radius = radius;
    params.thickness = thickness;
    params.segments = float(RING_SEGMENTS);

    context->UpdateSubresource(m_constantBuffer, 0, nullptr, &params, 0, 0);
    context->Draw(RING_SEGMENTS * 6, 0);
}

void AutoDashGauge::Draw(ID3D11DeviceContext* context, Player& player, Camera& camera)
{
    if (!context || !m_vertexShader || !m_pixelShader) return;
    if (player.IsDashing() || player.IsOverHeated()) return;

    const float ratio = (std::max)(0.0f,(std::min)(1.0f, player.GetAutoDashRatio()));
    

    const auto pos = player.GetPos();
    const auto scale = player.GetScale();
    float groundY = pos.y +0.1f;
    

    using namespace DirectX;
    const XMFLOAT4X4 viewMatrix = camera.GetViewMatrix(false);
    const XMFLOAT4X4 projectionMatrix = camera.GetProjectionMatrix(false);
    const XMMATRIX view = XMLoadFloat4x4(&viewMatrix);
    const XMMATRIX projection = XMLoadFloat4x4(&projectionMatrix);
    const XMMATRIX viewProjection = view * projection;

    // Save state modified by this pass.
    ComPtr<ID3D11VertexShader> oldVS;
    ComPtr<ID3D11PixelShader> oldPS;
    ComPtr<ID3D11GeometryShader> oldGS;
    ComPtr<ID3D11Buffer> oldVSCB;
    ComPtr<ID3D11Buffer> oldPSCB;
    ComPtr<ID3D11InputLayout> oldLayout;
    ComPtr<ID3D11BlendState> oldBlend;
    ComPtr<ID3D11DepthStencilState> oldDepth;
    ComPtr<ID3D11RasterizerState> oldRaster;
    D3D11_PRIMITIVE_TOPOLOGY oldTopology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    float oldBlendFactor[4] = {};
    UINT oldSampleMask = 0, oldStencilRef = 0;

    context->VSGetShader(oldVS.GetAddressOf(), nullptr, nullptr);
    context->PSGetShader(oldPS.GetAddressOf(), nullptr, nullptr);
    context->GSGetShader(oldGS.GetAddressOf(), nullptr, nullptr);
    context->VSGetConstantBuffers(
        0, 1, oldVSCB.GetAddressOf()
    );

    context->PSGetConstantBuffers(
        0, 1, oldPSCB.GetAddressOf()
    );
    context->IAGetInputLayout(oldLayout.GetAddressOf());
    context->IAGetPrimitiveTopology(&oldTopology);
    context->OMGetBlendState(oldBlend.GetAddressOf(), oldBlendFactor, &oldSampleMask);
    context->OMGetDepthStencilState(oldDepth.GetAddressOf(), &oldStencilRef);
    context->RSGetState(oldRaster.GetAddressOf());

    context->IASetInputLayout(nullptr);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(m_vertexShader, nullptr, 0);
    context->PSSetShader(m_pixelShader, nullptr, 0);
    context->GSSetShader(nullptr, nullptr, 0);
    // Vertex Shader
    context->VSSetConstantBuffers(
        0, 1, &m_constantBuffer
    );

    // Pixel Shader
    context->PSSetConstantBuffers(
        0, 1, &m_constantBuffer
    );
    context->OMSetBlendState(m_alphaBlend, nullptr, 0xffffffff);
    context->OMSetDepthStencilState(m_readOnlyDepth, 0);
    context->RSSetState(m_noCull);

    // Inner ring remains fixed. Outer ring approaches it as the ratio goes to zero.
    DrawRing(context, viewProjection, pos.x, groundY + 0.002f, pos.z,
        INNER_RADIUS, RING_THICKNESS, 0.70f, 0.88f, 0.95f, 0.85f);

    const float outerRadius = INNER_RADIUS + (OUTER_RADIUS - INNER_RADIUS) * ratio;
    const bool warning = ratio <= 0.25f;
    DrawRing(context, viewProjection, pos.x, groundY + 0.006f, pos.z,
        outerRadius, RING_THICKNESS * 1.25f,
        warning ? 1.0f : 0.08f,
        warning ? 0.20f : 0.82f,
        warning ? 0.18f : 1.0f,
        0.95f);

    // Restore state for other HUD rendering.
    context->IASetInputLayout(oldLayout.Get());
    context->IASetPrimitiveTopology(oldTopology);
    context->VSSetShader(oldVS.Get(), nullptr, 0);
    context->PSSetShader(oldPS.Get(), nullptr, 0);
    context->GSSetShader(oldGS.Get(), nullptr, 0);
    ID3D11Buffer* oldVSCBuffer = oldVSCB.Get();
    ID3D11Buffer* oldPSBuffer = oldPSCB.Get();

    context->VSSetConstantBuffers(
        0, 1, &oldVSCBuffer
    );

    context->PSSetConstantBuffers(
        0, 1, &oldPSBuffer
    );
    context->OMSetBlendState(oldBlend.Get(), oldBlendFactor, oldSampleMask);
    context->OMSetDepthStencilState(oldDepth.Get(), oldStencilRef);
    context->RSSetState(oldRaster.Get());
}

void AutoDashGauge::Finalize()
{
    if (m_noCull) { m_noCull->Release(); m_noCull = nullptr; }
    if (m_readOnlyDepth) { m_readOnlyDepth->Release(); m_readOnlyDepth = nullptr; }
    if (m_alphaBlend) { m_alphaBlend->Release(); m_alphaBlend = nullptr; }
    if (m_constantBuffer) { m_constantBuffer->Release(); m_constantBuffer = nullptr; }
    if (m_pixelShader) { m_pixelShader->Release(); m_pixelShader = nullptr; }
    if (m_vertexShader) { m_vertexShader->Release(); m_vertexShader = nullptr; }
}
