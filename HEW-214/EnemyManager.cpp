#include "EnemyManager.h"
#include "BulletEnemy.h"
#include "BigEnemy.h"
#include "ChargeEnemy.h"
#include "Player.h"
#include <cmath>　//計算標準ライブラリ
#include <cstdlib>//乱数など
#include <chrono>
#include <cstdio>
#include <Windows.h>
#include "GameTime.h"
#include "Profiler.h"
#include "CollisionManager.h"
#include "Defines.h"
#include "Xinput.h"
#include <algorithm>

//コンストラクタ
EnemyManager::EnemyManager()
    : m_pEnemy{ nullptr }
    , m_pCamera(nullptr)
    , m_pWaveManager(nullptr)
    , m_DeadEnemyCount(0)
    , m_spawnTimer(0.0f)
{
}
//デストラクタ
EnemyManager::~EnemyManager()
{
    for (int i = 0; i < MAX_ENEMY; i++) {
        SAFE_DELETE(m_pEnemy[i]);
    }
}

//初期化
void EnemyManager::InitEnemyManager(Player* player)
{
    using StartupClock = std::chrono::steady_clock;
    const auto totalStart = StartupClock::now();

    struct EnemyModelAsset
    {
        std::shared_ptr<Model> model;
        Model::AnimeNo idle = Model::ANIME_NONE;
        Model::AnimeNo move = Model::ANIME_NONE;
    };
    EnemyModelAsset chargeSource;
    EnemyModelAsset bulletSource;
    EnemyModelAsset bigSource;
    int assetLoads = 0;
    int createdInstances = 0;
    int failedLoads = 0;
    double assetLoadMs = 0.0;
    double instanceCopyMs = 0.0;

    // Lazily import each enemy FBX and animation once per type.
    auto createInstance = [&](Enemy* enemy,
        EnemyModelAsset& asset,
        const char* path) -> bool
        {
            if (!asset.model)
            {
                const auto begin = StartupClock::now();
                asset.model = std::make_shared<Model>();
                if (!asset.model->Load(path))
                {
                    ++failedLoads;
                    asset.model.reset();
                    return false;
                }
                // Both idle and move use the same FBX in the baseline source.
                asset.idle = asset.model->AddAnimation("Assets/Animation/teki_gun_idle.fbx");
                asset.move = asset.idle;
                assetLoadMs += std::chrono::duration<double, std::milli>(
                    StartupClock::now() - begin).count();
                ++assetLoads;
            }

            const auto begin = StartupClock::now();
            const bool ok = enemy->LoadSharedEnemyModel(
                asset.model, asset.idle, asset.move);
            instanceCopyMs += std::chrono::duration<double, std::milli>(
                StartupClock::now() - begin).count();
            if (ok) ++createdInstances;
            else ++failedLoads;
            return ok;
        };

    m_pPlayer = player;
    //初期状態を設定
    for (int i = 0;i < MAX_ENEMY;i++)
    {
		//敵を作成 ここで各種敵の初期化とモデル読み込みを行う    
        if(i % 2 ) 
        {
            m_pEnemy[i] = new ChargeEnemy(this);
            m_pEnemy[i]->SetScale(0.10f, 0.10f, 0.10f);
            if (!createInstance(m_pEnemy[i], chargeSource, "Assets/Model/teki_tossin.fbx")) {
                SAFE_DELETE(m_pEnemy[i]);
                continue;
            }

        }
        else if (i % 5 ==0)
        {
            m_pEnemy[i] = new BulletEnemy(this);
            m_pEnemy[i]->SetScale(0.10f, 0.10f, 0.10f);
            if (!createInstance(m_pEnemy[i], bulletSource, "Assets/Model/teki_gun.fbx"))
            {
                SAFE_DELETE(m_pEnemy[i]);
                continue;
            }
        }
        else if(i % 8==0) {
            m_pEnemy[i] = new BigEnemy(this);
            m_pEnemy[i]->SetScale(0.20f, 0.20f, 0.20f);
            if (!createInstance(m_pEnemy[i], bigSource, "Assets/Model/teki kyodai idou.fbx"))
            {
                SAFE_DELETE(m_pEnemy[i]);
                continue;
            }
        }
      
         
        if (m_pEnemy[i] == nullptr) continue;
        m_pEnemy[i]->SetEnemyCamera(m_pCamera);
        //モデル読み込みは初期化時のみ
        m_pEnemy[i]->SetPlayerPos(m_pPlayer);
        m_pEnemy[i]->SetBulletPool(&m_BulletPool);
        m_pEnemy[i]->SetEnemyList(m_pEnemy, MAX_ENEMY);

        // 初期状態では非アクティブ
        m_pEnemy[i]->SetActive(false);
    }
    m_bullet = m_BulletPool.GetBullet();
    
    m_spawnHistory.clear();
    m_spawnTimer = SPAWN_INTERVAL;
    const auto spawnStart = StartupClock::now();
	SpawnInitialEnemies();  
    const auto totalEnd = StartupClock::now();

    const double spawnMs =
        std::chrono::duration<double, std::milli>(totalEnd - spawnStart).count();
    const double totalMs =
        std::chrono::duration<double, std::milli>(totalEnd - totalStart).count();

    char report[768] = {};
    sprintf_s(report, sizeof(report),
        "\n[Startup][EnemyManager] Init total: %.2f ms\n"
        "  Unique FBX + animations loaded: %d (%.2f ms)\n"
        "  Enemy model instances created: %d (%.2f ms)\n"
        "  SpawnInitialEnemies: %.2f ms\n"
        "  Model load/instance failures: %d\n",
        totalMs, assetLoads, assetLoadMs,
        createdInstances, instanceCopyMs, spawnMs, failedLoads);
    OutputDebugStringA(report);
}
//更新
void EnemyManager::UpdateEnemyManager()
{
    PROFILE_SCOPE("EnemyManager.Update");
    if (m_pPlayer == nullptr) return;
    // 敵の生成・削除・再利用
    UpdateEnemyPopulation();
    
    // 敵の更新
    for(int i = 0; i < MAX_ENEMY; i++)
    {

        Enemy* enemy = m_pEnemy[i];
        if (enemy == nullptr || !enemy->IsActive()) continue;
        enemy->Update();
	}
    

    m_BulletPool.Update();
    for (const auto& bullet : *m_bullet)
    {
        if (!bullet.IsActive())continue;
    }
}
//描画
void EnemyManager::DrawEnemyManager()
{
    PROFILE_SCOPE("DrawEnemyManager");
    const auto cameraPos = m_pCamera->GetPos();
    constexpr float DRAW_DISTANCE = 50.0f;
    constexpr float DRAW_DISTANCE_SQ = DRAW_DISTANCE * DRAW_DISTANCE;
    for (int i = 0; i < MAX_ENEMY; i++) {
        Enemy* enemy = m_pEnemy[i];
        if (enemy == nullptr|| !enemy->IsActive()) continue;
        const auto pos = enemy->GetPos();
        const float dx = pos.x - cameraPos.x;
        const float dz = pos.z - cameraPos.z;

        if (dx * dx + dz * dz > DRAW_DISTANCE_SQ)continue;

        enemy->Draw();
    }
    m_BulletPool.Draw();
}
//終了
void EnemyManager::UnInitEnemyManager()
{
    for (int i = 0; i < MAX_ENEMY; i++) {
        SAFE_DELETE(m_pEnemy[i]);
    }
    m_spawnHistory.clear();
    m_spawnTimer = 0.0f;
    m_pPlayer = nullptr;
}

