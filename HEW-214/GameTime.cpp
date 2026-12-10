#include "GameTime.h"
#include <algorithm>
GameTime::Clock::time_point GameTime::m_LastTime;
float GameTime::m_DeltaTime = 0.0f;
float GameTime::m_FPS = 0.0f;
float GameTime::m_TimeScale = 1.0f;
float GameTime::m_UnscaledDeltaTime = 0.0f;

float GameTime::m_HitStopRemaining = 0.0f;
float GameTime::m_SlowRemaining = 0.0f;
float GameTime::m_SlowDuration = 0.10f;
//壁
float GameTime::m_ReflectionApproachRemaining = 0.0f;
float GameTime::m_ReflectionRecoveryRemaining = 0.0f;
namespace
{
	float fpsTimer = 0.0f;
	int frameCount = 0;
	// 壁への接近中のスロー
	constexpr float REFLECTION_APPROACH_DURATION = 0.12f;
	// 反射後、通常速度に戻るまでの時間
	constexpr float REFLECTION_RECOVERY_DURATION = 0.10f;
	// 壁反射時の時間倍率
	constexpr float REFLECTION_TIME_SCALE = 0.25f;
}
void GameTime::Init()
{
	m_LastTime = Clock::now();
	m_DeltaTime = 0.0f;
	m_FPS = 0.0f;
	fpsTimer = 0.0f;
	frameCount = 0;
	m_HitStopRemaining = 0;
	m_TimeScale = 1.0f;
	m_UnscaledDeltaTime = 0.0f;
	m_SlowDuration = 0.10f;
	m_SlowRemaining = 0.0f;
	m_ReflectionApproachRemaining = 0.0f;
	m_ReflectionRecoveryRemaining = 0.0f;
}
void GameTime::Update()
{
    auto now = Clock::now();

    float realDt = std::chrono::duration<float>(now - m_LastTime).count();

    m_LastTime = now;

    m_UnscaledDeltaTime = (std::max)(0.0f, realDt);

    // ====================================
    // 1. 既存のヒットストップとキルスロー
    // ====================================
    float killTimeScale = 1.0f;

    if (m_HitStopRemaining > 0.0f)
    {
        m_HitStopRemaining =(std::max)(0.0f, m_HitStopRemaining - realDt);

        killTimeScale = 0.0f;
    }
    else if (m_SlowRemaining > 0.0f)
    {
        m_SlowRemaining =(std::max)(0.0f, m_SlowRemaining - realDt);

        float progress = 1.0f -m_SlowRemaining / m_SlowDuration;

        progress = (std::max)(0.0f, (std::min)(progress, 1.0f));

        killTimeScale = 0.25f + 0.75f * progress;
    }

    // ====================================
    // 2. 壁反射専用スロー
    // ====================================
    float reflectionTimeScale = 1.0f;

    if (m_ReflectionApproachRemaining > 0.0f)
    {
        // 壁に接近中は一定のスロー
        reflectionTimeScale = REFLECTION_TIME_SCALE;

        m_ReflectionApproachRemaining = (std::max)(0.0f,m_ReflectionApproachRemaining - realDt);
    }
    else if (m_ReflectionRecoveryRemaining > 0.0f)
    {
        // 反射後は時間倍率を滑らかに戻す
        m_ReflectionRecoveryRemaining = (std::max)(0.0f,m_ReflectionRecoveryRemaining - realDt);

        float progress = 1.0f -m_ReflectionRecoveryRemaining /REFLECTION_RECOVERY_DURATION;

        progress = (std::max)(0.0f, (std::min)(progress, 1.0f));

        reflectionTimeScale =REFLECTION_TIME_SCALE +(1.0f - REFLECTION_TIME_SCALE) * progress;
    }

    // ====================================
    // 3. 最終的な時間倍率
    // ====================================
    // キルスローと反射スローが重なったら
    // より遅い倍率を採用
    m_TimeScale = (std::min)(killTimeScale,reflectionTimeScale);

    const float clampedDt =(std::min)(m_UnscaledDeltaTime, 0.1f);

    m_DeltaTime = clampedDt * m_TimeScale;

    // ====================================
    // 4. FPS計測
    // ====================================
    fpsTimer += realDt;
    frameCount++;

    if (fpsTimer >= 0.5f)
    {
        m_FPS = frameCount / fpsTimer;

        fpsTimer = 0.0f;
        frameCount = 0;
    }
}

float GameTime::DeltaTime()
{
	return m_DeltaTime;
}
float GameTime::UnScaleDeltaTime()
{
	return m_UnscaledDeltaTime;
}
float GameTime::GetTimeScale()
{
	return m_TimeScale;
}
void GameTime::Killslow()
{
	m_HitStopRemaining = 0.02f;
	m_SlowRemaining = 0.08f;
}

void GameTime::StartReflectionSlow()
{
	// すでに接近スロー、または反射後スロー中なら
	// 接近スローを再開始しない
	if (m_ReflectionApproachRemaining > 0.0f ||m_ReflectionRecoveryRemaining > 0.0f)
	{
		return;
	}

	m_ReflectionApproachRemaining =REFLECTION_APPROACH_DURATION;
}

void GameTime::OnWallReflection()
{
	// 接近スローは終了
	m_ReflectionApproachRemaining = 0.0f;

	// 反射後の復帰フェーズへ移行
	m_ReflectionRecoveryRemaining =REFLECTION_RECOVERY_DURATION;
}

float GameTime::GetReflectionDesaturation()
{
    // 最大で75%彩度を低下
    constexpr float MAX_DESATURATION = 0.75f;

    // 壁接近中は一定の強度
    if (m_ReflectionApproachRemaining > 0.0f)
    {
        return MAX_DESATURATION;
    }

    // 反射後は徐々に元の彩度へ戻す
    if (m_ReflectionRecoveryRemaining > 0.0f)
    {
        const float progress =
            m_ReflectionRecoveryRemaining /
            REFLECTION_RECOVERY_DURATION;

        const float ratio = (std::max)(
            0.0f,
            (std::min)(1.0f, progress)
            );

        return MAX_DESATURATION * ratio;
    }

    return 0.0f;
}

float GameTime::FPS()
{
	return m_FPS;
}
