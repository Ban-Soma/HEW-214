#pragma once
#include "ShockWaveManager.h"
#include "ElectricEffectManager.h"
#include "Camera.h"
#include "BloomEffect.h"
#include <unordered_set>
#include <cstdint>
#include "WaveManager.h"
class Player;
class EnemyManager;
class Enemy;
class ElectricLightManager;
class Camera;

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
	void SetCamera(Camera* camera)
	{
		m_pCamera = camera;
	}
	void SetWaveManager(WaveManager* manager);
	
private:

private:
    // 通常時の戦闘
    void UpdateNormalCombat(Player& player,EnemyManager& enemyManager);

    bool CheckEnemyCollision(Player& player,EnemyManager& enemyManager);

    bool CheckBulletCollision(Player& player,EnemyManager& enemyManager);

    // ダッシュ中の戦闘
    void UpdateDashCombat(Player& player,EnemyManager& enemyManager);

    void ProcessDashEnemyHits(Player& player,EnemyManager& enemyManager,const DirectX::XMFLOAT3& start,const DirectX::XMFLOAT3& end,bool hitWall,float wallT);

    // 敵撃破時の共通処理
    void OnEnemyKilled(Player& player,Enemy* enemy);

private:
	ShockwaveManager m_ShockwaveManager;
	ElectricEffectManager m_ElectricEffectManager;
	ElectricLightManager* m_pElectricLights = nullptr;
	Camera* m_pCamera = nullptr;
	WaveManager* m_pWaveManager;
	// 現在のダッシュで命中した敵
	std::unordered_set<Enemy*> m_dashHitEnemies;
	// 最後に処理したダッシュの識別番号
	std::uint64_t m_lastDashId = 0;
	// 無敵時間の残り
	float m_damageCooldown = 0.0f;
		
};