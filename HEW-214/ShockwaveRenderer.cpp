
#include "ShockwaveRenderer.h"
#include <algorithm>
#include <DirectXTex/TextureLoad.h>
using namespace DirectX;

namespace
{
    struct WaveVertex
    {
        XMFLOAT3 pos;
        XMFLOAT2 uv;
    };

    struct WaveParams
    {

            DirectX::XMFLOAT4 color;
            DirectX::XMFLOAT4 settings;
    };
    const char* WaveVS = R"(
        cbuffer Matrix : register(b0)
        {
            float4x4 world;
            float4x4 view;
            float4x4 proj;
        };

        struct VS_IN
        {
            float3 pos : POSITION0;
            float2 uv : TEXCOORD0;
        };

        struct VS_OUT
        {
            float4 pos : SV_POSITION;
            float2 uv : TEXCOORD0;
        };

        VS_OUT main(VS_IN input)
        {
            VS_OUT output;

            float4 p = float4(input.pos, 1.0f);

            p = mul(p, world);
            p = mul(p, view);
            p = mul(p, proj);

            output.pos = p;
            output.uv = input.uv;

            return output;
        }
    )";

    const char* WavePS = R"(
        Texture2D ringTex : register(t0);
        Texture2D noiseTex : register(t1);
        Texture2D glowTex : register(t2);

        SamplerState clampSampler : register(s0);
        SamplerState wrapSampler : register(s1);

        cbuffer WaveBuffer : register(b0)
        {
            float4 waveColor;
            float4 settings;
        };

        struct PS_IN
        {
            float4 pos : SV_POSITION;
            float2 uv : TEXCOORD0;
        };

        float4 main(PS_IN input) : SV_TARGET0
        {
            float progress = saturate(settings.x);
            float time = settings.y;
            float distortion = settings.z;
            float mode = settings.w;

            float fade = 1.0f - progress;

            // 床の発光
            if (mode > 0.5f)
            {
                float4 glow = glowTex.Sample(
                    clampSampler, input.uv
                );

                float alpha = glow.a * fade * 0.55f;

                return float4(
                    waveColor.rgb * 1.5f,
                    alpha
                );
            }

            // ノイズを時間で動かす
            float2 noiseUV = input.uv * 2.0f;
            noiseUV += float2(time * 0.8f, time * 0.5f);

            float2 noise = noiseTex.Sample(
                wrapSampler, noiseUV
            ).rg;

            float2 uv = input.uv +
                (noise - 0.5f) * distortion;

            // 雷リングPNG
            float4 ring = ringTex.Sample(
                clampSampler, saturate(uv)
            );

            // 電撃の明滅
            float flicker =
                0.8f + 0.2f * sin(time * 60.0f);

            float alpha =
                ring.a * fade * flicker;

            // HDRに対応した発光色
            float3 color =
                ring.rgb * waveColor.rgb *
                3.0f * flicker;

            return float4(color, alpha);
        }
    )";

    bool LoadWaveTexture(const wchar_t* file, ID3D11ShaderResourceView** srv)
    {
        DirectX::TexMetadata metadata;
        DirectX::ScratchImage image;

        HRESULT hr = DirectX::LoadFromWICFile(file, DirectX::WIC_FLAGS_NONE, &metadata, image);

        if (FAILED(hr))return false;

        hr = DirectX::CreateShaderResourceView(GetDevice(), image.GetImages(), image.GetImageCount(), metadata, srv);
        return SUCCEEDED(hr);
    }
}

ShockwaveRenderer::ShockwaveRenderer()
{
}

ShockwaveRenderer::~ShockwaveRenderer()
{
    Uninit();
}

