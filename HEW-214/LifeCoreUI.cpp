
#include "LifeCoreUI.h"
#include "Sprite.h"

#include <DirectXMath.h>
#include <algorithm>
#include <cmath>

using namespace DirectX;

bool LifeCoreUI::Initialize(ID3D11Device* device)
{
    if (!device)
        return false;

    const char* paths[MAX_HP] =
    {
        "Assets/UI/life_core_1.png",
        "Assets/UI/life_core_2.png",
        "Assets/UI/life_core_3.png"
    };

    // HPごとの画像
    for (int i = 0; i < MAX_HP; ++i)
    {
        if (FAILED(m_coreTextures[i].Create(paths[i])))
            return false;
    }

    // 電流用画像
    if (FAILED(m_electricTexture.Create(
        "Assets/UI/life_core_electric.png")))
        return false;

    // 通常アルファブレンド
    D3D11_BLEND_DESC blend = {};
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend =
        D3D11_BLEND_SRC_ALPHA;
    blend.RenderTarget[0].DestBlend =
        D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp =
        D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha =
        D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha =
        D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOpAlpha =
        D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask =
        D3D11_COLOR_WRITE_ENABLE_ALL;

    if (FAILED(device->CreateBlendState(
        &blend, m_blend.GetAddressOf())))
        return false;

    // UIは深度判定を無効にする
    D3D11_DEPTH_STENCIL_DESC depth = {};
    depth.DepthEnable = FALSE;
    depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;

    if (FAILED(device->CreateDepthStencilState(
        &depth, m_depth.GetAddressOf())))
        return false;

    // 四角形がカリングされないようにする
    D3D11_RASTERIZER_DESC raster = {};
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE;
    raster.DepthClipEnable = TRUE;

    if (FAILED(device->CreateRasterizerState(
        &raster, m_raster.GetAddressOf())))
        return false;

    // テクスチャのサンプリング設定
    D3D11_SAMPLER_DESC sampler = {};
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.MaxLOD = D3D11_FLOAT32_MAX;

    if (FAILED(device->CreateSamplerState(
        &sampler, m_sampler.GetAddressOf())))
        return false;

    return true;
}
void LifeCoreUI::Finalize()
{
    m_blend.Reset();
    m_depth.Reset();
    m_raster.Reset();
    m_sampler.Reset();
}
void LifeCoreUI::Update(int hp, float deltaTime)
{
    hp = (std::max)(0, (std::min)(MAX_HP, hp));
    deltaTime = (std::max)(0.0f, deltaTime);

    // 初回は演出を発生させずHPを同期
    if (m_firstUpdate)
    {
        m_currentHP = hp;
        m_firstUpdate = false;
    }

    // HPが減った場合だけ被弾演出開始
    if (hp < m_currentHP)
    {
        m_damageTimer = 0.3f;
        m_damageEvent = true;
    }

    m_currentHP = hp;

    if (m_damageTimer > 0.0f)
    {
        m_damageTimer =
            (std::max)(0.0f, m_damageTimer - deltaTime);
    }

    // HP1の演出
    if (m_currentHP == 1)
    {
        m_pulseTimer += deltaTime;

        // 電流が光っている時間を更新
        if (m_electricFlashTimer > 0.0f)
        {
            m_electricFlashTimer -= deltaTime;
            m_electricFlashTimer =
                (std::max)(0.0f, m_electricFlashTimer);
        }
        else
        {
            m_electricWait -= deltaTime;

            if (m_electricWait <= 0.0f)
            {
                // 0.09秒だけ電流を表示
                m_electricFlashTimer = 0.09f;

                // 次の電流までランダムに待機
                std::uniform_real_distribution<float>
                    dist(0.2f, 0.8f);

                m_electricWait = dist(m_random);
            }
        }
    }
    else
    {
        m_pulseTimer = 0.0f;
        m_electricWait = 0.3f;
        m_electricFlashTimer = 0.0f;
    }
}

bool LifeCoreUI::ConsumeDamageEvent()
{
    if (!m_damageEvent)
        return false;

    m_damageEvent = false;
    return true;
}

void LifeCoreUI::DrawTexture(
    Texture* texture,
    float x, float y,
    float size,
    float alpha)
{
    if (!texture)
        return;

    // Spriteの原点は中心
    XMMATRIX world = XMMatrixTranslation(x, y, 0.0f);

    XMFLOAT4X4 worldMat;
    XMStoreFloat4x4(
        &worldMat,
        XMMatrixTranspose(world));

    Sprite::SetWorld(worldMat);

    Sprite::SetOffset({ 0.0f, 0.0f });
    Sprite::SetSize({ size, size });

    Sprite::SetUVPos({ 0.0f, 0.0f });
    Sprite::SetUVScale({ 1.0f, 1.0f });

    Sprite::SetColor({
        1.0f, 1.0f, 1.0f, alpha
        });

    Sprite::SetTexture(texture);
    Sprite::Draw();
}

