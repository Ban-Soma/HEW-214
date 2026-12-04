#pragma once
#include "Enemy.h"
#include "EnemyManager.h"
#include "Bullet.h"

class BulletEnemy : public Enemy
{
private:
	float  m_shotTimer;       // ”­Ë‚Ü‚Å‚ÌŒo‰ßƒtƒŒ[ƒ€
	float m_shotInterval;    // ”­ËŠÔŠu
	BulletPool* m_pBulletPool;
public:
	BulletEnemy(EnemyManager* enemyManager);
	~BulletEnemy();
	void Update() override;
	void BulletAttack();
	void Shoot();
	void SetBPool(BulletPool* pool);
};
