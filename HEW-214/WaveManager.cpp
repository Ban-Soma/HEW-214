#include "WaveManager.h"
#include "EnemyManager.h"



WaveManager::WaveManager()
	: m_DeadEnemyCount(0)//最初の死亡した敵の数を0に設定
	, m_WaveState(WAVE_1) // メンバ変数としてm_WaveStateを初期化
{
}

//ウェーブ数の取得
void WaveManager::UpdateWaveManager()
{
	switch (m_WaveState)
	{
	case WAVE_1:
		if (m_DeadEnemyCount == 50) {
			m_WaveState = WAVE_2;
			ResetDeadEnemyCount();
		}
		break;

	case WAVE_2:
		if (m_DeadEnemyCount == 75) {
			m_WaveState = WAVE_3;
			ResetDeadEnemyCount();
		}
		break;

	case WAVE_3:
		if(m_DeadEnemyCount == 100) {
			//ゲームクリア
		}
		break;
	}
}

void WaveManager::AddDeadEnemyCount()
{
	m_DeadEnemyCount++;
}

void WaveManager::ResetDeadEnemyCount()
{
	m_DeadEnemyCount = 0;
}