/*----------------------*/
  /*敵、影の生成と倒された敵*/
/*----------------------*/
//敵の生成(敵全体)
void EnemyManager::CreateEnemy(int slot, float x, float z)
{
    if (slot < 0 || slot >= MAX_ENEMY) return;

    Enemy* enemy = m_pEnemy[slot];
    if (enemy == nullptr || enemy->IsActive())return;

    enemy->Reset();
    enemy->SetPos(x, 0.2f, z);

    enemy->SetActive(true);

    SpawnHistory history;
    history.x = x;
    history.z = z;
    history.remainingTime = SPAWN_HISTORY_TIME;
    m_spawnHistory.push_back(history);
}
//最初に生成する敵(初動)
void EnemyManager::SpawnInitialEnemies()
{
    if (m_pPlayer == nullptr)return;

    const int targetCount = (std::min)(INITIAL_ENEMY_COUNT, MAX_ENEMY);
    int spawnedCount = 0;

    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        if (spawnedCount >= targetCount)break;

        Enemy* enemy = m_pEnemy[i];

        if (enemy == nullptr || enemy->IsActive())continue;

        float x = 0.0f;
        float z = 0.0f;

        if (!FindSpawnPosition(x, z, true))
        {
            // 初期スポーン位置が見つからなかった場合はスキップ
            continue;
        }
        CreateEnemy(i, x, z);
        if (enemy->IsActive())
        {
            ++spawnedCount;
        }
    }
}
//敵の数、配置の管理
void EnemyManager::UpdateEnemyPopulation()
{
    

    if (m_pPlayer == nullptr)
        return;

    const float dt = GameTime::UnScaleDeltaTime();

    // =====================================
    // 1. スポーン履歴の更新
    // =====================================
    UpdateSpawnHistory(dt);

    const DirectX::XMFLOAT3 playerPos =
        m_pPlayer->GetPos();

    // =====================================
    // 2. 遠くにいる敵を非アクティブ化
    // =====================================
    constexpr float DESPAWN_DISTANCE = 35.0f;
    constexpr float DESPAWN_DISTANCE_SQ =
        DESPAWN_DISTANCE * DESPAWN_DISTANCE;

    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        Enemy* enemy = m_pEnemy[i];

        if (enemy == nullptr || !enemy->IsActive())
            continue;

        const DirectX::XMFLOAT3 pos = enemy->GetPos();

        const float dx = pos.x - playerPos.x;
        const float dz = pos.z - playerPos.z;

        const float distanceSq = dx * dx + dz * dz;

        // 近くの敵は消さない
        if (distanceSq <= DESPAWN_DISTANCE_SQ)
            continue;

        // カメラに見えている敵は消さない
        if (IsVisibleFromCamera(pos.x, pos.z))
            continue;

        // 十分遠く、画面外の敵だけ消す
        enemy->SetActive(false);
    }

    // =====================================
    // 3. 現在のアクティブな敵数
    // =====================================
    int activeCount = 0;

    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        Enemy* enemy = m_pEnemy[i];

        if (enemy != nullptr && enemy->IsActive())
        {
            ++activeCount;
        }
    }

    // =====================================
    // 4. 補充間隔の管理
    // =====================================
    m_spawnTimer += dt;

    if (m_spawnTimer < SPAWN_INTERVAL)
        return;

    // 満員中もタイマーを蓄積させない
    m_spawnTimer = 0.0f;

    // =====================================
    // 5. 最大数を超えないように補充
    // =====================================
    const int maxActive =
        (std::min)(MAX_ENEMY, MAX_ENEMY);

    int spawnBudget =
        (std::min)(
            SPAWN_COUNT_PER_TICK,
            maxActive - activeCount
            );

    if (spawnBudget <= 0)
        return;

    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        if (spawnBudget <= 0)
            break;

        Enemy* enemy = m_pEnemy[i];

        // 空きスロットだけ使用
        if (enemy == nullptr || enemy->IsActive())
            continue;

        float spawnX = 0.0f;
        float spawnZ = 0.0f;

        // 安全なスポーン位置を探す
        if (!FindSpawnPosition(spawnX, spawnZ))
        {
            // 今回は無理に生成しない
            break;
        }

        // オブジェクトプールから生成
        CreateEnemy(i, spawnX, spawnZ);

        if (enemy->IsActive())
        {
            ++activeCount;
            --spawnBudget;
        }
    }
}
//敵配列の取得
Enemy* const* EnemyManager::GetEnemies() const
{
    return m_pEnemy;
}
//影の生成
void EnemyManager::DrawShadow(
    const DirectX::XMFLOAT4X4& lightView,
    const DirectX::XMFLOAT4X4& lightProjection)
{
    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        Enemy* enemy = m_pEnemy[i];

        if (enemy == nullptr || !enemy->IsActive())
        {
            continue;
        }

        enemy->DrawShadow(lightView, lightProjection);
    }
}

