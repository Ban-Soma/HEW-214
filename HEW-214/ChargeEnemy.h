#pragma once
#include"Enemy.h"
#include"EnemyManager.h"

class ChargeEnemy : public Enemy
{
public:
	ChargeEnemy(EnemyManager* enemyManager);
	~ChargeEnemy();
	void Update() override;

private:
	//突進敵のみの処理
	void StartCharge(); //チャージの開始
	void UpdateCharge();

};