#include "WaveManager.h"
#include "EnemyManager.h"
#include "GameTime.h"
#include "SoundManager.h"


WaveManager::WaveManager()
	: m_DeadEnemyCount(0)//最初の死亡した敵の数を0に設定
	, m_WaveState(WAVE_1) // メンバ変数としてm_WaveStateを初期化
	, m_RemainingTime(WAVE_TIME_LIMIT) // メンバ変数としてm_RemainingTimeを初期化
{
}
void WaveManager::Reset()
{
	m_DeadEnemyCount = 0;
	m_WaveState = WAVE_1;
	m_RemainingTime = WAVE_TIME_LIMIT;
}

//ウェーブ数の取得
void WaveManager::UpdateWaveManager()
{
	if (m_WaveState == GAME_OVER || m_WaveState == GAME_CLEAR) return;
	if (m_DeadEnemyCount >= GetTargetEnemyCount()) {
		NextWave();

		return;
	}
	//ここでゲーム内のタイマーをしている
	const float dt = GameTime::DeltaTime();
	m_RemainingTime = (std::max)(0.0f, m_RemainingTime - dt);
	if (m_RemainingTime <= 0.0f) {
		m_RemainingTime = 0.0f;
		m_WaveState = GAME_OVER;
	}

	float scale = 1.0f;
	//５秒を切ったら数字を拡縮
	if (m_RemainingTime > 0.0f && m_RemainingTime <= 5.0f) {
		
	}
}

//つぎのWave処理
void WaveManager::NextWave()
{
	switch (m_WaveState)
	{
	case WAVE_1:
			m_WaveState = WAVE_2;
			g_sound.PlayBgm(BgmCue::Title);
		break;

	case WAVE_2:
			m_WaveState = WAVE_3;
			g_sound.PlayBgm(BgmCue::Game);
		break;

	case WAVE_3:
			//ゲームクリア
		m_WaveState = GAME_CLEAR;
		g_sound.StopBgm();
		return;
	default:
		return;
	}
	m_DeadEnemyCount = 0;
	m_RemainingTime = WAVE_TIME_LIMIT;
}

//死んだ敵のカウント
void WaveManager::AddDeadEnemyCount()
{
	m_DeadEnemyCount++;
}

void WaveManager::ResetDeadEnemyCount()
{
	m_DeadEnemyCount = 0;
}
int WaveManager::GetWaveNumber() const
{
	switch (m_WaveState)
	{
	case WAVE_1: return 1;
	case WAVE_2: return 2;
	case WAVE_3: return 3;
	default:     return 3;
	}
}

int WaveManager::GetDeadEnemyCount() const
{
	return m_DeadEnemyCount;
}

int WaveManager::GetTargetEnemyCount() const
{
	switch (m_WaveState)
	{
	case WAVE_1: return 50;
	case WAVE_2: return 75;
	case WAVE_3: return 100;
	default:     return 0;
	}
}

float WaveManager::GetRemainingTime() const
{
	return m_RemainingTime;
}

float WaveManager::GetTimeLimit() const
{
	return WAVE_TIME_LIMIT;
}

float WaveManager::GetTime() const
{
	return m_RemainingTime;
}

WAVE_STATE WaveManager::GetWaveState() const
{
	return m_WaveState;
}

bool WaveManager::IsGameOver() const
{
	return m_WaveState == GAME_OVER;
}

bool WaveManager::IsGameClear() const
{
	return m_WaveState == GAME_CLEAR;
}