//敵が死んだら
void EnemyManager::DeadEnemy()
{
    //コントローラーのバイブレーション
    XINPUT_VIBRATION vibration;
    ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));
    for (int i = 0; i < MAX_ENEMY; i++)
    {
        Enemy* enemy = m_pEnemy[i];
        if (enemy == nullptr || !enemy->IsActive()) continue;
        if (enemy->IsAlive()) continue;
        if (enemy->GetState() == Enemy::DEADEND)
        {
            enemy->SetActive(false);


            continue;
            delete m_pEnemy[i];
            m_pEnemy[i] = nullptr;
        }
        if (enemy->GetState() == Enemy::DEAD)continue;

        enemy->SetState(Enemy::DEAD);
    }
}
//死んだ敵のカウント
int EnemyManager::GetDeadEnemyCount() const
{
    return m_DeadEnemyCount;
}

/*----------------------*/
    /*カメラ処理*/
/*----------------------*/
//エネミーのカメラの設定
void EnemyManager::SetEnemyCamera(Camera* camera)
{
    m_pCamera = camera;
}

void EnemyManager::CheckTrajectoryAttack(const std::vector<DirectX::XMFLOAT3>& points)
{
	// 軌跡が2点未満なら判定しない
	if (points.size() < 2)
		return;

    // 軌跡から爆破距離
	const float explosionDistance = 2.0f;
	const float explosionDistanceSq = explosionDistance * explosionDistance;

	// 全ての敵に対して軌跡との距離を計算
	for (int i = 0; i < MAX_ENEMY; ++i)
	{
		Enemy* enemy = m_pEnemy[i];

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
                m_pPlayer->GetCombo()->AddCombo(1);
				break; // この敵はもう判定しない
			}
		}
	}
}

