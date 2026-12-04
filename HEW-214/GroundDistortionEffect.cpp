#include "GroundDistortionEffect.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#pragma comment(lib, "d3dcompiler.lib")
using namespace DirectX;

namespace
{
    template<typename T> void Release(T*& p) { if (p) { p->Release(); p = nullptr; } }
    struct Vertex { XMFLOAT3 pos; XMFLOAT2 uv; };
    const char* kVS = R"(
        cbuffer Constants : register(b0) {
            float4x4 world;
            float4x4 view;
            float4x4 projection;
            float4 params;
        };
        struct VS_IN { float3 pos : POSITION; float2 uv : TEXCOORD0; };
        struct VS_OUT { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };
        VS_OUT main(VS_IN i) {
            VS_OUT o;
            float4 p = mul(float4(i.pos, 1), world);
            p = mul(p, view);
            o.pos = mul(p, projection);
            o.uv = i.uv;
            return o;
        }
    )";
    const char* kPS = R"(
        cbuffer Constants : register(b0) {
            float4x4 world;
            float4x4 view;
            float4x4 projection;
            float4 params;
        };
        Texture2D sceneCopy : register(t0);
        SamplerState clampSampler : register(s0);
        struct PS_IN { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };
        float4 main(PS_IN i) : SV_TARGET {
            // The quad expands in world space, but the wave is a narrow ring on its UVs.
            float2 p = i.uv * 2.0 - 1.0;
            float r = length(p);
            float t = saturate(params.x);
            float wave = exp(-pow((r - 0.83) / 0.09, 2.0));
            float uneven = 0.78 + 0.22 * sin(atan2(p.y,p.x)*17.0 + t*24.0);
            float mask = wave * uneven * (1.0 - t);
            clip(mask - 0.012);
            // Screenspace radial refraction. Max about 5 pixels at full strength.
            float2 dir = p / max(r, 0.001);
            float2 pixel = float2(params.z, params.w);
            float2 uv = i.pos.xy * pixel;
            float2 shift = dir * pixel * (180.0 * params.y * mask);
            return sceneCopy.Sample(clampSampler, saturate(uv + shift));
        }
    )";
    bool Compile(const char* source, const char* profile, ID3DBlob** blob)
    {
        ID3DBlob* errors = nullptr;
        const HRESULT hr = D3DCompile(source, std::strlen(source), nullptr, nullptr,
            nullptr, "main", profile, D3DCOMPILE_ENABLE_STRICTNESS, 0, blob, &errors);
        if (errors) { OutputDebugStringA((const char*)errors->GetBufferPointer()); errors->Release(); }
        return SUCCEEDED(hr);
    }
}

