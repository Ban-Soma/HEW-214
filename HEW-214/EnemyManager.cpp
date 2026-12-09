#include "EnemyManager.h"
#include "BulletEnemy.h"
#include "BigEnemy.h"
#include "ChargeEnemy.h"
#include "Player.h"
#include <cmath>　//計算標準ライブラリ
#include <cstdlib>//乱数など
#include <chrono>
#include "GameTime.h"
#include "Profiler.h"
#include "CollisionManager.h"
#include "Xinput.h"
#include <algorithm>

EnemyManager::EnemyManager()
    :m_pEnemy{ nullptr }
    , m_pCamera(nullptr)
    , m_pWaveManager(nullptr)
    , m_DeadEnemyCount(0)
    , m_spawnTimer(0.0f)
{
}

//終了
EnemyManager::~EnemyManager()
{
    for (int i = 0; i < MAX_ENEMY; i++) {
        SAFE_DELETE(m_pEnemy[i]);
    }
}

//初期化
void EnemyManager::InitEnemyManager(Player* player)
{
    m_pPlayer = player;
    //初期状態を設定
    for (int i = 0;i < MAX_ENEMY;i++)
    {
		//敵を作成 ここで各種敵の初期化とモデル読み込みを行う
		//現在hすべての敵をBulletEnemyとして作成しているが、将来的に他の種類の敵を追加する場合は、ここで条件分岐して適切な敵クラスを生成することができる

    
        if(i % 10 == 0) //5の倍数のインデックスではBigEnemyを生成
        {
            m_pEnemy[i] = new BigEnemy(this);
            m_pEnemy[i]->SetScale(0.15f, 0.15f, 0.15f);
            if (!m_pEnemy[i]->LoadEnemyFbx("Assets/Model/teki_gun.fbx"))
            {
                SAFE_DELETE(m_pEnemy[i]);
                continue;
            }
        }
        else if (i % 3)
        {
            m_pEnemy[i] = new BulletEnemy(this);
            m_pEnemy[i]->SetScale(0.10f, 0.10f, 0.10f);
            if (!m_pEnemy[i]->LoadEnemyFbx("Assets/Model/teki_gun.fbx"))
            {
                SAFE_DELETE(m_pEnemy[i]);
                continue;
            }
        }
        else {
            m_pEnemy[i] = new ChargeEnemy(this);
            m_pEnemy[i]->SetScale(0.10f, 0.10f, 0.10f);
            if (!m_pEnemy[i]->LoadEnemyFbx("Assets/Model/teki_gun.fbx")) {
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
	SpawnInitialEnemies();  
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



bool EnemyManager::IsValidSpawnPosition(float x, float z,bool isInitial)
{
    if (m_pPlayer == nullptr)
        return false;

    const DirectX::XMFLOAT3 playerPos =
        m_pPlayer->GetPos();

    const float dx = x - playerPos.x;
    const float dz = z - playerPos.z;

    const float distanceSq = dx * dx + dz * dz;

    // 初期スポーンと通常スポーンで距離を切り替える
    const float minDistance = isInitial
        ? INITIAL_SPAWN_MIN_RADIUS
        : SPAWN_MIN_DISTANCE;

    const float maxDistance = isInitial
        ? INITIAL_SPAWN_MAX_RADIUS
        : SPAWN_MAX_DISTANCE;

    if (distanceSq < minDistance * minDistance)
        return false;

    if (distanceSq > maxDistance * maxDistance)
        return false;

    // 通常スポーンだけ画面外判定を行う
    // 初期配置はゲーム画面が表示される前に行う
    if (!isInitial && IsVisibleFromCamera(x, z))
        return false;

    // 直近のスポーン位置との距離
    for (const auto& history : m_spawnHistory)
    {
        const float hx = x - history.x;
        const float hz = z - history.z;

        if (hx * hx + hz * hz <
            SPAWN_HISTORY_DISTANCE *
            SPAWN_HISTORY_DISTANCE)
        {
            return false;
        }
    }

    // 既存敵との距離
    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        Enemy* enemy = m_pEnemy[i];

        if (enemy == nullptr || !enemy->IsActive())
            continue;

        const DirectX::XMFLOAT3 pos = enemy->GetPos();

        const float ex = x - pos.x;
        const float ez = z - pos.z;

        if (ex * ex + ez * ez <
            MIN_ENEMY_DISTANCE *
            MIN_ENEMY_DISTANCE)
        {
            return false;
        }
    }

    return true;
}


//敵の生成
void EnemyManager::CreateEnemy(int slot, float x,float z)
{
    if (slot < 0 || slot >= MAX_ENEMY) return;
    
    Enemy* enemy = m_pEnemy[slot];
    if (enemy == nullptr||enemy->IsActive())return;
    
    enemy->Reset();
    enemy->SetPos(x, 0.2f, z);
    
    enemy->SetActive(true);

    SpawnHistory history;
    history.x = x;
    history.z = z;
    history.remainingTime = SPAWN_HISTORY_TIME;
	m_spawnHistory.push_back(history);
}

void EnemyManager::SpawnInitialEnemies()
{
    if (m_pPlayer == nullptr)return;

	const int targetCount = (std::min)(INITIAL_ENEMY_COUNT, MAX_ENEMY);
	int spawnedCount = 0;

    for (int i = 0;i < MAX_ENEMY;++i)
    {
        if (spawnedCount >= targetCount)break;

		Enemy* enemy = m_pEnemy[i];

		if (enemy == nullptr || enemy->IsActive())continue;

        float x = 0.0f;
        float z = 0.0f;

        if(!FindSpawnPosition(x, z, true))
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
    PROFILE_SCOPE("EnemyPopulation");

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

//エネミーのカメラ
void EnemyManager::SetEnemyCamera(Camera* camera)
{
    m_pCamera = camera;
}
//敵が死んだら
void EnemyManager::DeadEnemy()
{
    const int combonum = 1; //コンボの加算
    const float dishSpeed = 0.3f;//どれだけ距離が延びるか


    //コントローラーのバイブレーション
    XINPUT_VIBRATION vibration;
    ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));
    for(int i=0; i<MAX_ENEMY; i++)
    {
		Enemy* enemy = m_pEnemy[i];
		if (enemy == nullptr||!enemy->IsActive()) continue;
		if (enemy->IsAlive()) continue;
        if (enemy->GetState() == Enemy::DEADEND)
        {
            enemy->SetActive(false);


            continue;
            delete m_pEnemy[i];
            m_pEnemy[i] = nullptr;
        }
        if(enemy->GetState()==Enemy::DEAD)continue;
        
        enemy->SetState(Enemy::DEAD);
	}
}

int EnemyManager::GetDeadEnemyCount() const
{
    return m_DeadEnemyCount;
}

void EnemyManager::SetWaveManager(WaveManager* waveManager)
{
	m_pWaveManager = waveManager;
}

BulletPool* EnemyManager::GetBulletPool(){
    return &m_BulletPool;
}

std::array<Bullet, BulletPool::MAX_BULLETS>* EnemyManager::Getbullets()
{
    return m_bullet;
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



bool EnemyManager::FindSpawnPosition(float& x, float& z,bool isInitial)
{
    if (m_pPlayer == nullptr)
        return false;

    const DirectX::XMFLOAT3 playerPos =
        m_pPlayer->GetPos();

    const float minDistance = isInitial
        ? INITIAL_SPAWN_MIN_RADIUS
        : SPAWN_MIN_DISTANCE;

    const float maxDistance = isInitial
        ? INITIAL_SPAWN_MAX_RADIUS
        : SPAWN_MAX_DISTANCE;

    const float minR2 = minDistance * minDistance;
    const float maxR2 = maxDistance * maxDistance;

    for (int retry = 0; retry < SPAWN_RETRY; ++retry)
    {
        const float randomAngle =
            static_cast<float>(rand()) / RAND_MAX;

        const float randomRadius =
            static_cast<float>(rand()) / RAND_MAX;

        const float angle =
            randomAngle * DirectX::XM_2PI;

        const float radius = std::sqrt(
            minR2 + (maxR2 - minR2) * randomRadius
        );

        const float candidateX =
            playerPos.x + std::cos(angle) * radius;

        const float candidateZ =
            playerPos.z + std::sin(angle) * radius;

        if (!IsValidSpawnPosition(
            candidateX, candidateZ, isInitial))
        {
            continue;
        }

        x = candidateX;
        z = candidateZ;

        return true;
    }

    return false;
}
