#include "Explosion.h"
#include "Player.h"
#include "EnemyManager.h"
#include "EffekseerManager.h"
#include "CombatSystem.h"
Explosion::Explosion()
	: m_pos{ 0.0f,0.0f,0.0f }
	, m_scale{ 1.0f,1.0f,1.0f }
	, m_lifeTime(1.0f)
	, m_timer(0.0f)
{

}

Explosion::~Explosion()
{

}

void Explosion::Update(Player* player, CombatSystem* CombatSystem, EffekseerManager* effekseer)
{
	
	if (player == nullptr || CombatSystem == nullptr || effekseer == nullptr)
		return;

	// 爆発用の座標を取得
	const auto& explosionPositions = player->GetExplosionPoints();

	// 爆発する軌跡が無ければ終了
	if (explosionPositions.empty())
		return;

	// 軌跡全体で敵に当たるか判定
	CombatSystem->CheckTrajectoryAttack(explosionPositions);

	// 軌跡の各座標に爆発エフェクト発生
	for (const auto& pos : explosionPositions)
	{
		DirectX::XMFLOAT3 effectPos = pos;
		effectPos.y += 0.5f;

		effekseer->PlayTrajectoryExplosionEffect(
			effectPos,
			1.2f,
			1.0f
		);

		
	}

	// 爆発座標をクリア
	player->ClearExplosionPoints();




}

void Explosion::Draw()
{

}
