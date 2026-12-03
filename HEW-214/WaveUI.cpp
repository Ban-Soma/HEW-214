
#include "WaveUI.h"
#include "WaveManager.h"
#include "Defines.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Profiler.h"
bool WaveUI::Initialize(
    ID3D11Device* device,
    ID3D11DeviceContext* context,
    const std::string& fontPath)
{
    Finalize();

    // フォント初期化
    if (!m_fontSystem.Initialize(
        device,
        context,
        fontPath,
        48))
    {
        return false;
    }

    // TextObject生成
    m_waveText =
        std::make_unique<TextObject>(m_fontSystem);

    m_timeText =
        std::make_unique<TextObject>(m_fontSystem);

    m_killText =
        std::make_unique<TextObject>(m_fontSystem);

    // 1920x1080を基準にした仮の位置
    // ※中央揃えではなく左端座標
    m_waveText->SetPosition(SCREEN_WIDTH / 2 - 60, 20.0f);
    m_timeText->SetPosition(SCREEN_WIDTH / 2 - 60, 55.0f);
    m_killText->SetPosition(SCREEN_WIDTH / 2 - 60, 120.0f);

    // Wave番号
    m_waveText->SetScale(0.5f);
    m_waveText->SetColor(
        0.7f, 0.8f, 0.9f, 1.0f
    );

    // 残り時間
    m_timeText->SetScale(2.0f);
    m_timeText->SetColor(
        1.0f, 1.0f, 1.0f, 1.0f
    );

    // 撃破数
    m_killText->SetScale(0.5f);
    m_killText->SetColor(
        0.2f, 0.8f, 1.0f, 1.0f
    );

    m_waveText->SetText("WAVE 01 / 03");
    m_timeText->SetText("01:00");
    m_killText->SetText("0 / 50 KILLS");

    return true;
}

void WaveUI::Update(const WaveManager& waveManager)
{
    if (!m_waveText ||
        !m_timeText ||
        !m_killText)
        return;

    char buffer[64];

    // ==================================
    // 1. Wave番号
    // ==================================
    sprintf_s(buffer,"WAVE %02d / 03",waveManager.GetWaveNumber());

    m_waveText->SetText(buffer);

    // ==================================
    // 2. 残り時間
    // ==================================
    const float remaining = (std::max)(0.0f,waveManager.GetRemainingTime());

    const int totalSeconds =
        static_cast<int>(std::ceil(remaining));

    const int minutes = totalSeconds / 60;
    const int seconds = totalSeconds % 60;

    sprintf_s(
        buffer,
        "%02d:%02d",
        minutes,
        seconds
    );

    m_timeText->SetText(buffer);

    // 残り10秒以下は赤色
    if (remaining <= 10.0f)
    {
        m_timeText->SetColor(
            1.0f, 0.2f, 0.2f, 1.0f
        );
    }
    else
    {
        m_timeText->SetColor(
            1.0f, 1.0f, 1.0f, 1.0f
        );
    }

    // ==================================
    // 3. 撃破進捗
    // ==================================
    sprintf_s(
        buffer,
        "%d / %d KILLS",
        waveManager.GetDeadEnemyCount(),
        waveManager.GetTargetEnemyCount()
    );

    m_killText->SetText(buffer);
}

void WaveUI::Draw()
{
    PROFILE_SCOPE("WaveUI::Draw");
    if (m_waveText)
        m_waveText->Draw();

    if (m_timeText)
        m_timeText->Draw();

    if (m_killText)
        m_killText->Draw();
}

void WaveUI::Finalize()
{
    
    m_waveText.reset();
    m_timeText.reset();
    m_killText.reset();

    m_fontSystem.Finalize();
}
