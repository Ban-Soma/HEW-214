#include "CombatSystem.h"
#include "CollisionManager.h"
#include "Player.h"
#include "Enemy.h"
#include "EnemyManager.h"
#include "GameTime.h"
#include "BloomEffect.h"
#include "ElectricLightManager.h"
#include "BulletPool.h"
CombatSystem::CombatSystem()
{
	m_ShockwaveManager.Init();
	m_ElectricEffectManager.Init();
}
CombatSystem::~CombatSystem()
{
	m_ShockwaveManager.Uninit();
	m_ElectricEffectManager.Uninit();
}
void CombatSystem::Update(Player& player, EnemyManager& enemyManager) {

	m_ShockwaveManager.Update();
	m_ElectricEffectManager.Update(GameTime::UnScaleDeltaTime());
	if (!player.IsDashing())
	{
		std::array < Bullet, BulletPool::MAX_BULLETS>* pBullets=enemyManager.Getbullets();
		const auto plaeryPos = player.GetPos();
		for (auto& bullet : *pBullets)
		{
			if (!bullet.IsActive() || !bullet.IsAlive()) continue;
			if (CollisionManager::CheckSphereCollision(plaeryPos, PLAYER_COLLISION, bullet.GetPos(), 0.1f))
			{
				//DebugBreak();
				player.TakeDamage(1);
				bullet.SetActive(false);
			}
		}
		
	}

	const auto start = player.GetDashPreviousPos();
	const auto end = player.GetPos();

	float nearestT = 2.0f;
	Enemy* hitEnemy = nullptr;
	Enemy* const* enemies = enemyManager.GetEnemies();
	
	for (int i = 0; i < MAX_ENEMY; ++i) {
		Enemy* enemy = enemies[i];

		if (enemy == nullptr || !enemy->IsActive()) continue;
		if (!enemy->IsAlive())continue;

		float hitT = 0.0f;
		if (CollisionManager::CheckSwapCricle(start, end, PLAYER_COLLISION, enemy->GetPos(), ENEMY_COLLISON, hitT))
		{
			if (hitT < nearestT)
			{
				nearestT = hitT;
				hitEnemy = enemy;
			}
		}
	}
	
	if(hitEnemy!=nullptr)
	{	
		DirectX::XMFLOAT3 hitPos = start;
		hitPos.x += (end.x - start.x) * nearestT;
		hitPos.z += (end.z - start.z) * nearestT;
		hitEnemy->TakeDamage(1);

		
		if (!hitEnemy->IsAlive()||!hitEnemy->IsActive())
		{
			player.GetEnergy()->OnEnemyKilled();
			if (m_pElectricLights)
			{
				DirectX::XMFLOAT3 pos = hitEnemy->GetPos();

				// 床上面をY=0.5とした場合
				pos.y = 1.5f;

				m_pElectricLights->SpawnFlash(
					pos,
					50.0f,  // 照射半径
					300.0f,  // 光の強さ
					0.40f  // 持続時間
				);
			}
			m_ShockwaveManager.Spawn(hitEnemy->GetPos());
			DirectX::XMFLOAT3 pos=hitEnemy->GetPos();
			LightningSettings settings;

			settings.width = 0.007f;
			settings.jitter = 0.06f;
			settings.segments = 12;
			settings.lifetime = 0.15f;

			settings.refreshInterval = 0.035f;
			settings.branchProbability = 0.25f;
			settings.branchLength = 0.30f;
			settings.maxBranches = 6;

			// 床の上面Y座標に合わせる
			pos.y = 0.5f;
			m_ElectricEffectManager.SpawnRadial(pos, 9, 0.7f, 2.8f, settings);
			GameTime::Killslow();
		}
		//ここのオンオフで貫通を切り替えれます
		//player.StopDashAt(hitPos);
	}
	player.FinalizeDashStep();
}
void CombatSystem::Draw(Camera* camera,BloomEffect* bloom)
{
	m_ShockwaveManager.Draw(camera,bloom);
	m_ElectricEffectManager.Draw(camera->GetPos(), camera->GetViewMatrix(), camera->GetProjectionMatrix());
}