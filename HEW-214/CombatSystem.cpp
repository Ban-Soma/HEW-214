#include "CombatSystem.h"
#include "ResultData.h"
#include "CollisionManager.h"
#include "Player.h"
#include "Enemy.h"
#include "EnemyManager.h"
#include "GameTime.h"
#include "BloomEffect.h"
#include "ElectricLightManager.h"
#include "BulletPool.h"
#include "WallManager.h"
#include <algorithm>
#include <vector>
#include <utility>
#include <cmath>
#include "SoundManager.h"
#include "Defines.h"
#include "EffekseerManager.h"
#include "Profiler.h"

namespace { constexpr bool LIMIT_KILL_VISUALS = true; }
CombatSystem::CombatSystem()
    :m_pPlayer(nullptr)
    ,m_pEnemyManager(nullptr)
{
	m_ShockwaveManager.Init();
	m_ElectricEffectManager.Init();
	m_pWaveManager = nullptr;
    
}
CombatSystem::~CombatSystem()
{
	m_ShockwaveManager.Uninit();
	m_ElectricEffectManager.Uninit();
    
}
void CombatSystem::Register(Player* player, EnemyManager* enemyManager)
{
    m_pPlayer = player;
    m_pEnemyManager = enemyManager;
}
void CombatSystem::SetEffekseerManager(
    EffekseerManager* manager)
{
    m_pEffekseer = manager;
}
void CombatSystem::Update()
{
    
    const float dt = GameTime::UnScaleDeltaTime();
    m_ShockwaveManager.Update();
    { PROFILE_SCOPE("Combat.Electric.Update"); m_ElectricEffectManager.Update(dt); }
    if (m_damageCooldown > 0.0f)
    {
        m_damageCooldown = (std::max)(0.0f,m_damageCooldown - dt);
    }
    if (m_pPlayer->IsDashing())
    {
        if (m_lastDashId != m_pPlayer->GetDashId())
        {
            m_lastDashId = m_pPlayer->GetDashId();
            m_dashHitEnemies.clear();
        }

        UpdateDashCombat();
        return;
    }
    
    UpdateNormalCombat();
   
}

void CombatSystem::UpdateDashCombat()
{
    // 移動予定がない場合
    if (!m_pPlayer->HasDashStep())
    {
        m_pPlayer->FinalizeDashStep();
        return;
    }

    const auto firstStart = m_pPlayer->GetDashStepStart();
    const auto firstEnd = m_pPlayer->GetDashStepEnd();

    const float firstDx = firstEnd.x - firstStart.x;
    const float firstDz = firstEnd.z - firstStart.z;

    float frameRemaining = sqrtf(firstDx * firstDx + firstDz * firstDz);

    WallManager* wallManager = m_pPlayer->GetWallManager();

    int reflectionCount = 0;
    bool firstSegment = true;

    while (frameRemaining > EPSILON &&m_pPlayer->IsDashing() &&m_pPlayer->GetDashRemaining() > EPSILON)
    {
        // 反射後は新しい移動方向で計算
        if (!firstSegment)
        {
            m_pPlayer->PrepareDashSegment(frameRemaining);
        }

        firstSegment = false;

        if (!m_pPlayer->HasDashStep())
            break;

        const auto start = m_pPlayer->GetDashStepStart();
        const auto end = m_pPlayer->GetDashStepEnd();

        const float dx = end.x - start.x;
        const float dz = end.z - start.z;

        const float segmentDistance =sqrtf(dx * dx + dz * dz);

        if (segmentDistance <= EPSILON)
            break;

        // 壁との衝突
        WallManager::WallHit wallHit = {};
        bool hitWall = false;

        if (wallManager != nullptr)
        {
            hitWall = wallManager->SweepCircleXZ(start,end,PLAYER_COLLISION,wallHit);
        }

        const float wallT = hitWall ? wallHit.t : 1.0f;

        // 敵への攻撃判定
        ProcessDashEnemyHits(start,end,hitWall,wallT);

        // 移動を確定
        const float t = hitWall ? wallHit.t : 1.0f;

        const float traveled = segmentDistance * t;

        m_pPlayer->CommitDashStep(t);

        frameRemaining = (std::max)(0.0f,frameRemaining - traveled);

        // 壁に当たっていなければ終了
        if (!hitWall)
            break;

        // 無限反射防止
        if (traveled <= EPSILON)
            break;

        // 壁反射
        m_pPlayer->ReflectDash(wallHit.normal);

        // 反射時のエフェクト
        SpawnWallReflectionEffect(
            wallHit.position,
            wallHit.normal
        );
        // 反射ボーナス
        m_pPlayer->AddDashDistance(WALL_REFLECT_BONUS);

        // スロー処理
        GameTime::OnWallReflection();

        ++reflectionCount;

        if (reflectionCount >= MAX_REFLECTIONS_PER_FRAME)
            break;
    }

    m_pPlayer->FinalizeDashStep();
}

