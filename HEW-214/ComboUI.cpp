#include "ComboUI.h"
#include "Font/FontSystem.h"
#include "Rect2DRenderer.h"
#include <algorithm>
#include <cmath>
#include <string>
#include "Defines.h"
void ComboUI::Init(FontSystem& fontsystem)
{
    m_comboText.reset(new TextObject(fontsystem));
    m_rankText.reset(new TextObject(fontsystem));
    m_labelText.reset(new TextObject(fontsystem));
    m_labelText->SetText("COMBO");

	m_comboCount = 0;
	m_rank = Rank::NORMAL;
	m_popTimer = 0.0f;
    m_rankPopTimer = 0.0f;
    m_timeRatio = 0.0f;
    m_comboText->SetText("0");
    m_comboText->SetScale(0.2f);

    m_rankText->SetText("NORMAL");
    m_rankText->SetScale(0.18f);
}
ComboUI::Rank ComboUI::CalculateRank(int comboCount)const
{
    if (comboCount >= 20)
        return Rank::BERSERK;

    if (comboCount >= 10)
        return Rank::FRENZY;

    if (comboCount >= 5)
        return Rank::RUSH;

    return Rank::NORMAL;
}

const char* ComboUI::GetRankName() const
{
    switch (m_rank)
    {
    case Rank::NORMAL:
        return "NORMAL";

    case Rank::RUSH:
        return "RUSH";

    case Rank::FRENZY:
        return "FRENZY";

    case Rank::BERSERK:
        return "BERSERK";
    }

    return "NORMAL";
}

void ComboUI::Update(int comboCount, float timeRatio,float deltaTime)
{
    if (!m_comboText || !m_rankText || !m_labelText) return;
    comboCount = (std::max)(0, comboCount);
    deltaTime = (std::max)(0.0f, deltaTime);

    m_timeRatio = (std::max)(0.0f, (std::min)(1.0f, timeRatio));
    if (comboCount != m_comboCount)
    {
        const Rank previousRank = m_rank;
        if (comboCount > m_comboCount)
        {
            //コンボが増えたときに拡大
            m_popTimer = POP_DURATION;
        }
        else
        {
            //コンボが減少・リセットされた場合
            m_popTimer = 0.0f;
        }
        m_comboCount = comboCount;
        m_rank = CalculateRank(comboCount);

        // ランクアップ演出
        if (static_cast<int>(m_rank) > static_cast<int>(previousRank))
        {
            m_rankPopTimer = 0.3f;
        }
        else if (m_rank != previousRank)
        {
            m_rankPopTimer = 0.0f;
        }

        m_comboText->SetText(std::to_string(m_comboCount));

        m_rankText->SetText(GetRankName());
    }
    m_popTimer = (std::max)(0.0f, m_popTimer - deltaTime);
    m_rankPopTimer = (std::max)(0.0f, m_rankPopTimer - deltaTime);

}


namespace
{
    void DrawCenteredText(TextObject& text, float x, float centerY, float scale,
                          float r, float g, float b, float alpha, float u)
    {
        text.SetScale(scale);
        const float y = centerY - 72.0f * scale;
        text.SetPosition(x + 2*u,y + 3*u);
        text.SetColor(0.015f,0.025f,0.035f,0.85f*alpha);
        text.Draw();
        text.SetPosition(x,y);
        text.SetColor(r,g,b,alpha);
        text.Draw();
    }
}

void ComboUI::Draw(ID3D11DeviceContext* context, Rect2DRenderer& renderer)
{
    if (!context || !m_comboText || !m_rankText || !m_labelText ||
        m_comboCount <= 0) return;

    D3D11_VIEWPORT vp = {};
    UINT count = 1;
    context->RSGetViewports(&count, &vp);
    if (!count || vp.Width <= 0.0f || vp.Height <= 0.0f) return;

    const float u = vp.Height / 1080.0f;
    // Large numeral, independent of rank. No opaque panel.
    const float margin = (std::min)(178*u, vp.Width*0.25f);
    const float xOffset = vp.Width*0.5f - margin;
    const float centerX = vp.TopLeftX + vp.Width - margin;
    const float numberY = vp.Height * 0.285f;

    float r = 0.35f, g = 0.86f, b = 1.0f;
    switch (m_rank)
    {
    case Rank::RUSH:    r=0.30f; g=1.00f; b=0.70f; break;
    case Rank::FRENZY:  r=1.00f; g=0.55f; b=0.20f; break;
    case Rank::BERSERK: r=1.00f; g=0.82f; b=0.28f; break;
    default: break;
    }

    const float alpha = (std::min)(1.0f, m_timeRatio * COMBO_DURATION);
    const float p = m_popTimer / POP_DURATION;
    const float pop = std::round(p*p*12.0f)/12.0f;
    const float rankPop = std::round(m_rankPopTimer/0.3f*8.0f)/8.0f;
    const float baseScale = 0.88f + 0.025f*static_cast<int>(m_rank);
    // Keep multi-digit combos inside the right-side safe area.
    const float digits = static_cast<float>(std::to_string(m_comboCount).size());
    const float maxScale = (margin*1.70f)/(80.0f*digits);
    const float scale = (std::min)(maxScale,baseScale*(1.0f+0.28f*pop)*u);
    const float barW = (std::min)(204*u,margin*1.55f);
    const float barY = vp.TopLeftY + numberY + 97*u;

    // Thin chain timer under the number; original combo decay unchanged.
    renderer.Draw(context,centerX-barW*0.5f,barY,barW,5*u,
        0.025f,0.06f,0.08f,0.92f*alpha);
    if (m_timeRatio > 0.0f)
        renderer.Draw(context,centerX-barW*0.5f,barY,barW*m_timeRatio,5*u,
            r,g,b,alpha);

    DrawCenteredText(*m_rankText,xOffset,numberY-77*u,
        (0.20f+0.045f*rankPop)*u,r,g,b,alpha,u);
    // Nearly white body, colored by rank; flash white on hit.
    const float tint = 0.35f*(1.0f-pop);
    DrawCenteredText(*m_comboText,xOffset,numberY,scale,
        1.0f-(1.0f-r)*tint,1.0f-(1.0f-g)*tint,
        1.0f-(1.0f-b)*tint,alpha,u);
    DrawCenteredText(*m_labelText,xOffset,numberY+72*u,
        0.24f*u,r,g,b,alpha,u);
}
