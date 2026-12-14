#include "ComboUI.h"
#include "Font/FontSystem.h"
#include "Rect2DRenderer.h"
#include <algorithm>
#include <string>
#include "Defines.h"
void ComboUI::Init(FontSystem& fontsystem)
{
    m_comboText.reset(new TextObject(fontsystem));
    m_rankText.reset(new TextObject(fontsystem));

	m_comboCount = 0;
	m_rank = Rank::NORMAL;
	m_popTimer = 0.0f;
    m_rankPopTimer = 0.0f;
    m_timeRatio = 0.0f;
    m_comboText->SetText("0");
    m_comboText->SetScale(0.2f);

    m_rankText->SetText("Normal");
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

void ComboUI::Draw(ID3D11DeviceContext* context, Rect2DRenderer& renderer)
{
    if (!context || !m_comboText || !m_rankText)
        return;

    // コンボ0なら非表示
    
    float alpha = 1.0f;
    if (m_comboCount > 0) {
        const float remainingTime = m_timeRatio * COMBO_DURATION;

        alpha = (std::max)(0.0f, (std::min)(1.0f, remainingTime));
    }
    D3D11_VIEWPORT viewport = {};
    UINT count = 1;

    context->RSGetViewports(&count, &viewport);

    if (count == 0 ||
        viewport.Width <= 0.0f ||
        viewport.Height <= 0.0f)
        return;

    // ランク別カラー
    float r = 0.30f;
    float g = 0.80f;
    float b = 1.00f;

    switch (m_rank)
    {
    case Rank::NORMAL:
        r = 0.30f; g = 0.80f; b = 1.00f;
        break;

    case Rank::RUSH:
        r = 0.30f; g = 1.00f; b = 0.70f;
        break;

    case Rank::FRENZY:
        r = 1.00f; g = 0.55f; b = 0.20f;
        break;

    case Rank::BERSERK:
        r = 1.00f; g = 0.80f; b = 0.30f;
        break;
    }

    // ビューポートの右側に固定
    const float right =
        viewport.TopLeftX + viewport.Width;

    const float centerY =
        viewport.TopLeftY + viewport.Height * 0.5f;

    const float panelX = right - 210.0f;

    // 数字のポップ演出
    const float pop = m_popTimer / POP_DURATION;

    const float numberScale =
        0.2f * (1.0f + 0.30f * pop * pop);

    m_comboText->SetScale(numberScale);
    m_comboText->SetPosition(
        SCREEN_WIDTH/2 - 100.0f,
        centerY - 35.0f);

    m_comboText->SetColor(r, g, b, alpha);

    // ランクアップ時の拡大
    const float rankPop =
        m_rankPopTimer / 0.3f;

    const float rankScale =
        0.18f * (1.0f + 0.25f * rankPop);

    m_rankText->SetScale(rankScale);
    m_rankText->SetPosition(
        SCREEN_WIDTH/2-100.0f,
        centerY - 75.0f);

    m_rankText->SetColor(r, g, b, alpha);

    // =====================================
    // コンボ継続時間メーター
    // =====================================

    const float meterWidth = 210.0f;
    const float meterHeight = 9.0f;

    // 右中央のコンボ表示の下
    const float meterX = right - meterWidth;
    const float meterY = centerY + 48.0f;

    // メーター背景
    renderer.Draw(
        context,
        meterX,
        meterY,
        meterWidth,
        meterHeight,
        0.12f, 0.18f, 0.23f, 0.85f
    );

    // 残り時間の割合で幅を決める
    const float fillWidth = m_comboCount>0?
        meterWidth * m_timeRatio:0.0f;

    if (fillWidth > 0.0f)
    {
        renderer.Draw(
            context,
            meterX,
            meterY,
            fillWidth,
            meterHeight,
            r, g, b, 1.0f
        );
    }

   

    // 文字はゲージの後に描画
    m_comboText->Draw();
    if (m_comboCount > 0)
    {
        m_rankText->Draw();
    }
}