void CombatSystem::ProcessDashEnemyHits(const DirectX::XMFLOAT3& start,const DirectX::XMFLOAT3& end,bool hitWall,float wallT)
{
    struct EnemyHit
    {
        Enemy* enemy;
        float t;
    };

    Enemy* const* enemies = m_pEnemyManager->GetEnemies();

    std::vector<EnemyHit> enemyHits;
    enemyHits.reserve(MAX_ENEMY);

    // =====================================
    // 1. 命中候補を探す
    // =====================================
    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        Enemy* enemy = enemies[i];

        if (enemy == nullptr ||!enemy->IsActive() ||!enemy->IsAlive())
        {
            continue;
        }

        // 同じダッシュで命中済み
        if (m_dashHitEnemies.find(enemy) !=m_dashHitEnemies.end())
        {
            continue;
        }

        float hitT = 0.0f;

        if (!CollisionManager::CheckSwapCricle(start,end,PLAYER_COLLISION,enemy->GetPos(),ENEMY_COLLISON*enemy->GetColision(), hitT))
        {
            continue;
        }

        // 壁の向こうの敵は攻撃しない
        if (hitWall && hitT >= wallT - 0.00001f)
            continue;

        enemyHits.push_back({ enemy, hitT });
    }

    // =====================================
    // 2. 命中位置が近い順にソート
    // =====================================
    std::sort(enemyHits.begin(),enemyHits.end(),[](const EnemyHit& a, const EnemyHit& b)
        {
            return a.t < b.t;
        }
    );

    // =====================================
    // 3. 敵にダメージを与える
    // =====================================
    for (const EnemyHit& hit : enemyHits)
    {
        Enemy* enemy = hit.enemy;

        if (!enemy->IsActive() || !enemy->IsAlive())
            continue;

        // 1回のダッシュで同じ敵を複数回攻撃しない
        if (!m_dashHitEnemies.insert(enemy).second)
            continue;

        enemy->TakeDamage(1);

        // 今回の攻撃で死亡した場合
        if (!enemy->IsAlive() || !enemy->IsActive())
        {
            OnEnemyKilled(enemy);
        }
    }
}
void CombatSystem::CheckTrajectoryAttack(const std::vector<DirectX::XMFLOAT3>& points)
{
    // 軌跡が2点未満なら判定しない
    if (points.size() < 2)
        return;

    Enemy* const* enemies = m_pEnemyManager->GetEnemies();
    // 軌跡から爆破距離
    const float explosionDistance = 3.0f;
    const float explosionDistanceSq = explosionDistance * explosionDistance;

    // 全ての敵に対して軌跡との距離を計算
    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        auto* enemy = enemies[i];

        if (enemy == nullptr || !enemy->IsActive())
            continue;

        const DirectX::XMFLOAT3 enemyPos = enemy->GetPos();

        // 全ての軌跡の線分に対して距離を計算
        for (size_t j = 0; j < points.size() - 1; j++)
        {
            const auto& start = points[j];
            const auto& end = points[j + 1];

            float dx = end.x - start.x;
            float dz = end.z - start.z;

            float lengthSq = dx * dx + dz * dz;

            float t = 0.0f;

            if (lengthSq > 1e-4f)
            {
                t = ((enemyPos.x - start.x) * dx +
                    (enemyPos.z - start.z) * dz) / lengthSq;

            }

            // 線分の範囲内に宣言
            t = (std::max)(0.0f, (std::min)(1.0f, t));

            // 最近接点の座標
            const float closestX = start.x + t * dx;
            const float closestZ = start.z + t * dz;

            float distX = enemyPos.x - closestX;
            float distZ = enemyPos.z - closestZ;

            float distanceSq = distX * distX + distZ * distZ;

            // 敵の半径以内なら攻撃判定
            if (distanceSq <= explosionDistanceSq)
            {
                // 敵にダメージを与える
                enemy->TakeDamage(1);
                // 今回の攻撃で死亡した場合
                if (!enemy->IsAlive() || !enemy->IsActive())
                {
                    OnEnemyKilled(enemy);
                }
                break; // この敵はもう判定しない
            }
        }
    }
}

