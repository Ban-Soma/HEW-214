#include "Explosion.h"
#include "Player.h"
#include "EnemyManager.h"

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

void Explosion::Update(Player* player, EnemyManager* enemyManager)
{
	
	if (player == nullptr || enemyManager == nullptr)
		return;

	// 爆発用の座標を取得
	const auto& explosionPositions = player->GetExplosionPoints();

	// 爆発する軌跡が無ければ終了
	if (explosionPositions.empty())
		return;

	// 軌跡全体で敵に当たるか判定
	enemyManager->CheckTrajectoryAttack(explosionPositions);

	// 爆発座標をクリア
	player->ClearExplosionPoints();




}

void Explosion::Draw()
{

}
