#pragma once

class EnemyManager;

enum WAVE_STATE {
	WAVE_1, //1Wave–Ú
	WAVE_2, //2Wave–Ú
	WAVE_3  //3Wave–Ú
};

class WaveManager {
public:
	WaveManager();
	void UpdateWaveManager();
	 void AddDeadEnemyCount();

	 void ResetDeadEnemyCount();
	
private:
	WAVE_STATE m_WaveState;
	int m_DeadEnemyCount;
};
