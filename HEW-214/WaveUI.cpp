
#include "WaveUI.h"
#include "WaveManager.h"
#include "Defines.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Profiler.h"

//namespace ... 名前のない空間で、その中に書いた関数、変数をそのcppだけで使えるにする
namespace {
    constexpr float kTimeBaseX = 0;
    constexpr float kTimeBaseY = 55.0f;
    constexpr float kTimeBaseScale = 0.2f;

    // フォントサイズ48で表示した「00:00」の、scale=1.0時の幅と高さ
    // 実際のフォントに合わせた値を設定してください
    constexpr float kTimeWidthAtScale1 = 0.0f;
    constexpr float kTimeHeightAtScale1 = 48.0f;
}
bool WaveUI::Initialize(
    ID3D11Device* device,
    ID3D11DeviceContext* context,
    FontSystem& fontsystem)
{
    Finalize();// 1920x1080を基準にした仮の位置
    m_waveText.reset(new TextObject(fontsystem));
    m_timeText.reset(new TextObject(fontsystem));
    m_killText.reset(new TextObject(fontsystem));
    // ※中央揃えではなく左端座標
    m_waveText->SetPosition(0, 20.0f);
    m_timeText->SetPosition(0, 55.0f);
    m_killText->SetPosition(0, 120.0f);

    // Wave番号
    m_waveText->SetScale(0.2f);
    m_waveText->SetColor(
        0.7f, 0.8f, 0.9f, 1.0f
    );

    // 残り時間
    m_timeText->SetScale(0.25f);
    m_timeText->SetColor(
        1.0f, 1.0f, 1.0f, 1.0f
    );

    // 撃破数
    m_killText->SetScale(0.25f);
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

    if (m_lastWaveText != buffer)
    {
        m_lastWaveText = buffer;
        m_waveText->SetText(buffer);
    }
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

    if (m_lastTimeText != buffer)
    {
        m_lastTimeText = buffer;
        m_timeText->SetText(buffer);
    }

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

    float scale = kTimeBaseScale;
    //５秒を切ったら拡縮
    if (remaining > 0.0f && remaining <= 5.0f)
    {
        const float currentTime = waveManager.GetTime();

        // 0.5秒周期。初期サイズの1.0倍から1.15倍まで拡縮
        const float pulse = 0.5f - 0.5f * std::cos(
            currentTime * 2.0f * 3.14159f * 2.0f
        );
        scale = kTimeBaseScale * (1.0f + 0.15f * pulse);
    }

    // scale=1.2のときの位置を基準に、中心が動かないよう補正
    const float offsetX =
        kTimeWidthAtScale1 * (scale - kTimeBaseScale) * 0.5f;
    const float offsetY =
        kTimeHeightAtScale1 * (scale - kTimeBaseScale) * 0.5f;

    m_timeText->SetPosition(kTimeBaseX - offsetX, kTimeBaseY - offsetY);
    m_timeText->SetScale(scale);
    // ==================================
    // 3. 撃破進捗
    // ==================================
    sprintf_s(
        buffer,
        "%d / %d KILLS",
        waveManager.GetDeadEnemyCount(),
        waveManager.GetTargetEnemyCount()
    );

    if (m_lastKillText != buffer)
    {
        m_lastKillText = buffer;
        m_killText->SetText(buffer);
    }
}

void WaveUI::Draw()
{
    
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
    m_lastWaveText.clear();
    m_lastTimeText.clear();
    m_lastKillText.clear();
}