void CombatSystem::CheckTrajectoryExplosion(const DirectX::XMFLOAT3& pos, std::vector<Enemy*>& hitEnemies)
{
    
    if (m_pEnemyManager == nullptr)
    {
        return;
    }

    Enemy* const* enemies = m_pEnemyManager->GetEnemies();
    // 軌跡から爆破距離
    const float explosionDistance = 1.0f;
    const float explosionDistanceSq = explosionDistance * explosionDistance;

    // 全ての敵に対して軌跡との距離を計算
    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        auto* enemy = enemies[i];

        if (enemy == nullptr || !enemy->IsActive() || !enemy->IsAlive())
            continue;

       

       // この爆破にすでに巻き込まれていたらスキップ
        if (std::find(
            hitEnemies.begin(),
            hitEnemies.end(),
            enemy) != hitEnemies.end())
        {
            continue;
        }

        // 敵の座標
        const DirectX::XMFLOAT3 enemyPos = enemy->GetPos();

        // 爆発位置との距離計算
        const float dx = enemyPos.x - pos.x;
        const float dz = enemyPos.z - pos.z;

        const float distanceSq = dx * dx + dz * dz;

        // 攻撃範囲外ならスキップ
        if (distanceSq > explosionDistanceSq)
        {
            continue;
        }

        // 攻撃済みとして登録
        hitEnemies.push_back(enemy);

        // ダメージ
        enemy->TakeDamage(1);

        // 今回の攻撃で死亡した場合
        if (!enemy->IsAlive() || !enemy->IsActive())
        {
            OnEnemyKilled(enemy);
        }
       

    }






}


void CombatSystem::OnEnemyKilled(Enemy* enemy)
{
    
    if (enemy == nullptr)
        return;

    const DirectX::XMFLOAT3 enemyPos =enemy->GetPos();
    
    ResultData& result = ResultStorage::Get();
    ++result.killCount;

    m_pPlayer->GetCombo()->AddCombo(1);
    const int combo = m_pPlayer->GetCombo()->GetCombo();
    result.maxCombo = (std::max)(result.maxCombo, combo);
    

    const int effectTier = (combo >= 20) ? 3 :
        (combo >= 10) ? 2 :
        (combo >= 5) ? 1 : 0;

    // エネルギー回復
    m_pPlayer->GetEnergy()->OnEnemyKilled();

    // フィーバーゲージ加算
    m_pPlayer->GetFever()->OnEnemyKilled();

    // Waveの撃破数を加算
    if (m_pWaveManager != nullptr)
    {
        m_pWaveManager->AddDeadEnemyCount();
    }

    // 電撃ライト
    PROFILE_SCOPE("Combat.KillVFX");
    const int visualIndex = m_killBudget.NextKill();
    const bool full = !LIMIT_KILL_VISUALS || visualIndex < KillVisualBudget::MaxFullEffects;
    if (full && m_pElectricLights != nullptr)
    {
        DirectX::XMFLOAT3 lightPos = enemyPos;
        lightPos.y = 1.5f;

        
        const float flashRadius = 50.0f + 5.0f * effectTier;
        const float flashIntensity = 300.0f + 30.0f * effectTier;
        m_pElectricLights->SpawnFlash(lightPos, flashRadius, flashIntensity, 0.4f);
    }

    // 衝撃波
    if (full) m_ShockwaveManager.Spawn(enemyPos);

    // 雷エフェクト
    LightningSettings settings;

    settings.width = 0.035f + 0.006f * effectTier;
    settings.jitter = 0.20f + 0.01f*effectTier;
    settings.segments = 12;
    settings.lifetime = 0.30f;
    settings.refreshInterval = 1.0f/24.0f;
    settings.branchProbability = 0.22f+0.03f*effectTier;
    settings.branchLength = 0.38f;
    settings.maxBranches = 3;
    if (LIMIT_KILL_VISUALS && visualIndex > 0)
    {
        settings.segments = 8;
        settings.maxBranches = 2;
    }

    DirectX::XMFLOAT3 effectPos = enemyPos;
    effectPos.y = 0.5f;

    // 撃破音
    if (!LIMIT_KILL_VISUALS || visualIndex < KillVisualBudget::MaxSounds)
        g_sound.PlaySe(SeCue::Kaminari);

    int arcCount = 8 + 2 * effectTier;
    if (LIMIT_KILL_VISUALS)
        arcCount = m_killBudget.AllowedArcs(arcCount,
            static_cast<int>(m_ElectricEffectManager.ActiveCount()));
    const float arcRadius = 3.4f + 0.3f * effectTier;
    if (arcCount > 0)
        m_killBudget.RecordArcs(m_ElectricEffectManager.SpawnRadial(
            effectPos, arcCount, 0.7f, arcRadius, settings));
    

    // 撃破時のスロー
    GameTime::Killslow();
    // カメラシェイク
    if (full && m_pCamera != nullptr)
    {
             const float shakeStrength = 0.5f + 0.25f * effectTier;
        m_pCamera->StartShake(shakeStrength, 0.12f);
    }
    //エフェクト
    if (m_pEffekseer != nullptr)
    {
        DirectX::XMFLOAT3 effectPos = enemyPos;
        effectPos.y += 0.5f;

        m_pEffekseer->PlayEnemyDeathEffect(effectPos,1.0f,1.0f);
    }
}
void CombatSystem::UpdateNormalCombat()
{
    // HPが0以下なら被弾判定を行わない

    // フィーバー中は被弾判定を行わない
    if (m_pPlayer->IsFever())
        return;
    
    // 無敵時間中は被弾しない
    if (m_damageCooldown > 0.0f)
        return;

    // 敵との接触判定
    if (CheckEnemyCollision())
        return;

    // 弾との接触判定
    CheckBulletCollision();
}

