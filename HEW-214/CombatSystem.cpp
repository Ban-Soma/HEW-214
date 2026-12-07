#include "CombatSystem.h"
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

CombatSystem::CombatSystem()
{
	m_ShockwaveManager.Init();
	m_ElectricEffectManager.Init();
	m_pWaveManager = nullptr;
}
CombatSystem::~CombatSystem()
{
	m_ShockwaveManager.Uninit();
	m_ElectricEffectManager.Uninit();
    SAFE_DELETE(m_pWaveManager);
    
}
void CombatSystem::Update(Player& player, EnemyManager& enemyManager) 
{
    m_ShockwaveManager.Update();
    m_ElectricEffectManager.Update(GameTime::UnScaleDeltaTime());

    // ダッシュ中ではない場合
    if (player.IsDashing() && m_lastDashId != player.GetDashId())
    {
        m_lastDashId = player.GetDashId();
        m_dashHitEnemies.clear();
    }


    // =========================================
    // 1フレーム内の連続壁反射
    // =========================================
    constexpr float WALL_REFLECT_BONUS = 2.5f;
    constexpr int MAX_REFLECTIONS_PER_FRAME = 6;
    constexpr float EPSILON = 0.0001f;

    // 最初にPlayerが計算した移動予定
    const auto firstStart = player.GetDashStepStart();
    const auto firstEnd = player.GetDashStepEnd();

    const float firstDx = firstEnd.x - firstStart.x;
    const float firstDz = firstEnd.z - firstStart.z;

    // このフレームで移動できる残り距離
    float frameRemaining = sqrtf(
        firstDx * firstDx + firstDz * firstDz
    );

    int reflectionCount = 0;
    bool firstSegment = true;
    bool requestedSlow = false;

    WallManager* wallManager = player.GetWallManager();
    Enemy* const* enemies = enemyManager.GetEnemies();

    // フレーム内の移動距離が残っている間、繰り返す
    while (frameRemaining > EPSILON &&
        player.IsDashing() &&
        player.GetDashRemaining() > EPSILON)
    {
        // 2回目以降は反射方向から移動予定を作り直す
        if (!firstSegment)
        {
            player.PrepareDashSegment(frameRemaining);
        }

        firstSegment = false;

        if (!player.HasDashStep())
            break;

        const auto start = player.GetDashStepStart();
        const auto end = player.GetDashStepEnd();

        const float dx = end.x - start.x;
        const float dz = end.z - start.z;

        const float segmentDistance = sqrtf(
            dx * dx + dz * dz
        );

        if (segmentDistance <= EPSILON)
            break;

        // =====================================
        // 壁との衝突判定
        // =====================================
        WallManager::WallHit wallHit = {};
        bool hitWall = false;

        if (wallManager != nullptr)
        {
            hitWall = wallManager->SweepCircleXZ(
                start,
                end,
                PLAYER_COLLISION,
                wallHit
            );
        }

        const float wallT = hitWall ? wallHit.t : 1.0f;

        // =====================================
        // 敵との衝突判定
        // =====================================
        struct EnemyHit
        {
            Enemy* enemy;
            float t;
        };

        std::vector<EnemyHit> enemyHits;
        enemyHits.reserve(MAX_ENEMY);

        for (int i = 0; i < MAX_ENEMY; ++i)
        {
            Enemy* enemy = enemies[i];

            if (enemy == nullptr ||
                !enemy->IsActive() ||
                !enemy->IsAlive())
                continue;

            // 1ダッシュ1ヒット
            if (m_dashHitEnemies.find(enemy) !=
                m_dashHitEnemies.end())
                continue;

            float hitT = 0.0f;

            if (!CollisionManager::CheckSwapCricle(
                start,
                end,
                PLAYER_COLLISION,
                enemy->GetPos(),
                ENEMY_COLLISON,
                hitT))
                continue;

            // 壁より奥の敵は無視する
            if (hitWall && hitT >= wallT - 0.00001f)
                continue;

            enemyHits.push_back({ enemy, hitT });
        }

        // 移動開始地点に近い順に並べる
        std::sort(
            enemyHits.begin(),
            enemyHits.end(),
            [](const EnemyHit& a, const EnemyHit& b)
            {
                return a.t < b.t;
            }
        );

        // =====================================
        // 敵へのダメージ・撃破演出
        // =====================================
        for (const EnemyHit& hit : enemyHits)
        {
            Enemy* hitEnemy = hit.enemy;

            if (!hitEnemy->IsActive() ||
                !hitEnemy->IsAlive())
                continue;

            // 命中履歴へ登録
            if (!m_dashHitEnemies.insert(hitEnemy).second)
                continue;

            hitEnemy->TakeDamage(1);

            if (!hitEnemy->IsAlive() ||
                !hitEnemy->IsActive())
            {
                player.GetEnergy()->OnEnemyKilled();
                m_pWaveManager->AddDeadEnemyCount();
                if (m_pElectricLights)
                {
                    DirectX::XMFLOAT3 pos =
                        hitEnemy->GetPos();

                    pos.y = 1.5f;

                    m_pElectricLights->SpawnFlash(
                        pos,
                        50.0f,
                        300.0f,
                        0.40f
                    );
                }

                m_ShockwaveManager.Spawn(hitEnemy->GetPos());

                DirectX::XMFLOAT3 pos =hitEnemy->GetPos();

                LightningSettings settings;

                settings.width = 0.007f;
                settings.jitter = 0.06f;
                settings.segments = 12;
                settings.lifetime = 0.15f;
                settings.refreshInterval = 0.035f;
                settings.branchProbability = 0.25f;
                settings.branchLength = 0.30f;
                settings.maxBranches = 6;

                pos.y = 0.5f;

                //雷エフェクト発生のタイミングに合わせて撃破音の再生
                g_sound.PlaySe(SeCue::Kaminari);
                m_ElectricEffectManager.SpawnRadial(
                    pos, 9, 0.7f, 2.8f, settings
                );
                
                GameTime::Killslow();
				m_pCamera->StartShake(0.15f, 0.25f);
            }
        }

        // =====================================
        // 移動位置を確定
        // =====================================
        const float t = hitWall ? wallHit.t : 1.0f;

        const float traveled = segmentDistance * t;

        player.CommitDashStep(t);

        // このフレームの移動可能距離を消費
        frameRemaining = (std::max)(
            0.0f,
            frameRemaining - traveled
            );

        // 壁に当たらなければ移動終了
        if (!hitWall)
            break;

        // 衝突地点から全く移動できない場合は
        // 無限反射や距離の無限増加を防ぐ
        if (traveled <= EPSILON)
            break;

        // =====================================
        // 壁反射処理
        // =====================================
        player.ReflectDash(wallHit.normal);

        // 反射するたびにダッシュ残距離を延長
        player.AddDashDistance(WALL_REFLECT_BONUS);

        // 反射後のスロー復帰フェーズを開始
        GameTime::OnWallReflection();
        ++reflectionCount;

        // 1フレームの最大反射回数
        if (reflectionCount >= MAX_REFLECTIONS_PER_FRAME)
            break;

        // ここでwhileの先頭に戻る
        // 反射後の方向で残り距離を移動する
    }

    // ダッシュ終了判定
    player.FinalizeDashStep();

}

void CombatSystem::Draw(Camera* camera,BloomEffect* bloom)
{
	m_ShockwaveManager.Draw(camera,bloom);
	m_ElectricEffectManager.Draw(camera->GetPos(), camera->GetViewMatrix(), camera->GetProjectionMatrix());
}
void CombatSystem::SetWaveManager(WaveManager* manager)
{
    m_pWaveManager = manager;
}