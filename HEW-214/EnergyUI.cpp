#include "EnergyUI.h"
#include "CombatHUDLayout.h"
#include "Energy.h"
#include "Rect2DRenderer.h"
#include "Sprite.h"
#include "DirectXMath.h"
#include <algorithm>
#include <cmath>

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

bool EnergyUI::Initialize(const Energy& energy,FontSystem* font)
{
    if (FAILED(m_lampOn.Create("Assets/UI/energy_lamp_on.png"))) return false;
    if (FAILED(m_lampOff.Create("Assets/UI/energy_lamp_off.png"))) return false;
    m_capacity = energy.GetLampCapacity();
    m_lit = energy.GetLitLampCount();
    m_isOverheated = energy.IsOverheated();
    m_blink = energy.GetOverheatBlink();
    m_ratio = energy.GetEnergyRatio();
    m_blinkLabel.reset(font ? new TextObject(*font) : nullptr);
    if (m_blinkLabel) m_blinkLabel->SetText("BLINK");
    m_consumeFlash.assign(m_capacity, 0.0f);
    m_recoveryFlash.assign(m_capacity, 0.0f);
    m_spendSerial.resize(m_capacity);m_gainSerial.resize(m_capacity);
    for(int i=0;i<m_capacity;++i){m_spendSerial[i]=energy.GetSpendSerial(i);m_gainSerial[i]=energy.GetGainSerial(i);}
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
        m_consumeFlash.assign(capacity,0.0f);m_recoveryFlash.assign(capacity,0.0f);
        m_spendSerial.resize(capacity);m_gainSerial.resize(capacity);
        for(int i=0;i<capacity;++i){m_spendSerial[i]=energy.GetSpendSerial(i);m_gainSerial[i]=energy.GetGainSerial(i);}
    }
    const int newLit=energy.GetLitLampCount();
    for(int i=0;i<capacity;++i)
    {
        if(m_consumeFlash[i]>0)m_consumeFlash[i]=(std::max)(0.0f,m_consumeFlash[i]-deltaTime);
        else m_recoveryFlash[i]=(std::max)(0.0f,m_recoveryFlash[i]-deltaTime);
        if(m_spendSerial[i]!=energy.GetSpendSerial(i)){m_consumeFlash[i]=FLASH_TIME;m_recoveryFlash[i]=0;}
        if(m_gainSerial[i]!=energy.GetGainSerial(i)&&i<newLit&&!energy.IsOverheated())m_recoveryFlash[i]=RECOVERY_TIME;
        m_spendSerial[i]=energy.GetSpendSerial(i);m_gainSerial[i]=energy.GetGainSerial(i);
    }
    m_lit = newLit;
    m_isOverheated = energy.IsOverheated();
    m_blink = energy.GetOverheatBlink();
    m_ratio = energy.GetEnergyRatio();

}

void EnergyUI::Draw(ID3D11DeviceContext* context, Rect2DRenderer& renderer)
{
    (void)renderer;
    if (!context || m_capacity <= 0) return;
    D3D11_VIEWPORT vp = {};
    UINT count = 1;
    context->RSGetViewports(&count, &vp);
    if (!count || vp.Width <= 0.0f || vp.Height <= 0.0f) return;

    const auto hud=CombatHUD::Get(vp);
    const float unit=hud.u;
    const float pitch=(std::min)(35.0f*unit,hud.lampAreaW/m_capacity);
    const float diameter=pitch*0.94f;
    const float centerY=hud.lampY;
    const float firstX=hud.lampCenter-pitch*(m_capacity-1)*0.5f;

    for (int i = 0; i < m_capacity; ++i)
    {
        const float cx = firstX + pitch * i;
        DrawLampSprite(&m_lampOff, cx, centerY, diameter, vp, { 1, 1, 1, 1 });
        if (i < m_lit && !m_isOverheated && m_recoveryFlash[i] <= 0.0f && m_consumeFlash[i] <= 0.0f)
            DrawLampSprite(&m_lampOn, cx, centerY, diameter, vp, { 1, 1, 1, 1 });
        if (m_isOverheated)
            DrawLampSprite(&m_lampOn, cx, centerY, diameter, vp,
                { 1.0f, 0.25f, 0.17f, 0.15f + 0.85f * m_blink });
        if (m_consumeFlash[i] > 0.0f)
        {
            const float t = m_consumeFlash[i] / FLASH_TIME;
            DrawLampSprite(&m_lampOn, cx, centerY, diameter * (0.7f + 1.0f * t), vp,
                { 1, 1, 1, t });
        }
        if (m_recoveryFlash[i] > 0.0f && m_consumeFlash[i] <= 0.0f && !m_isOverheated)
        {
            const float t = 1.0f - m_recoveryFlash[i] / RECOVERY_TIME;
            const float flash=(std::max)(0.0f,1.0f-std::abs(t-0.78f)/0.22f);
            DrawLampSprite(&m_lampOn, cx, centerY, diameter * (1.0f+0.85f*(1.0f-t)), vp,
                { 0.4f, 0.85f, 1.0f, 0.22f*(1.0f-t) });
            DrawLampSprite(&m_lampOn, cx, centerY, diameter * (0.30f+0.70f*t+0.35f*flash), vp,
                { 1, 1, 1, 0.55f+0.45f*t });
        }
    }
    // The label is always visible; no extra overheat warning/gauge.
    if(m_blinkLabel)
    {
        const float scale=0.15f*unit;
        const float x=CombatHUD::TextX(hud.blinkLabelX,vp);
        const float y=CombatHUD::TextY(hud.blinkLabelY,scale,vp);
        m_blinkLabel->SetScale(scale);
        m_blinkLabel->SetPosition(x+unit,y+unit);
        m_blinkLabel->SetColor(0.015f,0.025f,0.04f,0.9f);
        m_blinkLabel->Draw();
        m_blinkLabel->SetPosition(x,y);
        if(m_isOverheated) m_blinkLabel->SetColor(1.0f,0.35f,0.25f,0.95f);
        else m_blinkLabel->SetColor(0.72f,0.88f,1.0f,0.95f);
        m_blinkLabel->Draw();
    }
}

float EnergyUI::GetDisplayerRatio() const { return m_ratio; }
bool EnergyUI::IsOverheated() const { return m_isOverheated; }
