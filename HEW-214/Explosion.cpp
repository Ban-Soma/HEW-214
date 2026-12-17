#include "Explosion.h"
#include "Player.h"
#include "EnemyManager.h"
#include "EffekseerManager.h"
#include "CombatSystem.h"
#include "GameTime.h"

#include <cmath>

Explosion::Explosion()
	: m_isActive(false)
	, m_currentIndex(0)
	, m_interval(0.01f)
	, m_timer(0.0f)
	, m_segmentIndex(0)
	, m_segmentT(0.0f)
	, m_speed(40.0f)
	, m_effectScale(0.8f)
	, m_effectSpeed(3.0f)
{

}

Explosion::~Explosion()
{
	
}

void Explosion::Update(Player* player, CombatSystem* CombatSystem, EffekseerManager* effekseer)
{
	if (!m_isActive)
		return;
	
	if (player == nullptr || CombatSystem == nullptr || effekseer == nullptr)
		return;

	// 最後まで行ったら終了
	if (m_segmentIndex >= static_cast<int>(m_points.size()) - 1)
	{
		m_isActive = false;
		m_points.clear();
		m_hitEnemies.clear();

		player->ClearExplosionPoints();
		return;
	}
	// 経過時間の取得
	const float dt = GameTime::DeltaTime();
	

	// 現在の区間
	const auto& start = m_points[m_segmentIndex];
	const auto& end = m_points[m_segmentIndex + 1];

	const float dx = end.x - start.x;
	const float dy = end.y - start.y;
	const float dz = end.z - start.z;

	// 区間の長さ
	const float length = std::sqrt(
		dx * dx + dy * dy + dz * dz
	);

	// 爆発を進める
	if (length > 1e-4)
	{
		m_segmentT += (m_speed * dt) / length;
	}
	else
	{
		m_segmentT = 1.0f;
	}

	if (m_segmentT > 1.0f)
	{
		m_segmentT = 1.0f;
	}

	// 現在の爆破位置を取得
	DirectX::XMFLOAT3 pos;

	pos.x = start.x + dx * m_segmentT;
	pos.y = start.y + dy * m_segmentT;
	pos.z = start.z + dz * m_segmentT;

	// エフェクトの発生間隔
	m_timer += dt;

	if (m_timer >= m_interval)
	{
		m_timer -= m_interval;

		DirectX::XMFLOAT3 effectPos = pos;
		effectPos.y += 0.5f;

		effekseer->PlayTrajectoryExplosionEffect(
			effectPos,
			m_effectScale,
			m_effectSpeed
		);

		
	}

	// 現在の爆破位置で敵を攻撃
	CombatSystem->CheckTrajectoryExplosion(
		pos,
		m_hitEnemies
	);

	// 区間の終点に達したら次へ
	if (m_segmentT >= 1.0f)
	{
		m_segmentIndex++;
		m_segmentT = 0.0f;
	}

	// 最後まで行ったら終了
	if (m_segmentIndex >= static_cast<int>(m_points.size()) - 1)
	{
		m_isActive = false;
		m_points.clear();
		m_hitEnemies.clear();

		player->ClearExplosionPoints();
		
	}

	

	//// 爆発用の座標を取得
	//const auto& explosionPositions = player->GetExplosionPoints();

	//// 爆発する軌跡が無ければ終了
	//if (explosionPositions.empty())
	//	return;

	//// 軌跡全体で敵に当たるか判定
	//CombatSystem->CheckTrajectoryAttack(explosionPositions);

	//// 軌跡の各座標に爆発エフェクト発生
	//for (const auto& pos : explosionPositions)
	//{
	//	DirectX::XMFLOAT3 effectPos = pos;
	//	effectPos.y += 0.5f;

	//	effekseer->PlayTrajectoryExplosionEffect(
	//		effectPos,
	//		1.2f,
	//		1.0f
	//	);

	//	
	//}

	// 爆発座標をクリア
	/*player->ClearExplosionPoints();*/




}

void Explosion::Draw()
{

}

void Explosion::Start(const std::vector<DirectX::XMFLOAT3> points)
{
	if (points.size() < 2)
	{
		return;
	}

	m_points = points;
	m_currentIndex = 0;
	m_segmentIndex = 0;
	m_segmentT = 0.0f;

	m_timer = 0.0f;

	m_hitEnemies.clear();

	m_isActive = true;

}

void Explosion::CheckStart(Player* player)
{
	if (player == nullptr)
	{
		return;
	}

	// すでに爆発中なら爆発しない
	if (m_isActive)
	{
		return;
	}

	// プレイヤーから爆発用の座標を取得
	const auto& points = player->GetExplosionPoints();

	if (!m_points.empty())
	{
		return;
	}

	// 爆発開始
	Start(points);

	// プレイヤー側の爆発座標をクリア
	player->ClearExplosionPoints();


}

bool Explosion::IsActive() const
{
	return m_isActive;
}
