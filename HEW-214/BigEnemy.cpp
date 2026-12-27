#include "BigEnemy.h"
BigEnemy::BigEnemy(EnemyManager* enemyManager)
	: BulletEnemy(enemyManager)
{
	m_moveSpeed = 1.0f; // BigEnemyは移動速度が遅
	m_maxEnemyLife = 2;
	m_EnemyLife = m_maxEnemyLife; // BigEnemy HP = 2
	m_colision = 2.25f;
}

BigEnemy::~BigEnemy()
{
	//Enemy::~Enemy();
	//BulletEnemy ::~BulletEnemy();
}

void BigEnemy::Update()
{
	BulletEnemy::Update(); // 親クラスのUpdateを呼び出す
	//処理は同じだから一旦
}
