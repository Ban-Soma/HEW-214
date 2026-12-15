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
	void ChargeAttack();
	void StartCharge(); //チャージの開始
	void UpdateCharge();

private:
	bool m_isCharging; //チャージしてるか
	float m_chargeRange; //チャージ後進む距離
	float m_chargeTimer;
	float m_maxChargeSpeed; //チャージ後の最大速度
	float m_AddSpeed; //速度の加算量
	float m_chargeDuration; //チャージ後どれくらいの間突進するか

protected:
	//減速しないようにの判定
	bool DownNotSpeedFollowing() const override {
		return false;
	}


	DirectX::XMFLOAT3 m_chargeDirection{};

};