bool EnemyManager::IsVisibleFromCamera(float x, float z)
{
    // カメラが未設定なら安全のため生成させない
    if (m_pCamera == nullptr)
        return true;

    using namespace DirectX;

    const XMFLOAT4X4 viewMatrix =
        m_pCamera->GetViewMatrix(false);

    const XMFLOAT4X4 projectionMatrix =
        m_pCamera->GetProjectionMatrix(false);

    const XMMATRIX view =
        XMLoadFloat4x4(&viewMatrix);

    // 今のPerspectiveFovLHの投影係数
    const float projX = projectionMatrix._11;
    const float projY = projectionMatrix._22;

    if (projX <= 0.0f || projY <= 0.0f)
        return true;

    // 敵が現れる高さ
    const XMVECTOR worldPos =
        XMVectorSet(x, 0.2f, z, 1.0f);

    // ワールド座標 -> カメラ座標
    const XMVECTOR viewPos =
        XMVector3TransformCoord(worldPos, view);

    const float vx = XMVectorGetX(viewPos);
    const float vy = XMVectorGetY(viewPos);
    const float vz = XMVectorGetZ(viewPos);

    // 敵全体をある程度覆う保守的な半径
    // モデルの大きさに応じて調整する
    constexpr float ENEMY_BOUND_RADIUS = 1.5f;

    // カメラの背後に完全にある
    if (vz < -ENEMY_BOUND_RADIUS)
        return false;

    // カメラに非常に近い場合は生成禁止
    if (vz <= ENEMY_BOUND_RADIUS)
        return true;

    // 画面端に20%の安全領域を追加
    constexpr float SCREEN_MARGIN = 0.20f;

    // 奥行きと投影行列から画面の可視範囲を計算
    const float halfWidth =
        (vz + ENEMY_BOUND_RADIUS) / projX;

    const float halfHeight =
        (vz + ENEMY_BOUND_RADIUS) / projY;

    const float limitX =
        halfWidth * (1.0f + SCREEN_MARGIN) +
        ENEMY_BOUND_RADIUS;

    const float limitY =
        halfHeight * (1.0f + SCREEN_MARGIN) +
        ENEMY_BOUND_RADIUS;

    return
        std::fabs(vx) <= limitX &&
        std::fabs(vy) <= limitY;
}

