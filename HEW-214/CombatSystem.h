#pragma once
#include "ShockWaveManager.h"
#include "ElectricEffectManager.h"
#include "Camera.h"
#include "BloomEffect.h"
#include <unordered_set>
#include <cstdint>
class Player;
class EnemyManager;
class Enemy;
class ElectricLightManager;

class CombatSystem {
public:
	CombatSystem();
	~CombatSystem();
	void Update(Player& player, EnemyManager& enemyManager);
	void Draw(Camera* camera,BloomEffect* bloom);
	void SetElectricLightManager(ElectricLightManager* manager)
	{
		m_pElectricLights = manager;
	}
	
private:
	ShockwaveManager m_ShockwaveManager;
	ElectricEffectManager m_ElectricEffectManager;
	ElectricLightManager* m_pElectricLights = nullptr;

	// 現在のダッシュで命中した敵
	std::unordered_set<Enemy*> m_dashHitEnemies;
	// 最後に処理したダッシュの識別番号
	std::uint64_t m_lastDashId = 0;
		
};