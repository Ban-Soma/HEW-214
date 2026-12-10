#include "Fade.h"

Fade::Fade()
	:m_isFadeIn(false)
	,m_time(0.0f)
	,m_maxTime(4.0f)
{
}

Fade::~Fade()
{
}

void Fade::Update()
{
	// フェードが終了していたら、以降は処理しない 
	if (m_time <= 0.0f) return;

	// タイマーのカウントダウン 
	m_time -= 1.0f / 60.0f;
	if (m_time < 0.0f)
		m_time = 0.0f;
}

void Fade::Draw()
{
	// フェードの種類に応じて処理 
	if (IsFadeIn())
		DrawFadeIn(GetAlpha());
	else
		DrawFadeOut(GetAlpha());
}
void Fade::SetFade(float time, bool isIn)
{
	m_isFadeIn = isIn;
	m_time = time;
	m_maxTime = time;
}

void Fade::Start(bool isIn)
{
	m_isFadeIn = isIn;
	m_time = m_maxTime;
}
bool Fade::IsFinish()
{
	return m_time <= 0.0f;
}
bool Fade::IsFadeIn()
{
	return m_isFadeIn;
}
bool Fade::IsFadeOut()
{
	return !m_isFadeIn;
}
float Fade::GetRate()
{
	if (m_maxTime == 0.0f) return 0.0f; // 0除算回避 
	return m_time / m_maxTime;
}
float Fade::GetAlpha()
{
	float alpha = GetRate();

	// フェードアウトの時だけ開始時点で0、終了時点で1（Rateと逆の関係 
	if (IsFadeOut())
		alpha = 1.0f - alpha;

	return alpha;
}

void Fade::DrawFadeIn(float alpha)
{
}

void Fade::DrawFadeOut(float alpha)
{
}