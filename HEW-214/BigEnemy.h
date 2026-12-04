#pragma once
#include "BulletEnemy.h"
#include "EnemyManager.h"
class BigEnemy : public BulletEnemy {
public:
	BigEnemy(EnemyManager* enemyManager);
	~BigEnemy();
	void Update() override;
};