bool CombatSystem::CheckEnemyCollision()
{
    Enemy* const* enemies = m_pEnemyManager->GetEnemies();

    const auto playerPos = m_pPlayer->GetPos();

    const float collisionRadius =PLAYER_COLLISION + ENEMY_COLLISON;

    const float radiusSq =collisionRadius * collisionRadius;

    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        Enemy* enemy = enemies[i];

        if (enemy == nullptr ||!enemy->IsActive() ||!enemy->IsAlive())
        {
            continue;
        }

        const auto enemyPos = enemy->GetPos();

        const float dx = playerPos.x - enemyPos.x;
        const float dz = playerPos.z - enemyPos.z;

        const float distanceSq = dx * dx + dz * dz;

        if (distanceSq > radiusSq)
            continue;

        // ここでプレイヤーの被弾処理を呼ぶ
        
        // ※実際のダメージAPIに合わせて接続する
        m_pPlayer->TakeDamage(1);
        m_damageCooldown = DAMAGE_INVINCIBLE_TIME;
        return true;
    }
    return false;
}
bool CombatSystem::CheckBulletCollision()
{
    auto* bullets = m_pEnemyManager->Getbullets();

    if (bullets == nullptr)
        return false;
    const DirectX::XMFLOAT3 playerPos =m_pPlayer->GetPos();

    // 弾の衝突半径
    // BULLET_SCALEを仮の半径として使用
    const float bulletRadius = BULLET_SCALE;

    const float collisionRadius =PLAYER_COLLISION + bulletRadius;

    const float radiusSq =collisionRadius * collisionRadius;
    for (auto& bullet : *bullets)
    {
        if (!bullet.IsActive())
            continue;

        const DirectX::XMFLOAT3 bulletPos =bullet.GetPos();

        const float dx = playerPos.x - bulletPos.x;
        const float dz = playerPos.z - bulletPos.z;

        const float distanceSq =dx * dx + dz * dz;

        if (distanceSq > radiusSq)
            continue;

        // プレイヤーへダメージ
        m_pPlayer->TakeDamage(1);

        // 命中した弾を消す
        bullet.SetActive(false);

        // 被弾後の無敵時間を開始
        m_damageCooldown = DAMAGE_INVINCIBLE_TIME;

        return true;
    }

    return false;
}
void CombatSystem::SpawnWallReflectionEffect(
    const DirectX::XMFLOAT3& hitPosition,
    const DirectX::XMFLOAT3& hitNormal)
{
    DirectX::XMFLOAT3 effectPos = hitPosition;

    // プレイヤー中心から壁表面へ補正
    effectPos.x -= hitNormal.x * PLAYER_COLLISION;
    effectPos.z -= hitNormal.z * PLAYER_COLLISION;
    effectPos.y = 1.0f;

    LightningSettings settings = {};

    settings.width = 0.012f;
    settings.jitter = 0.08f;
    settings.segments = 12;
    settings.lifetime = 0.15f;
    settings.refreshInterval = 0.025f;
    settings.branchProbability = 0.35f;
    settings.branchLength = 0.35f;
    settings.maxBranches = 8;

    m_ElectricEffectManager.SpawnRadial(
        effectPos,
        12,
        0.3f,
        1.8f,
        settings
    );

    // 電撃ライト
    if (m_pElectricLights)
    {
        m_pElectricLights->SpawnFlash(
            effectPos,
            30.0f,
            150.0f,
            0.15f
        );
    }
}

void CombatSystem::Draw(Camera* camera,BloomEffect* bloom)
{
    
    { PROFILE_SCOPE("Combat.Shockwave.Draw"); m_ShockwaveManager.Draw(camera,bloom); }
    { PROFILE_SCOPE("Combat.Electric.Draw");
        m_ElectricEffectManager.Draw(camera->GetPos(), camera->GetViewMatrix(), camera->GetProjectionMatrix());
    }
}
void CombatSystem::SetWaveManager(WaveManager* manager)
{
    m_pWaveManager = manager;
}