bool ShockwaveRenderer::Init()
{
    m_pVS = new VertexShader();
    m_pPS = new PixelShader();

    if (FAILED(m_pVS->Compile(WaveVS)) ||
        FAILED(m_pPS->Compile(WavePS)))
    {
        Uninit();
        return false;
    }

    const WaveVertex vertices[6] =
    {
        {{-1, 0, -1}, {0, 0}},
        {{ 1, 0, -1}, {1, 0}},
        {{-1, 0,  1}, {0, 1}},

        {{-1, 0,  1}, {0, 1}},
        {{ 1, 0, -1}, {1, 0}},
        {{ 1, 0,  1}, {1, 1}}
    };

    D3D11_BUFFER_DESC vbDesc = {};
    vbDesc.ByteWidth = sizeof(vertices);
    vbDesc.Usage = D3D11_USAGE_IMMUTABLE;
    vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

    D3D11_SUBRESOURCE_DATA vbData = {};
    vbData.pSysMem = vertices;

    HRESULT hr = GetDevice()->CreateBuffer(
        &vbDesc, &vbData, &m_pVertexBuffer);

    if (FAILED(hr))
    {
        Uninit();
        return false;
    }


    D3D11_BLEND_DESC blendDesc = {};
    auto& rt = blendDesc.RenderTarget[0];

    rt.BlendEnable = TRUE;
    rt.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    rt.DestBlend = D3D11_BLEND_ONE;
    rt.BlendOp = D3D11_BLEND_OP_ADD;

    rt.SrcBlendAlpha = D3D11_BLEND_ONE;
    rt.DestBlendAlpha = D3D11_BLEND_ONE;
    rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask =
        D3D11_COLOR_WRITE_ENABLE_ALL;

    hr = GetDevice()->CreateBlendState(
        &blendDesc, &m_pBlendState);

    if (FAILED(hr))
    {
        Uninit();
        return false;
    }

    
    D3D11_DEPTH_STENCIL_DESC depthDesc = {};
    depthDesc.DepthEnable = TRUE;
    depthDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    depthDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;

    hr = GetDevice()->CreateDepthStencilState(
        &depthDesc, &m_pDepthState);

    if (FAILED(hr))
    {
        Uninit();
        return false;
    }


    D3D11_RASTERIZER_DESC rasterDesc = {};
    rasterDesc.FillMode = D3D11_FILL_SOLID;
    rasterDesc.CullMode = D3D11_CULL_NONE;
    rasterDesc.DepthClipEnable = TRUE;

    hr = GetDevice()->CreateRasterizerState(
        &rasterDesc, &m_pRasterState);

    if (FAILED(hr))
    {
        Uninit();
        return false;
    }

    if (!LoadWaveTexture(L"Assets/Texture/shockwave_ring.png", &m_pRingSRV) ||
        !LoadWaveTexture(L"Assets/Texture/shockwave_noise.png", &m_pNoiseSRV) ||
        !LoadWaveTexture(L"Assets/Texture/shockwave_glow.png", &m_pGlowSRV))
    {
        Uninit();
        return false;
    }
    D3D11_SAMPLER_DESC desc = {};
    desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    desc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    desc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;

    desc.MaxLOD = D3D11_FLOAT32_MAX;

    hr = GetDevice()->CreateSamplerState(&desc, &m_pClampSampler);
    if (FAILED(hr))return false;
    desc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
    desc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
    desc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;

    hr = GetDevice()->CreateSamplerState(&desc, &m_pWrapSampler);
    if (FAILED(hr))return false;
    return true;
}

void ShockwaveRenderer::Uninit()
{
    SAFE_RELEASE(m_pRasterState);
    SAFE_RELEASE(m_pDepthState);
    SAFE_RELEASE(m_pBlendState);
    SAFE_RELEASE(m_pVertexBuffer);

    SAFE_DELETE(m_pVS);
    SAFE_DELETE(m_pPS);
    SAFE_RELEASE(m_pRingSRV);
    SAFE_RELEASE(m_pNoiseSRV);
    SAFE_RELEASE(m_pGlowSRV);
    SAFE_RELEASE(m_pClampSampler);
    SAFE_RELEASE(m_pWrapSampler);

}


