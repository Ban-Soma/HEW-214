#include "Fever.h"
#include "Defines.h"
#include <algorithm>

void Fever::Update(float deltaTIme)
{
	// フィーバー中でなければ更新しない
	if (!m_isActive)
		return;

	// 残り時間を減らす
	m_remainingTime -= deltaTIme;

	// 時間切れ
	if (m_remainingTime <= 0.0f)
	{
		End();
	}
}

// 撃破時ゲージ加算
void Fever::OnEnemyKilled(int count)
{
	// フィーバー中は加算しない
	if (m_isActive || count <= 0)
		return;

	m_fever += FEVER_KILL_GAIN * count;

	// 最大値を超えないようにする
	m_fever = (std::min)(m_fever, MAX_FEVER);
}

// フィーバー開始
bool Fever::Start()
{
	if (!CanActivate())
		return false;

	m_isActive = true;
	m_remainingTime = FEVER_TIME;

	// ゲージを消費
	m_fever = 0.0f;

	return true;
}

// フィーバー終了
void Fever::End()
{
	m_isActive = false;
	m_remainingTime = 0.0f;
}

// ゲージ取得
float Fever::GetFever() const
{
	return m_fever;
}

// ゲージ割合取得
float Fever::GetFeverRatio() const
{
	// 発動中は残り時間の割合を返す
	float ratio = m_isActive
		? m_remainingTime / static_cast<float>(FEVER_TIME)
		: m_fever / static_cast<float>(MAX_FEVER);

	return (ratio > 1.0f) ? 1.0f :
		(ratio < 0.0f) ? 0.0f : ratio;
}

// 残り時間取得
float Fever::GetRemainingTime() const
{
	return m_remainingTime;
}

// 発動可能判定
bool Fever::CanActivate() const
{
	return !m_isActive && m_fever >= MAX_FEVER;
}

// フィーバー中判定
bool Fever::IsActive() const
{
	return m_isActive;
}

//フィーバーゲージの加算倒した際
float Fever::AddFever(float feverGauge)
{
	m_fever = (m_fever + feverGauge >= MAX_FEVER)
		? static_cast<float>(MAX_FEVER)
		: m_fever + feverGauge;

	return m_fever;
}
