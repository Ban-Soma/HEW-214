#include "ChargeEnemy.h"
#include "GameTime.h"
#include "Player.h"
#include "Defines.h"
#include <algorithm>
#include <cmath>

using namespace std;

ChargeEnemy::ChargeEnemy(EnemyManager* enemyManager)
	:m_chargeRange(100.0f)
	,m_isCharging(false)
	, m_chargeDirection{}
	,m_chargeTimer(0.0f)
    ,m_maxChargeSpeed (10.0f)
	, m_AddSpeed(5.0f)
    ,m_chargeDuration(3.0f)
{
	m_moveSpeed = 2.0f;
    m_colision = 1.0f;
}

ChargeEnemy::~ChargeEnemy()
{
	//Enemy ::~Enemy();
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

//突進攻撃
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

//為攻撃のチャージ開始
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

//チャージをして突進
void ChargeEnemy::UpdateCharge()
{
    const float dt = GameTime::DeltaTime();

    m_moveSpeed += m_AddSpeed * dt;//突進のスピード加算
    if (m_moveSpeed > m_maxChargeSpeed)//最大スピ―ドにしたらそれ以上いかない
        m_moveSpeed = m_maxChargeSpeed;

    m_rotation.y = atan2(m_chargeDirection.x, m_chargeDirection.z);

    const float nextX = m_pos.x + m_chargeDirection.x * m_moveSpeed * dt;
    const float nextZ = m_pos.z + m_chargeDirection.z * m_moveSpeed * dt;

    // GROUND_SCALE をフィールドの全幅として、中心原点の範囲を使う
    float fieldHalfSize = GROUND_SCALE * 0.5f - ENEMY_COLLISON * 2.0f;//壁から1.0fを境界にしてる

    //それぞれの最大、最小値
    const float minX = -fieldHalfSize;
    const float maxX =  fieldHalfSize;
    const float minZ = -fieldHalfSize;
    const float maxZ =  fieldHalfSize;

    const bool hitWall =
        nextX < minX || nextX > maxX ||
        nextZ < minZ || nextZ > maxZ;//それぞれの壁に当たっているか

    if (hitWall)//当たったかを
    {
        // 壁を越えない位置で止める
        m_pos.x = max(minX, min(nextX, maxX));
        m_pos.z = max(minZ, min(nextZ, maxZ));

        // 次の更新でプレイヤーの方向を取り直す
        m_isCharging = false;
        m_chargeTimer = 0.0f;
        m_moveSpeed = 2.0f;
        return;
    }

    m_pos.x = nextX;
    m_pos.z = nextZ;

    m_chargeTimer += dt;
    if (m_chargeTimer >= m_chargeDuration)
    {
        m_isCharging = false;
        m_moveSpeed = 2.0f;
        SetState(IDLE);
    }
}