void ShockwaveRenderer::Draw(
    const XMFLOAT3& pos,
    float maxRadius,
    float progress,
    float elapsedSeconds,
    const XMFLOAT4X4& view,
    const XMFLOAT4X4& projection,
    bool floorGlow)
{
    if (!m_pVS || !m_pPS || !m_pVertexBuffer ||
        !m_pRingSRV || !m_pNoiseSRV || !m_pGlowSRV ||
        !m_pClampSampler || !m_pWrapSampler)
        return;

    auto* context = GetContext();

    progress = (std::max)(
        0.0f, (std::min)(progress, 1.0f)
        );

    // 元の描画ステートを保存
    ID3D11BlendState* oldBlend = nullptr;
    ID3D11DepthStencilState* oldDepth = nullptr;
    ID3D11RasterizerState* oldRaster = nullptr;

    FLOAT oldBlendFactor[4] = {};
    UINT oldSampleMask = 0;
    UINT oldStencilRef = 0;

    context->OMGetBlendState(
        &oldBlend, oldBlendFactor, &oldSampleMask
    );

    context->OMGetDepthStencilState(
        &oldDepth, &oldStencilRef
    );

    context->RSGetState(&oldRaster);

    // 描画ステート設定
    const FLOAT blendFactor[4] = {};

    context->OMSetBlendState(
        m_pBlendState, blendFactor, 0xffffffff
    );

    context->OMSetDepthStencilState(
        m_pDepthState, 0
    );

    context->RSSetState(m_pRasterState);

    // シェーダー設定
    m_pVS->Bind();
    m_pPS->Bind();

    // PNGテクスチャ
    ID3D11ShaderResourceView* textures[3] =
    {
        m_pRingSRV,
        m_pNoiseSRV,
        m_pGlowSRV
    };

    context->PSSetShaderResources(
        0, 3, textures
    );

    // サンプラー
    ID3D11SamplerState* samplers[2] =
    {
        m_pClampSampler,
        m_pWrapSampler
    };

    context->PSSetSamplers(
        0, 2, samplers
    );

    // 頂点バッファ
    UINT stride = sizeof(WaveVertex);
    UINT offset = 0;

    context->IASetVertexBuffers(
        0, 1,
        &m_pVertexBuffer,
        &stride,
        &offset
    );

    context->IASetPrimitiveTopology(
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
    );

    // PNGを使ってリング全体を拡大
    float scale = maxRadius *
        (0.08f + progress * 0.92f);

    // 発光部分は少し広くする
    if (floorGlow)
        scale = maxRadius * 1.2f;

    // 床の高さ
    // 現在のフィールドに合わせて調整
    const float groundY = 0.5f;

    XMMATRIX world =
        XMMatrixScaling(scale, 1.0f, scale) *
        XMMatrixTranslation(
            pos.x,
            groundY + (floorGlow ? 0.02f : 0.04f),
            pos.z
        );

    XMFLOAT4X4 matrices[3];

    XMStoreFloat4x4(
        &matrices[0],
        XMMatrixTranspose(world)
    );

    matrices[1] = view;
    matrices[2] = projection;

    m_pVS->WriteBuffer(0, matrices);

    WaveParams params = {};

    params.color = XMFLOAT4(
        0.35f, 0.85f, 1.0f, 1.0f
    );

    params.settings = XMFLOAT4(
        progress,
        elapsedSeconds,
        0.025f,
        floorGlow ? 1.0f : 0.0f
    );

    m_pPS->WriteBuffer(0, &params);

    // 1回描画
    context->Draw(6, 0);

    // SRVのバインドを解除
    ID3D11ShaderResourceView* nullSRV[3] =
    {
        nullptr, nullptr, nullptr
    };

    context->PSSetShaderResources(
        0, 3, nullSRV
    );

    // 元の描画ステートへ戻す
    context->OMSetBlendState(
        oldBlend, oldBlendFactor, oldSampleMask
    );

    context->OMSetDepthStencilState(
        oldDepth, oldStencilRef
    );

    context->RSSetState(oldRaster);

    SAFE_RELEASE(oldBlend);
    SAFE_RELEASE(oldDepth);
    SAFE_RELEASE(oldRaster);
}

