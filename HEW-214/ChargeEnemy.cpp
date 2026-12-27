#include "ChargeEnemy.h"
#include "GameTime.h"
#include "Player.h"
#include "Defines.h"
#include <algorithm>
#include <cmath>

using namespace std;

ChargeEnemy::ChargeEnemy(EnemyManager* enemyManager)
    : m_chargeRange(100.0f)
    , m_isCharging(false)
    , m_isPreparingCharge(false)
    , m_chargeDirection{}
    , m_chargeTimer(0.0f)
    , m_chargePrepareTimer(0.0f)
    , m_chargePrepareDuration(1.5f)
    , m_maxChargeSpeed(10.0f)
    , m_chargeShakeTimer(0.0f)
    , m_AddSpeed(5.0f)
    , m_chargeDuration(3.0f)

    //突進後の傾きの変数たち
    , m_isChargeRecovery(false)
    , m_chargeRecoveryTimer(0.0f)
    , m_chargeRecoveryDuration(0.7f)
    , m_chargeLeanAngle(DirectX::XMConvertToRadians(-35.0f))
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

void ChargeEnemy::ChargeAttack()
{
    if (m_pPlayer == nullptr) return;

    // 突進終了後の硬直中
    if (m_isChargeRecovery)
    {
        UpdateChargeRecovery();
        return;
    }

    // 突進中
    if (m_isCharging)
    {
        UpdateCharge();
        return;
    }

    // チャージ準備中
    if (m_isPreparingCharge)
    {
        StartCharge();
        return;
    }

    const DirectX::XMFLOAT3 playerPos = m_pPlayer->GetPos();

    const float dx = playerPos.x - m_pos.x;
    const float dz = playerPos.z - m_pos.z;

    const float distanceSq = dx * dx + dz * dz;

    if (distanceSq <= m_chargeRange * m_chargeRange &&
        distanceSq > 0.0001f)
    {
        m_isPreparingCharge = true;

        m_chargePrepareTimer = 0.0f;
        m_chargeShakeTimer = 0.0f;

        StartCharge();
    }
}

// 突進前のチャージ処理
void ChargeEnemy::StartCharge()
{
    if (m_pPlayer == nullptr) return;

    const float dt = GameTime::DeltaTime();

    // チャージ時間を加算
    m_chargePrepareTimer += dt;

    // 震える時間を加算
    m_chargeShakeTimer += dt;

    // プレイヤーの位置を取得
    const DirectX::XMFLOAT3 playerPos = m_pPlayer->GetPos();

    float dx = playerPos.x - m_pos.x;
    float dz = playerPos.z - m_pos.z;

    const float length = sqrtf(dx * dx + dz * dz);

    if (length <= 0.0001f) return;

    // プレイヤーの方向を向く
    this->m_rotation.y = atan2f(dx, dz);

    // =========================
    // チャージ中の震え
    // =========================

    // チャージの進行率（0.0 ～ 1.0）
    float chargeRate = m_chargePrepareTimer / m_chargePrepareDuration;

    chargeRate = min(chargeRate, 1.0f);

    // チャージが進むほど震えが大きくなる
    const float shakePower = 0.02f + chargeRate * 0.10f;//0.02が最初に震えだす量徐々に増え最大0.10

    // チャージが進むほど震えが速くなる
    const float shakeSpeed = 25.0f + chargeRate * 40.0f;

    // 左右に震える
    this->m_rotation.z = sinf(m_chargeShakeTimer * shakeSpeed) * shakePower;

    // =========================
    // チャージ完了
    // =========================

    if (m_chargePrepareTimer >= m_chargePrepareDuration)
    {
        // 震えを元に戻す
        this->m_rotation.z = 0.0f;

        // プレイヤーの方向を保存
        m_chargeDirection =
        {
            dx / length,
            0.0f,
            dz / length
        };

        // チャージ準備終了
        m_isPreparingCharge = false;

        // 突進開始
        m_isCharging = true;

        // 突進時間を初期化
        m_chargeTimer = 0.0f;

        // 初速を設定
        m_moveSpeed = 2.0f;
    }
}
//チャージをして突進
void ChargeEnemy::UpdateCharge()
{
    const float dt = GameTime::DeltaTime();

    m_moveSpeed += m_AddSpeed * dt;//突進のスピード加算
    if (m_moveSpeed > m_maxChargeSpeed)//最大スピ―ドにしたらそれ以上いかない
        m_moveSpeed = m_maxChargeSpeed;

    this->m_rotation.y = atan2(m_chargeDirection.x, m_chargeDirection.z);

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

    if (hitWall)
    {
        m_pos.x = max(minX, min(nextX, maxX));
        m_pos.z = max(minZ, min(nextZ, maxZ));

        // 突進終了後の硬直へ
        StartChargeRecovery();

        return;
    }
    m_pos.x = nextX;
    m_pos.z = nextZ;

    m_chargeTimer += dt;
    if (m_chargeTimer >= m_chargeDuration)
    {
        // 突進終了後の硬直へ
        StartChargeRecovery();
    }
}

// 突進終了時
void ChargeEnemy::StartChargeRecovery()
{
    // 突進終了
    m_isCharging = false;

    // 硬直開始
    m_isChargeRecovery = true;

    // 時間を初期化
    m_chargeRecoveryTimer = 0.0f;

    // 移動速度を戻す
    m_moveSpeed = 2.0f;

    // チャージ時の揺れをリセット
    m_rotation.z = 0.0f;
}


// 突進終了後の硬直
void ChargeEnemy::UpdateChargeRecovery()
{
    const float dt = GameTime::DeltaTime();

    m_chargeRecoveryTimer += dt;

    const float timer = m_chargeRecoveryTimer;

    // 前に傾く時間
    const float leanTime = 0.15f;

    // 傾いた姿勢を維持する時間
    const float holdTime = 0.15f;

    // 元に戻る時間
    const float returnTime = 0.4f;

    // =========================
    // ① 前に傾く
    // =========================
    if (timer < leanTime)
    {
        float t = timer / leanTime;

        // 徐々に傾く
        this->m_rotation.x = -m_chargeLeanAngle * t;
    }

    // =========================
    // ② 傾いた状態を維持
    // =========================
    else if (timer < leanTime + holdTime)
    {
        this->m_rotation.x = -m_chargeLeanAngle;
    }

    // =========================
    // ③ ゆっくり元に戻る
    // =========================
    else if (timer < leanTime + holdTime + returnTime)
    {
        float t = (timer - leanTime - holdTime) / returnTime;

        // 滑らかに戻す
        t = t * t * (3.0f - 2.0f * t);

        this->m_rotation.x =-m_chargeLeanAngle * (1.0f - t);
    }

    // =========================
    // ④ 硬直終了
    // =========================
    else
    {
        ChargeEnemy::m_rotation.x = 0.0f;
        ChargeEnemy::m_rotation.z = 0.0f;

        m_isChargeRecovery = false;
        m_chargeRecoveryTimer = 0.0f;

        SetState(IDLE);
    }
}