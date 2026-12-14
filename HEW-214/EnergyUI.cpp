#include "EnergyUI.h"
#include "Energy.h"
#include "Rect2DRenderer.h"
#include "Sprite.h"
#include "DirectXMath.h"
#include <algorithm>

namespace
{
    void DrawLampSprite(Texture* texture, float cx, float cy, float diameter,
        const D3D11_VIEWPORT& viewport, const DirectX::XMFLOAT4& tint)
    {
        using namespace DirectX;
        const float ndcX = ((cx - viewport.TopLeftX) / viewport.Width) * 2.0f - 1.0f;
        const float ndcY = 1.0f - ((cy - viewport.TopLeftY) / viewport.Height) * 2.0f;
        XMFLOAT4X4 world, identity;
        XMStoreFloat4x4(&world, XMMatrixTranspose(XMMatrixTranslation(ndcX, ndcY, 0.0f)));
        XMStoreFloat4x4(&identity, XMMatrixIdentity());
        Sprite::SetWorld(world);
        Sprite::SetView(identity);
        Sprite::SetProjection(identity);
        Sprite::SetOffset({ 0.0f, 0.0f });
        Sprite::SetSize({ diameter / viewport.Width * 2.0f, diameter / viewport.Height * 2.0f });
        Sprite::SetUVPos({ 0.0f, 0.0f });
        Sprite::SetUVScale({ 1.0f, 1.0f });
        Sprite::SetColor(tint);
        Sprite::SetTexture(texture);
        Sprite::SetVertexShader(nullptr);
        Sprite::SetPixelShader(nullptr);
        Sprite::Draw();
    }
}

bool EnergyUI::Initialize(const Energy& energy)
{
    if (FAILED(m_lampOn.Create("Assets/UI/energy_lamp_on.png"))) return false;
    if (FAILED(m_lampOff.Create("Assets/UI/energy_lamp_off.png"))) return false;
    m_capacity = energy.GetLampCapacity();
    m_lit = energy.GetLitLampCount();
    m_isOverheated = energy.IsOverheated();
    m_blink = energy.GetOverheatBlink();
    m_ratio = energy.GetEnergyRatio();
    m_consumeFlash.assign(m_capacity, 0.0f);
    m_recoveryFlash.assign(m_capacity, 0.0f);
    return true;
}

void EnergyUI::Update(const Energy& energy, float deltaTime)
{
    deltaTime = (std::max)(0.0f, deltaTime);
    const int capacity = energy.GetLampCapacity();
    if (capacity != m_capacity)
    {
        m_capacity = capacity;
        m_lit = energy.GetLitLampCount();
        m_consumeFlash.assign(capacity, 0.0f);
        m_recoveryFlash.assign(capacity, 0.0f);
    }
    const int newLit = energy.GetLitLampCount();
    if (newLit < m_lit)
        for (int i = newLit; i < m_lit; ++i) m_consumeFlash[i] = FLASH_TIME;
    if (newLit > m_lit && !energy.IsOverheated())
        for (int i = m_lit; i < newLit; ++i) m_recoveryFlash[i] = FLASH_TIME;
    m_lit = newLit;
    m_isOverheated = energy.IsOverheated();
    m_blink = energy.GetOverheatBlink();
    m_ratio = energy.GetEnergyRatio();
    for (float& v : m_consumeFlash) v = (std::max)(0.0f, v - deltaTime);
    for (float& v : m_recoveryFlash) v = (std::max)(0.0f, v - deltaTime);
}

void EnergyUI::Draw(ID3D11DeviceContext* context, Rect2DRenderer& renderer)
{
    (void)renderer;
    if (!context || m_capacity <= 0) return;
    D3D11_VIEWPORT vp = {};
    UINT count = 1;
    context->RSGetViewports(&count, &vp);
    if (!count || vp.Width <= 0.0f || vp.Height <= 0.0f) return;

    // ライフコアの右側。個数が多くても画面からはみ出さないようにサイズ調整
    const float available = (std::max)(90.0f, vp.Width - 140.0f);
    const float pitch = (std::min)(42.0f, available / m_capacity);
    const float diameter = pitch * 0.94f;
    const float centerY = vp.TopLeftY + vp.Height - 82.0f;
    // Center all lamp centers as one group within the current viewport.
    const float firstX = vp.TopLeftX + vp.Width * 0.5f
        - pitch * (m_capacity - 1) * 0.5f;

    for (int i = 0; i < m_capacity; ++i)
    {
        const float cx = firstX + pitch * i;
        DrawLampSprite(&m_lampOff, cx, centerY, diameter, vp, { 1, 1, 1, 1 });
        if (i < m_lit && !m_isOverheated)
            DrawLampSprite(&m_lampOn, cx, centerY, diameter, vp, { 1, 1, 1, 1 });
        if (m_isOverheated)
            DrawLampSprite(&m_lampOn, cx, centerY, diameter, vp,
                { 1.0f, 0.25f, 0.17f, 0.15f + 0.85f * m_blink });
        if (m_consumeFlash[i] > 0.0f)
        {
            const float t = m_consumeFlash[i] / FLASH_TIME;
            DrawLampSprite(&m_lampOn, cx, centerY, diameter * (1.0f + 0.28f * t), vp,
                { 1, 1, 1, t });
        }
        if (m_recoveryFlash[i] > 0.0f && !m_isOverheated)
        {
            const float t = m_recoveryFlash[i] / FLASH_TIME;
            DrawLampSprite(&m_lampOn, cx, centerY, diameter * (1.0f + 0.23f * t), vp,
                { 1, 1, 1, t });
        }
    }
}

float EnergyUI::GetDisplayerRatio() const { return m_ratio; }
bool EnergyUI::IsOverheated() const { return m_isOverheated; }