/*----------------------*/
/*スポーンに関する処理*/
/*----------------------*/
//スポーン位置を探す
bool EnemyManager::FindSpawnPosition(float& x, float& z, bool isInitial)
{
    if (m_pPlayer == nullptr)
        return false;

    const DirectX::XMFLOAT3 playerPos =
        m_pPlayer->GetPos();

    // GROUND_SCALE がフィールドの一辺の長さで、中心が原点の場合
    constexpr float FIELD_HALF_SIZE = GROUND_SCALE * 0.9f;

    for (int retry = 0; retry < SPAWN_RETRY; ++retry)
    {
        float candidateX = 0.0f;
        float candidateZ = 0.0f;

        if (isInitial)
        {
            // 初期配置はプレイヤーの周囲から候補を選ぶ
            const float randomAngle =
                static_cast<float>(rand()) / RAND_MAX *
                DirectX::XM_2PI;

            const float randomRadius =
                static_cast<float>(rand()) / RAND_MAX;

            const float minR2 =
                INITIAL_SPAWN_MIN_RADIUS * INITIAL_SPAWN_MIN_RADIUS;

            const float maxR2 =
                INITIAL_SPAWN_MAX_RADIUS * INITIAL_SPAWN_MAX_RADIUS;

            const float radius = std::sqrt(
                minR2 + (maxR2 - minR2) * randomRadius
            );

            candidateX =
                playerPos.x + std::cos(randomAngle) * radius;

            candidateZ =
                playerPos.z + std::sin(randomAngle) * radius;
        }
        else
        {
            // 通常生成はフィールド内から候補を選ぶ
            const float randomX =
                static_cast<float>(rand()) / RAND_MAX;

            const float randomZ =
                static_cast<float>(rand()) / RAND_MAX;

            candidateX =
                -FIELD_HALF_SIZE + randomX * GROUND_SCALE;

            candidateZ =
                -FIELD_HALF_SIZE + randomZ * GROUND_SCALE;
        }

        if (!IsValidSpawnPosition(candidateX, candidateZ, isInitial))
            continue;

        x = candidateX;
        z = candidateZ;
        return true;
    }

    return false;
}
//有効なスポーン位置か(使用済みなら位置を変える)
bool EnemyManager::IsValidSpawnPosition(float x, float z, bool isInitial)
{
    if (m_pPlayer == nullptr)
        return false;

    const DirectX::XMFLOAT3 playerPos =
        m_pPlayer->GetPos();

    const float dx = x - playerPos.x;
    const float dz = z - playerPos.z;
    const float distanceSq = dx * dx + dz * dz;

    // プレイヤーから近すぎる場所には生成しない
    const float minDistance = isInitial
        ? INITIAL_SPAWN_MIN_RADIUS
        : SPAWN_MIN_DISTANCE;

    if (distanceSq < minDistance * minDistance)
        return false;

    // 初期配置だけ、プレイヤーからの最大距離も確認する
    if (isInitial &&
        distanceSq >
        INITIAL_SPAWN_MAX_RADIUS * INITIAL_SPAWN_MAX_RADIUS)
    {
        return false;
    }

    // GROUND_SCALE がフィールドの一辺の長さで、中心が原点の場合
    constexpr float FIELD_HALF_SIZE = GROUND_SCALE * 0.5f;

    // フィールドの外なら生成しない
    if (x < -FIELD_HALF_SIZE || x > FIELD_HALF_SIZE ||
        z < -FIELD_HALF_SIZE || z > FIELD_HALF_SIZE)
    {
        return false;
    }

    // 通常生成では、カメラに見えている位置を避ける
    if (!isInitial && IsVisibleFromCamera(x, z))
        return false;

    // 直近のスポーン位置との距離を確認
    for (const auto& history : m_spawnHistory)
    {
        const float hx = x - history.x;
        const float hz = z - history.z;

        if (hx * hx + hz * hz <
            SPAWN_HISTORY_DISTANCE * SPAWN_HISTORY_DISTANCE)
        {
            return false;
        }
    }

    // 既存敵との距離を確認
    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        Enemy* enemy = m_pEnemy[i];

        if (enemy == nullptr || !enemy->IsActive())
            continue;

        const DirectX::XMFLOAT3 pos = enemy->GetPos();

        const float ex = x - pos.x;
        const float ez = z - pos.z;

        if (ex * ex + ez * ez <
            MIN_ENEMY_DISTANCE * MIN_ENEMY_DISTANCE)
        {
            return false;
        }
    }

    return true;
}
//スポーンした敵の場所を保存
void EnemyManager::UpdateSpawnHistory(float dt)
{
    // 履歴の残り時間を減らす
    for (auto& history : m_spawnHistory)
    {
        history.remainingTime -= dt;
    }

    // 期限切れの履歴を削除
    m_spawnHistory.erase(
        std::remove_if(
            m_spawnHistory.begin(),
            m_spawnHistory.end(),
            [](const SpawnHistory& history)
            {
                return history.remainingTime <= 0.0f;
            }
        ),
        m_spawnHistory.end()
    );
}

/*----------------------*/
  /*バレットプール処理*/
/*----------------------*/
BulletPool* EnemyManager::GetBulletPool() {
    return &m_BulletPool;
}
std::array<Bullet, BulletPool::MAX_BULLETS>* EnemyManager::Getbullets()
{
    return m_bullet;
}


/*----------------------*/
    /*ウェーブ処理*
/*----------------------*/
//ウェーブの設定
void EnemyManager::SetWaveManager(WaveManager* waveManager)
{
    m_pWaveManager = waveManager;
}