bool GroundDistortionEffect::Initialize(UINT width, UINT height)
{
    Shutdown();
    if (width == 0 || height == 0) return false;
    m_width = width; m_height = height;
    auto* device = GetDevice();
    D3D11_TEXTURE2D_DESC tex = {};
    tex.Width = width; tex.Height = height; tex.MipLevels = 1; tex.ArraySize = 1;
    tex.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    tex.SampleDesc.Count = 1; tex.Usage = D3D11_USAGE_DEFAULT;
    tex.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(device->CreateTexture2D(&tex, nullptr, &m_copyTexture))) goto failure;
    if (FAILED(device->CreateShaderResourceView(m_copyTexture, nullptr, &m_copySRV))) goto failure;

    {
        ID3DBlob* blob = nullptr;
        if (!Compile(kVS, "vs_5_0", &blob)) goto failure;
        HRESULT hr = device->CreateVertexShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &m_vs);
        const D3D11_INPUT_ELEMENT_DESC layout[] = {
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0}
        };
        if (SUCCEEDED(hr)) hr = device->CreateInputLayout(layout, 2, blob->GetBufferPointer(), blob->GetBufferSize(), &m_layout);
        Release(blob);
        if (FAILED(hr)) goto failure;
        if (!Compile(kPS, "ps_5_0", &blob)) goto failure;
        hr = device->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &m_ps);
        Release(blob);
        if (FAILED(hr)) goto failure;
    }
    {
        const Vertex verts[6] = {
            {{-1,0,-1},{0,0}}, {{1,0,-1},{1,0}}, {{-1,0,1},{0,1}},
            {{-1,0,1},{0,1}}, {{1,0,-1},{1,0}}, {{1,0,1},{1,1}}
        };
        D3D11_BUFFER_DESC desc = {};
        desc.ByteWidth = sizeof(verts); desc.Usage = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA data = {}; data.pSysMem = verts;
        if (FAILED(device->CreateBuffer(&desc, &data, &m_vb))) goto failure;
        desc = {}; desc.ByteWidth = sizeof(Constants); desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (FAILED(device->CreateBuffer(&desc, nullptr, &m_cb))) goto failure;
    }
    {
        D3D11_SAMPLER_DESC desc = {};
        desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        desc.AddressU = desc.AddressV = desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        desc.MaxLOD = D3D11_FLOAT32_MAX;
        if (FAILED(device->CreateSamplerState(&desc, &m_sampler))) goto failure;
        D3D11_BLEND_DESC blend = {};
        blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        if (FAILED(device->CreateBlendState(&blend, &m_opaque))) goto failure;
        D3D11_DEPTH_STENCIL_DESC depth = {};
        depth.DepthEnable = TRUE;
        depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        depth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
        depth.StencilEnable = FALSE;
        if (FAILED(device->CreateDepthStencilState(&depth, &m_readDepth))) goto failure;
        D3D11_RASTERIZER_DESC raster = {};
        raster.FillMode = D3D11_FILL_SOLID; raster.CullMode = D3D11_CULL_NONE;
        raster.DepthClipEnable = TRUE;
        if (FAILED(device->CreateRasterizerState(&raster, &m_raster))) goto failure;
    }
    return true;
failure:
    Shutdown();
    return false;
}

void GroundDistortionEffect::Shutdown()
{
    if (m_active) End();
    Release(m_copySRV); Release(m_copyTexture);
    Release(m_vs); Release(m_ps); Release(m_layout); Release(m_vb); Release(m_cb);
    Release(m_sampler); Release(m_opaque); Release(m_readDepth); Release(m_raster);
    m_width = m_height = 0;
}

bool GroundDistortionEffect::Begin(ID3D11Texture2D* hdrScene,
    ID3D11RenderTargetView* hdrRTV, ID3D11DepthStencilView* depth,
    const XMFLOAT4X4& view, const XMFLOAT4X4& projection)
{
    if (m_active || !hdrScene || !hdrRTV || !depth || !m_copyTexture) return false;
    D3D11_TEXTURE2D_DESC src = {};
    hdrScene->GetDesc(&src);
    if (src.Width != m_width || src.Height != m_height ||
        src.Format != DXGI_FORMAT_R16G16B16A16_FLOAT || src.SampleDesc.Count != 1)
        return false;
    auto* ctx = GetContext();
    m_view = view; m_projection = projection;

    // Readback snapshot is NOT CPU readback: GPU copy only.
    // Unbind the HDR target before CopyResource, since it will be used as an SRV.
    ctx->OMSetRenderTargets(0, nullptr, nullptr);
    ctx->CopyResource(m_copyTexture, hdrScene);
    ctx->OMSetRenderTargets(1, &hdrRTV, depth);

    ctx->OMGetBlendState(&m_oldBlend, m_oldFactor, &m_oldMask);
    ctx->OMGetDepthStencilState(&m_oldDepth, &m_oldStencil);
    ctx->RSGetState(&m_oldRaster);
    ctx->IAGetVertexBuffers(0, 1, &m_oldVB, &m_oldStride, &m_oldOffset);
    ctx->IAGetInputLayout(&m_oldLayout);
    ctx->IAGetPrimitiveTopology(&m_oldTopology);
    ctx->VSGetShader(&m_oldVS, nullptr, nullptr);
    ctx->PSGetShader(&m_oldPS, nullptr, nullptr);
    ctx->VSGetConstantBuffers(0, 1, &m_oldVSCB);
    ctx->PSGetConstantBuffers(0, 1, &m_oldPSCB);
    ctx->PSGetShaderResources(0, 1, &m_oldSRV);
    ctx->PSGetSamplers(0, 1, &m_oldSampler);

    const FLOAT blend[4] = {};
    ctx->OMSetBlendState(m_opaque, blend, 0xffffffff);
    ctx->OMSetDepthStencilState(m_readDepth, 0);
    ctx->RSSetState(m_raster);
    UINT stride = sizeof(Vertex), offset = 0;
    ctx->IASetVertexBuffers(0, 1, &m_vb, &stride, &offset);
    ctx->IASetInputLayout(m_layout);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(m_vs, nullptr, 0);
    ctx->PSSetShader(m_ps, nullptr, 0);
    ctx->VSSetConstantBuffers(0, 1, &m_cb);
    ctx->PSSetConstantBuffers(0, 1, &m_cb);
    ctx->PSSetShaderResources(0, 1, &m_copySRV);
    ctx->PSSetSamplers(0, 1, &m_sampler);
    m_active = true;
    return true;
}

