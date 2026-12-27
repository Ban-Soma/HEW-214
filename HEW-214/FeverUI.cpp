#include "FeverUI.h"
#include "CombatHUDLayout.h"
#include "Fever.h"
#include "Rect2DRenderer.h"
#include <cmath>
#include <algorithm>
void FeverUI::Init(FontSystem& font)
{
    m_label.reset(new TextObject(font));m_label->SetText("FEVER");
}
void FeverUI::Update(const Fever& fever,float dt)
{
    m_ratio=(std::max)(0.0f,(std::min)(1.0f,fever.GetFeverRatio()));
    m_isActive=fever.IsActive();m_canActive=fever.CanActivate();
    m_phase+=dt;
    if(m_label)m_label->SetText(m_isActive?"FEVER ACTIVE":m_canActive?"FEVER READY   F / Y":"FEVER");
}
void FeverUI::Draw(ID3D11DeviceContext* context, Rect2DRenderer& renderer)
{
    if(!context)return;
    D3D11_VIEWPORT vp={};UINT n=1;context->RSGetViewports(&n,&vp);
    if(!n || vp.Width<=0 || vp.Height<=0)return;
    const auto hud=CombatHUD::Get(vp);
    const float u=hud.u,w=hud.contentW,h=hud.feverBarH;
    const float x=hud.contentX,y=hud.feverBarY;
    float pulse=0.65f+0.35f*std::sin(m_phase*8.0f);
    float r=m_isActive||m_canActive?1.0f:0.18f;
    float g=m_isActive?0.42f:m_canActive?0.85f:0.65f;
    float b=m_isActive||m_canActive?0.16f:1.0f;
    // Thin metallic rail and a luminous charge bar.
    if(m_canActive)renderer.Draw(context,x-4*u,y-4*u,w+8*u,h+8*u,r,g,b,0.18f*pulse);
    renderer.Draw(context,x-1.5f*u,y-1.5f*u,w+3*u,h+3*u,r,g,b,m_canActive?pulse:0.50f);
    renderer.Draw(context,x,y,w,h,0.025f,0.06f,0.09f,0.95f);
    if(m_ratio>0)renderer.Draw(context,x,y,w*m_ratio,h,r,g,b,1);
    // A narrow highlight gives the filled part a luminous upper edge.
    if(m_ratio>0)renderer.Draw(context,x,y,w*m_ratio,1.5f*u,1.0f,1.0f,1.0f,0.28f);
    if(m_label)
    {
        const float scale=(m_canActive?0.15f:0.14f)*u;
        const float tx=CombatHUD::TextX(hud,vp);
        const float ty=CombatHUD::TextY(hud.feverLabelY,scale,vp);
        m_label->SetScale(scale);
        m_label->SetPosition(tx+u,ty+u);
        m_label->SetColor(0.015f,0.025f,0.04f,0.9f);m_label->Draw();
        m_label->SetPosition(tx,ty);
        m_label->SetColor(r,g,b,m_canActive?pulse:0.95f);m_label->Draw();
    }
}
