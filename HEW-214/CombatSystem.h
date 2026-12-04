#pragma once
#include "ShockWaveManager.h"
#include "ElectricEffectManager.h"
#include "Camera.h"
#include "BloomEffect.h"

class Player;
class EnemyManager;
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
		
};