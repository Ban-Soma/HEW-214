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
	void StartChargeRecovery();// 突進終了時の初期化
	void UpdateChargeRecovery();// 突進終了後の硬直

private:
	bool m_isCharging; //チャージしてるか
	float m_chargeRange; //チャージ後進む距離
	float m_chargeTimer;
	float m_maxChargeSpeed; //チャージ後の最大速度
	float m_AddSpeed; //速度の加算量
	float m_chargeDuration; //チャージ後どれくらいの間突進するか
	float m_chargeShakeTimer; //震える時間
	bool m_isPreparingCharge;// チャージ準備中か
	float m_chargePrepareTimer;// チャージ準備時間
	float m_chargePrepareDuration;// チャージ完了までの時間
	bool m_isChargeRecovery;// 突進終了後の硬直中か
	float m_chargeRecoveryTimer;// 硬直時間
	float m_chargeRecoveryDuration;// 硬直の合計時間	
	float m_chargeLeanAngle;// 最大前傾角度


protected:
	//減速しないようにの判定
	bool DownNotSpeedFollowing() const override {
		return false;
	}


	DirectX::XMFLOAT3 m_chargeDirection{};

};