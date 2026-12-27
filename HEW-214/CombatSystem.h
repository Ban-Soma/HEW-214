#pragma once
#include "ShockWaveManager.h"
#include "ElectricEffectManager.h"
#include "Camera.h"
#include "BloomEffect.h"
#include <unordered_set>
#include <cstdint>
#include "WaveManager.h"
#include "KillVisualBudget.h"
class Player;
class EnemyManager;
class Enemy;
class ElectricLightManager;
class Camera;
class EffekseerManager;

class CombatSystem {
public:
	CombatSystem();
	~CombatSystem();
	void Register(Player* player, EnemyManager* enemyManager);
	void Update();
    void BeginFrameVisuals() { m_killBudget.BeginFrame(); }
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
	//エフェクトの登録
	void SetEffekseerManager(EffekseerManager* manager);
	void CheckTrajectoryAttack(const std::vector<DirectX::XMFLOAT3>& points);
	// 軌跡の爆破の攻撃判定
	void CheckTrajectoryExplosion(
		const DirectX::XMFLOAT3& pos,
		std::vector<Enemy*>& hitEnemies);
private:

private:
    // 通常時の戦闘
    void UpdateNormalCombat();

    bool CheckEnemyCollision();

    bool CheckBulletCollision();

    // ダッシュ中の戦闘
    void UpdateDashCombat();

    void ProcessDashEnemyHits(const DirectX::XMFLOAT3& start,const DirectX::XMFLOAT3& end,bool hitWall,float wallT);

    // 敵撃破時の共通処理
    void OnEnemyKilled(Enemy* enemy);
	void SpawnWallReflectionEffect(const DirectX::XMFLOAT3& hitPosition,const DirectX::XMFLOAT3& hitNormal);

	
private:
	Player* m_pPlayer;
	EnemyManager* m_pEnemyManager;
	ShockwaveManager m_ShockwaveManager;
	ElectricEffectManager m_ElectricEffectManager;
    KillVisualBudget m_killBudget;
	ElectricLightManager* m_pElectricLights = nullptr;
	Camera* m_pCamera = nullptr;
	WaveManager* m_pWaveManager;
	//エフェクト
	EffekseerManager* m_pEffekseer = nullptr;
	// 現在のダッシュで命中した敵
	std::unordered_set<Enemy*> m_dashHitEnemies;
	// 最後に処理したダッシュの識別番号
	std::uint64_t m_lastDashId = 0;
	// 無敵時間の残り
	float m_damageCooldown = 0.0f;
		
};