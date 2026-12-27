
#include "LifeCoreUI.h"
#include "CombatHUDLayout.h"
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
    if (FAILED(m_electricTexture.Create("Assets/UI/life_core_electric.png")))
        return false;

    // 通常アルファブレンド
    D3D11_BLEND_DESC blend = {};
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend =D3D11_BLEND_SRC_ALPHA;
    blend.RenderTarget[0].DestBlend =D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp =D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha =D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha =D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOpAlpha =D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask =D3D11_COLOR_WRITE_ENABLE_ALL;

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

    if (hp < m_currentHP) m_shardTimer=0.85f;
    if (hp > m_currentHP) m_healTimer=0.65f;
    m_currentHP = hp;
    m_shardTimer=(std::max)(0.0f,m_shardTimer-deltaTime);
    m_healTimer=(std::max)(0.0f,m_healTimer-deltaTime);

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
    float alpha,float r,float g,float b)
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
        r, g, b, alpha
        });

    Sprite::SetTexture(texture);
    Sprite::Draw();
}

void LifeCoreUI::Draw(ID3D11DeviceContext* context,Rect2DRenderer& renderer)
{
    if (!context )return;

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

    // Compact resource group: life core sits to the left of the gauges.
    const auto hud=CombatHUD::Get(viewport);
    const float coreSize=hud.coreSize;
    const float x=hud.coreX;
    const float y=hud.coreY;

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
        &m_coreTextures[(std::max)(0,m_currentHP - 1)];
    if (m_currentHP <= 0)
    {
        core = &m_coreTextures[m_currentHP];
    }
    DrawTexture(core, x-viewport.TopLeftX, y-viewport.TopLeftY, size, alpha);

    // HP1：不規則な電流を重ねる
    if (m_currentHP == 1 &&
        m_electricFlashTimer > 0.0f)
    {
        DrawTexture(
            &m_electricTexture,
            x-viewport.TopLeftX, y-viewport.TopLeftY,
            coreSize,
            0.9f);
    }

    if(m_healTimer>0)
    {
        float t=m_healTimer/0.65f;
        DrawTexture(&m_electricTexture,x-viewport.TopLeftX,y-viewport.TopLeftY,coreSize*(1.0f+0.35f*t),t,0.2f,1.0f,0.35f);
    }
    if(m_shardTimer>0)
    {
        Rect2DRenderer::Triangle shards[12]={};
        float time=0.85f-m_shardTimer;
        const float shardScale=coreSize/158.0f;
        for(int i=0;i<12;++i)
        {
            float a=i*2.39996f;
            float cx=x+(std::cos(a)*32.0f+std::cos(a)*150.0f*time)*shardScale;
            float cy=y+(std::sin(a)*28.0f-110.0f*time+410.0f*time*time)*shardScale;
            float angle=a+time*(i%2?7.0f:-8.0f);
            float sz=(6.0f+i%4*3.0f)*shardScale;
            for(int j=0;j<3;++j)
            {
                float k=angle+j*2.094395f;
                shards[i].x[j]=cx+std::cos(k)*sz;
                shards[i].y[j]=cy+std::sin(k)*sz*(j==1?1.7f:1.0f);
            }
            shards[i].r=0.55f;shards[i].g=0.9f;shards[i].b=1.0f;shards[i].a=m_shardTimer/0.85f;
        }
        renderer.DrawTriangles(context,shards,12);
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