void LifeCoreUI::Draw(ID3D11DeviceContext* context)
{
    if (!context || m_currentHP <= 0)
        return;

    if (!m_blend || !m_depth ||
        !m_raster || !m_sampler)
        return;

    // 現在の描画領域を取得
    D3D11_VIEWPORT viewport = {};
    UINT count = 1;

    context->RSGetViewports(&count, &viewport);

    if (count == 0 ||
        viewport.Width <= 0.0f ||
        viewport.Height <= 0.0f)
        return;

    // 描画ステートを保存
    Microsoft::WRL::ComPtr<ID3D11BlendState> oldBlend;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> oldDepth;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> oldRaster;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> oldSampler;

    FLOAT oldBlendFactor[4] = {};
    UINT oldSampleMask = 0;
    UINT oldStencilRef = 0;

    context->OMGetBlendState(
        &oldBlend,
        oldBlendFactor,
        &oldSampleMask);

    context->OMGetDepthStencilState(
        &oldDepth,
        &oldStencilRef);

    context->RSGetState(&oldRaster);
    context->PSGetSamplers(0, 1, &oldSampler);

    // UI用ステートを設定
    FLOAT blendFactor[4] = {};

    context->OMSetBlendState(
        m_blend.Get(), blendFactor, 0xffffffff);

    context->OMSetDepthStencilState(
        m_depth.Get(), 0);

    context->RSSetState(m_raster.Get());

    ID3D11SamplerState* sampler = m_sampler.Get();
    context->PSSetSamplers(0, 1, &sampler);

    // 2D用投影行列
    XMMATRIX view = XMMatrixIdentity();

    XMMATRIX projection =
        XMMatrixOrthographicOffCenterLH(
            0.0f,
            viewport.Width,
            viewport.Height,
            0.0f,
            0.0f,
            1.0f);

    XMFLOAT4X4 viewMat;
    XMFLOAT4X4 projMat;

    XMStoreFloat4x4(
        &viewMat,
        XMMatrixTranspose(view));

    XMStoreFloat4x4(
        &projMat,
        XMMatrixTranspose(projection));

    Sprite::SetView(viewMat);
    Sprite::SetProjection(projMat);

    // 他のUIで使ったShader設定を引き継がない
    Sprite::SetVertexShader(nullptr);
    Sprite::SetPixelShader(nullptr);

    // 左下固定
    const float coreSize = 128.0f;
    const float margin = 30.0f;

    const float x =
        viewport.TopLeftX + margin + coreSize * 0.5f;

    const float y =
        viewport.TopLeftY + viewport.Height
        - margin - coreSize * 0.5f;

    float size = coreSize;
    float alpha = 1.0f;

    // HP1：コアが赤く脈動
    if (m_currentHP == 1)
    {
        float pulse = std::sin(
            m_pulseTimer * 6.2831853f);

        // 0.85～1.0の明滅
        alpha = 0.925f + 0.075f * pulse;

        // 大きさも少し変化
        size *= 1.0f + 0.025f * pulse;
    }

    // 被弾中：短く点滅
    if (m_damageTimer > 0.0f)
    {
        float flash = std::fabs(
            std::sin(m_damageTimer * 45.0f));

        alpha *= 0.65f + 0.35f * flash;
    }

    // HPに対応する画像を表示
    Texture* core =
        &m_coreTextures[m_currentHP - 1];

    DrawTexture(core, x, y, size, alpha);

    // HP1：不規則な電流を重ねる
    if (m_currentHP == 1 &&
        m_electricFlashTimer > 0.0f)
    {
        DrawTexture(
            &m_electricTexture,
            x, y,
            coreSize,
            0.9f);
    }

    // 描画ステートを戻す
    context->OMSetBlendState(
        oldBlend.Get(),
        oldBlendFactor,
        oldSampleMask);

    context->OMSetDepthStencilState(
        oldDepth.Get(), oldStencilRef);

    context->RSSetState(oldRaster.Get());

    ID3D11SamplerState* restoreSampler =
        oldSampler.Get();

    context->PSSetSamplers(
        0, 1, &restoreSampler);
}
