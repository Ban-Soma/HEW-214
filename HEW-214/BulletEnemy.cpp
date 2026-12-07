#include "BulletEnemy.h"
#include "BulletPool.h"
#include"EnemyManager.h"
#include "Enemy.h"
#include "Player.h"
#include "GameTime.h"

BulletEnemy::BulletEnemy(EnemyManager* enemyManager)
	: m_shotTimer(0.0f)
	, m_shotInterval(1.0f) // 1秒ごとに発射
	, m_pBulletPool(nullptr)
{
	m_moveSpeed = 2.0f;
	m_pBulletPool = enemyManager->GetBulletPool();
}

BulletEnemy::~BulletEnemy()
{
	Enemy::~Enemy();
	//SAFE_DELETE(m_pBulletPool);
}

void BulletEnemy::Update()
{
	m_pModel->Step(GameTime::DeltaTime());
	switch (m_State)
	{
		case State::IDLE: 
			UpdateIdle();
			break;

		case State::MOVE:
			UpdateMove(); 
			break;

		case State::ATACK:
			BulletAttack();
			break;

		case State::DAMAGE:
			UpdateIdle();
			break;
		case State::STUN:
			UpdateIdle(); 
			break;

		case State::DEAD:
			UpdateDead();
			break;

		case State::DEADEND:
			UpdateDeadEnd();
			break;
	}
	
}

void BulletEnemy::BulletAttack()
{
	Shoot();
}



// 弾の発射
void BulletEnemy::Shoot()
{
	if (m_pPlayer == nullptr) return;

	// プレイヤーの位置を取得
	DirectX::XMFLOAT3 playerPos = m_pPlayer->GetPos();
	//プレイヤーの大きさを取得
	DirectX::XMFLOAT3 playerSize = m_pPlayer->GetScale();

	// プレイヤーへの方向を計算
	DirectX::XMVECTOR direction = DirectX::XMVectorSet(
		playerPos.x - m_pos.x,
		0.0f,
		playerPos.z - m_pos.z,
		0.0f
	);
	//プレイヤーの方に向く計算
	float dx = playerPos.x - m_pos.x;//ｘ方向に差
	float dz = playerPos.z - m_pos.z;//ｚ方向に差
	if (dx * dx + dz * dz)//二乗だから0.01以下なら更新しない
	{
		m_rotation.y = atan2f(dx, dz);
	}

	// プレイヤーとの距離を計算
	float distance = DirectX::XMVectorGetX(
		DirectX::XMVector3Length(direction)
	);

	// 射撃する距離
	const float shootDistance = 4.0f;

	// 距離がshootDistanceより遠ければ射撃しない
	if (distance > shootDistance)
	{
		m_shotTimer = 0;
		SetState(MOVE);
		return;
	}


	// 発射間隔をカウント
	m_shotTimer += GameTime::DeltaTime();

	// 発射間隔になったら弾を発射
	if (m_shotTimer >= m_shotInterval)
	{
		m_shotTimer = 0;

		// 方向を正規化
		direction = DirectX::XMVector3Normalize(direction);

		DirectX::XMFLOAT3 bulletDirection;
		DirectX::XMStoreFloat3(&bulletDirection, direction);

		//弾を生成
		if (m_pBulletPool != nullptr)
		{
			m_pBulletPool->Fire(m_pos, bulletDirection);
		}
	}
}

void BulletEnemy::SetBPool(BulletPool* pool)
{
	m_pBulletPool = pool;
}
