#include "WaveUI.h"
#include "WaveManager.h"
#include "DirectX.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
    constexpr float WARNING_SECONDS = 10.0f;
    constexpr float TIMER_SCALE = 0.48f;
    constexpr float WARNING_SCALE = 0.60f;
    constexpr float TIMER_PULSE = 0.28f;

    // TextObject's local Y is the top of the font line. For the 128px
    // DejaVu HUD font, uppercase/digit glyphs have their center near 72px.
    void CenterText(TextObject& text, float x, float centerY, float scale,
                    float r, float g, float b, float u)
    {
        text.SetScale(scale);
        const float y = centerY - 72.0f * scale;
        text.SetPosition(x + 1.5f*u, y + 2.0f*u);
        text.SetColor(0.015f, 0.025f, 0.035f, 0.88f);
        text.Draw();
        text.SetPosition(x, y);
        text.SetColor(r,g,b,1.0f);
        text.Draw();
    }
}

bool WaveUI::Initialize(ID3D11Device* device, ID3D11DeviceContext* context,
                        FontSystem& fontsystem)
{
    Finalize();
    if (!device || !context || !m_rect.Initialize(device)) return false;
    m_context = context;
    m_ratio = 0.0f;
    m_remaining = 60.0f;
    m_waveText.reset(new TextObject(fontsystem));
    m_timeText.reset(new TextObject(fontsystem));
    m_killText.reset(new TextObject(fontsystem));
    m_killText->SetText("0 / 50");
    m_waveText->SetText("WAVE 01 / 03");
    m_timeText->SetText("01:00");
    return true;
}

void WaveUI::Update(const WaveManager& wave)
{
    if (!m_waveText || !m_timeText || !m_killText) return;
    char b[64];
    sprintf_s(b, "WAVE %02d / 03", wave.GetWaveNumber());
    m_waveText->SetText(b);

    m_remaining = (std::max)(0.0f, wave.GetRemainingTime());
    const int seconds = static_cast<int>(std::ceil(m_remaining));
    sprintf_s(b, "%02d:%02d", seconds / 60, seconds % 60);
    m_timeText->SetText(b);

    const int target = wave.GetTargetEnemyCount();
    sprintf_s(b, "%d / %d", wave.GetDeadEnemyCount(), target);
    m_killText->SetText(b);
    m_ratio = target > 0 ? (std::min)(1.0f, (std::max)(0.0f,
        float(wave.GetDeadEnemyCount()) / target)) : 0.0f;
}

void WaveUI::Draw()
{
    if (!m_context || !m_waveText || !m_timeText || !m_killText) return;
    D3D11_VIEWPORT vp = {};
    UINT count = 1;
    m_context->RSGetViewports(&count, &vp);
    if (!count || vp.Width <= 0 || vp.Height <= 0) return;

    const float u = vp.Height / 1080.0f;
    const float center = vp.TopLeftX + vp.Width * 0.5f;
    const bool warning = m_remaining <= WARNING_SECONDS;
    // Pop once per countdown second, then smoothly settle. Quantize
    // animation to reduce unnecessary TextObject mesh rebuilds.
    float pulse = 0.0f;
    if (warning && m_remaining > 0.0f)
    {
        const float elapsed = std::ceil(m_remaining) - m_remaining;
        const float decay = (std::max)(0.0f, 1.0f - elapsed / 0.38f);
        pulse = std::round(decay * decay * 12.0f) / 12.0f;
    }
    const float timerScale =
        (warning ? WARNING_SCALE * (1.0f + TIMER_PULSE * pulse)
                 : TIMER_SCALE) * u;
    const float r = warning ? 1.0f : 0.30f;
    const float g = warning ? 0.25f : 0.85f;
    const float b = warning ? 0.20f : 1.0f;

    // Only a thin kill-progress gauge; leave the playing field uncovered.
    const float w = (std::min)(260.0f*u, vp.Width*0.65f);
    const float x = center - w*0.5f;
    const float y = vp.TopLeftY + 164.0f*u;
    m_rect.Draw(m_context,x,y,w,5*u,0.015f,0.04f,0.06f,0.9f);
    if (m_ratio > 0.0f)
        m_rect.Draw(m_context,x,y,w*m_ratio,5*u,r,g,b,1.0f);

    CenterText(*m_waveText,0.0f,25*u,0.22f*u,0.73f,0.88f,0.98f,u);
    CenterText(*m_timeText,0.0f,83*u,timerScale,1.0f,
        warning ? 0.24f + 0.28f*pulse : 1.0f,
        warning ? 0.22f + 0.20f*pulse : 1.0f,u);
    CenterText(*m_killText,0.0f,143*u,0.22f*u,0.73f,0.88f,0.98f,u);
}

void WaveUI::Finalize()
{
    m_waveText.reset();
    m_timeText.reset();
    m_killText.reset();
    m_rect.Finalize();
    m_context = nullptr;
}
