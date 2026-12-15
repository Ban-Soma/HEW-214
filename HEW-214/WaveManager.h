#pragma once

class EnemyManager;

enum WAVE_STATE {
	WAVE_1, //1Wave–Ú
	WAVE_2, //2Wave–Ú
	WAVE_3,  //3Wave–Ú
	GAME_CLEAR,
	GAME_OVER
};

class WaveManager {
public:
	WaveManager();
	void UpdateWaveManager();
	 void AddDeadEnemyCount();
	 void ResetDeadEnemyCount();
	
	 void Reset();

	 int GetWaveNumber() const;
	 int GetDeadEnemyCount() const;
	 int GetTargetEnemyCount() const;

	 float GetRemainingTime() const;
	 float GetTimeLimit() const;
	 float GetTime() const;//Œ»İ‚ÌŠÔ‚ğæ“¾

	 WAVE_STATE GetWaveState()const;

	 bool IsGameClear() const;
	 bool IsGameOver() const;

	
private:
	void NextWave();
	WAVE_STATE m_WaveState;
private:
	int m_DeadEnemyCount;
	float m_RemainingTime;
	bool m_isGameOver = false;
	static constexpr float WAVE_TIME_LIMIT = 60.0f;
};
