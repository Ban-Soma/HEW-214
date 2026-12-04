#include "ChargeEnemy.h"
#include "GameTime.h"
#include "Player.h"
#include <algorithm>
#include <cmath>

using namespace std;

ChargeEnemy::ChargeEnemy(EnemyManager* enemyManager)
	:m_chargeRange(100.0f)
	,m_isCharging(false)
	, m_chargeDirection{}
	,m_chargeTimer(0.0f)
    ,m_maxChargeSpeed (10.0f)
	, m_chargeAcceleration(5.0f)
    ,m_chargeDuration(3.0f)
{
	m_moveSpeed = 2.0f;
}

ChargeEnemy::~ChargeEnemy()
{
	Enemy ::~Enemy();
}
void ChargeEnemy::Update() {
    
    // 範囲外では基底クラスの通常の待機・追従処理
    switch (m_State)
    {
    case IDLE: UpdateIdle(); break;
    case MOVE: UpdateMove(); break;
    case ATACK: ChargeAttack(); break;
    case DAMAGE: UpdateDamage(); break;
    case STUN: UpdateStun(); break;
    case DEAD: UpdateDead(); break;
    case DEADEND: UpdateDeadEnd(); break;
    }
}

void ChargeEnemy::ChargeAttack()
{
    if (m_pPlayer == nullptr) return;

    if (m_isCharging)
    {
        UpdateCharge();
        return;
    }

    const DirectX::XMFLOAT3 playerPos = m_pPlayer->GetPos();
    const float dx = playerPos.x - m_pos.x;
    const float dz = playerPos.z - m_pos.z;
    const float distanceSq = dx * dx + dz * dz;

    // 突撃範囲内なら開始
    if (distanceSq <= m_chargeRange * m_chargeRange && distanceSq > 0.0001f)
    {
        StartCharge();
        return;
    }

}

void ChargeEnemy::StartCharge()
{
    const DirectX::XMFLOAT3 playerPos = m_pPlayer->GetPos();
    float dx = playerPos.x - m_pos.x;
    float dz = playerPos.z - m_pos.z;
    const float length = sqrt(dx * dx + dz * dz);

    if (length <= 0.0001f) return;

    // 突撃開始時のプレイヤー方向を保存
    m_chargeDirection = { dx / length, 0.0f, dz / length };

    m_isCharging = true;
    m_chargeTimer = 0.0f;
    m_moveSpeed = 2.0f;
}

void ChargeEnemy::UpdateCharge()
{
    const float dt = GameTime::DeltaTime();

    // 毎秒速度加算
    m_moveSpeed += m_chargeAcceleration * dt;
    if (m_moveSpeed > m_maxChargeSpeed)
        m_moveSpeed = m_maxChargeSpeed;

    m_pos.x += m_chargeDirection.x * m_moveSpeed * dt;
    m_pos.z += m_chargeDirection.z * m_moveSpeed * dt;
    m_rotation.y = atan2(m_chargeDirection.x, m_chargeDirection.z);

    m_chargeTimer += dt;
    if (m_chargeTimer >= m_chargeDuration)
    {
        m_isCharging = false;
        m_moveSpeed = 2.0f;
        SetState(IDLE);
    }
}