void GroundDistortionEffect::DrawWave(const XMFLOAT3& center,
    float maxRadius, float progress, float groundY, float strength)
{
    if (!m_active || maxRadius <= 0.0f) return;
    const float t = (std::max)(0.0f, (std::min)(progress, 1.0f));
    // Mesh grows from very small to max radius, ring is at 83% of mesh radius.
    const float scale = maxRadius * (0.08f + 0.92f * t) / 0.83f;
    XMMATRIX world = XMMatrixScaling(scale, 1.0f, scale) *
        XMMatrixTranslation(center.x, groundY + 0.035f, center.z);
    Constants data = {};
    XMStoreFloat4x4(&data.world, XMMatrixTranspose(world));
    data.view = m_view;
    data.projection = m_projection;
    data.params = XMFLOAT4(t, strength, 1.0f / m_width, 1.0f / m_height);
    auto* ctx = GetContext();
    ctx->UpdateSubresource(m_cb, 0, nullptr, &data, 0, 0);
    ctx->Draw(6, 0);
}

void GroundDistortionEffect::End()
{
    if (!m_active) return;
    auto* ctx = GetContext();
    ID3D11ShaderResourceView* nullSRV = nullptr;
    ctx->PSSetShaderResources(0, 1, &nullSRV);
    ctx->OMSetBlendState(m_oldBlend, m_oldFactor, m_oldMask);
    ctx->OMSetDepthStencilState(m_oldDepth, m_oldStencil);
    ctx->RSSetState(m_oldRaster);
    ctx->IASetVertexBuffers(0, 1, &m_oldVB, &m_oldStride, &m_oldOffset);
    ctx->IASetInputLayout(m_oldLayout);
    ctx->IASetPrimitiveTopology(m_oldTopology);
    ctx->VSSetShader(m_oldVS, nullptr, 0);
    ctx->PSSetShader(m_oldPS, nullptr, 0);
    ctx->VSSetConstantBuffers(0, 1, &m_oldVSCB);
    ctx->PSSetConstantBuffers(0, 1, &m_oldPSCB);
    ctx->PSSetShaderResources(0, 1, &m_oldSRV);
    ctx->PSSetSamplers(0, 1, &m_oldSampler);
    Release(m_oldBlend); Release(m_oldDepth); Release(m_oldRaster);
    Release(m_oldVB); Release(m_oldLayout); Release(m_oldVS); Release(m_oldPS);
    Release(m_oldVSCB); Release(m_oldPSCB); Release(m_oldSRV); Release(m_oldSampler);
    m_active = false;
}
