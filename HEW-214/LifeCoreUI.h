#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include <random>

#include "Texture.h"
#include "Rect2DRenderer.h"

class LifeCoreUI
{
public:
    bool Initialize(ID3D11Device* device);
    void Finalize();
    void Update(int hp, float deltaTime);
    void Draw(ID3D11DeviceContext* context,Rect2DRenderer& renderer);

    // 被弾SEを一度だけ再生するための通知
    bool ConsumeDamageEvent();

private:
    void DrawTexture(
        Texture* texture,
        float x, float y,
        float size,
        float alpha, float r=1.0f, float g=1.0f, float b=1.0f);

private:
    static constexpr int MAX_HP = 3;

    // [0] HP1 / [1] HP2 / [2] HP3
    Texture m_coreTextures[MAX_HP];
    Texture m_electricTexture;

    int m_currentHP = MAX_HP;
    bool m_firstUpdate = true;
    bool m_damageEvent = false;

    // 被弾演出
    float m_damageTimer = 0.0f;
    float m_shardTimer=0.0f,m_healTimer=0.0f;

    // HP1の演出
    float m_pulseTimer = 0.0f;
    float m_electricWait = 0.3f;
    float m_electricFlashTimer = 0.0f;

    std::mt19937 m_random{ 12345 };

    // UI用描画ステート
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blend;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depth;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_raster;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;
};