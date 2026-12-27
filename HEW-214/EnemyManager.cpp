#include "EnemyManager.h"
#include "WaveManager.h"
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
#include "Geometory.h"
#include "ElectricVisual.h"
#include "CollisionManager.h"
#include "Defines.h"
#include "BulletModelShared.h"
#include "Xinput.h"
#include <algorithm>
namespace {
    const int MAX_ChargeEnemy_SLOT = 50;
    const int MAX_BulletEnemy_SLOT = 80;
}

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

    if (!InitializeBulletModel("Assets/Model/bullet.fbx"))
        OutputDebugStringA("[Bullet] FBX load failed. Using debug boxes.\n");

    m_pPlayer = player;
    //初期状態を設定
    for (int i = 0;i < MAX_ENEMY;i++)
    {
		//敵を作成 ここで各種敵の初期化とモデル読み込みを行う    
        if(i <= MAX_ChargeEnemy_SLOT) 
        {
            m_pEnemy[i] = new ChargeEnemy(this);
            m_pEnemy[i]->SetScale(0.10f, 0.10f, 0.10f);
            if (!createInstance(m_pEnemy[i], chargeSource, "Assets/Model/teki_tossin.fbx")) {
                SAFE_DELETE(m_pEnemy[i]);
                continue;
            }

        }
        else if (i > 50 && i<=80)
        {
            m_pEnemy[i] = new BulletEnemy(this);
            m_pEnemy[i]->SetScale(0.10f, 0.10f, 0.10f);
            if (!createInstance(m_pEnemy[i], bulletSource, "Assets/Model/teki_gun.fbx"))
            {
                SAFE_DELETE(m_pEnemy[i]);
                continue;
            }
        }
        else {
            m_pEnemy[i] = new BigEnemy(this);
            m_pEnemy[i]->SetScale(0.15f, 0.15f, 0.15f);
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
    m_markerTime += GameTime::UnScaleDeltaTime();
    
    // 敵の更新
    for(int i = 0; i < MAX_ENEMY; i++)
    {

        Enemy* enemy = m_pEnemy[i];
        if (enemy == nullptr)
            continue;
        if (!enemy->IsActive())
        {
            StopHealEffect(enemy);
            continue;
        }
        enemy->Update();
        // Recovery enemies use a batched world marker instead of a looping particle emitter.
        if (enemy->GetHandle() >= 0) StopHealEffect(enemy);
	}
    
    for (int i = 0; i < MAX_ENEMY; i++)
    {
        Enemy* enemy = m_pEnemy[i];
        if (enemy == nullptr) continue;

       
    }
    //銃弾の更新
    m_BulletPool.Update();
    for (const auto& bullet : *m_bullet)
    {
        if (!bullet.IsActive())continue;
    }
}
void EnemyManager::SetEffekseerManager(EffekseerManager* manager)
{
    m_pEffekseer = manager;
}
//描画
void EnemyManager::DrawEnemyManager()
{
    PROFILE_SCOPE("DrawEnemyManager");
    if (!m_pCamera) return;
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
        if (!enemy->IsAlive()) continue;
        if (enemy->HasHealDrop())
        {
            // Readable emerald diamond/cross above the target and a thin ground marker.
            const float radius=0.60f*enemy->GetColision();
            auto mark=pos; mark.y=0.13f;
            const float pulse=0.75f+0.25f*std::sin(m_markerTime*4.0f);
            Geometory::AddRing(mark,radius,0.055f,{0.15f,1.45f,0.40f,pulse},24);
            mark.y=pos.y+1.55f+0.4f*enemy->GetColision()+0.12f*std::sin(m_markerTime*3.0f);
            const auto front=ElectricVisual::Normal(ElectricVisual::Sub(cameraPos,mark));
            auto right=ElectricVisual::Normal(ElectricVisual::Cross({0,1,0},front));
            if(ElectricVisual::LengthSq(right)<1e-8f)right={1,0,0};
            auto up=ElectricVisual::Normal(ElectricVisual::Cross(front,right));
            if(ElectricVisual::LengthSq(up)<1e-8f)up={0,0,1};
            ElectricVisual::Diamond(mark,cameraPos,0.29f,{0.09f,0.85f,0.25f,0.44f});
            const auto c=ElectricVisual::Add(mark,ElectricVisual::Mul(front,0.015f));
            ElectricVisual::Segment(ElectricVisual::Sub(c,ElectricVisual::Mul(right,0.13f)),
                ElectricVisual::Add(c,ElectricVisual::Mul(right,0.13f)),cameraPos,0.075f,{0.8f,2.4f,1.1f,pulse});
            ElectricVisual::Segment(ElectricVisual::Sub(c,ElectricVisual::Mul(up,0.13f)),
                ElectricVisual::Add(c,ElectricVisual::Mul(up,0.13f)),cameraPos,0.075f,{0.8f,2.4f,1.1f,pulse});
        }
        if (enemy->IsWounded())
        {
            // Fixed budget of short, flickering sparks on wounded large enemies.
            for (int k = 0; k < 4; ++k)
            {
                float a = m_markerTime * 7.0f + k * 2.4f;
                float r = 0.32f + 0.16f * std::sin(a * 1.7f);
                DirectX::XMFLOAT3 start{pos.x + std::cos(a)*r,pos.y+0.8f,pos.z+std::sin(a)*r};
                DirectX::XMFLOAT3 end{start.x+std::cos(a)*0.38f,start.y+0.18f,start.z+std::sin(a)*0.38f};
                Geometory::AddRibbon(start,end,0.035f,{2.0f,0.55f,0.10f,0.9f});
            }
        }
    }
    Geometory::DrawEffectTriangles(m_pCamera->GetViewMatrix(),m_pCamera->GetProjectionMatrix());
    SetBulletModelCamera(m_pCamera);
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
    FinalizeBulletModel();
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


    // 20%の確率で、この敵に回復能力を付ける
    constexpr int HEAL_DROP_CHANCE_PERCENT = 20;
    const bool hasHealDrop =
        (rand() % 100) < HEAL_DROP_CHANCE_PERCENT;

    enemy->SetHealDrop(hasHealDrop);


    enemy->SetPos(x, 0.2f, z);
    if (m_pPlayer)
    {
        const auto target = m_pPlayer->GetPos();
        enemy->SetRotation(0.0f, std::atan2(target.x - x, target.z - z), 0.0f);
    }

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

        // 現在のWAVEで生成できない敵のスロットは飛ばす
        if (!WaveCreateEnemy(i))
            continue;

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
        StopHealEffect(enemy);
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

        //ウェーブごとに出す敵の補充
        if (!WaveCreateEnemy(i))
            continue;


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
            StopHealEffect(enemy);
            enemy->SetActive(false);


            continue;
            delete m_pEnemy[i];
            m_pEnemy[i] = nullptr;
        }
        if (enemy->GetState() == Enemy::DEAD)continue;

        // 回復能力を持つ敵なら、撃破時に一度だけ回復する
        if (enemy->HasHealDrop())
        {
            enemy->AddPlayerHeal(m_pPlayer);
            enemy->SetHealDrop(false);
            StopHealEffect(enemy);
            
        }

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
    // プレイヤーが設定されていない場合は、スポーン位置を決められない
    if (m_pPlayer == nullptr)
        return false;

    // 初期スポーン位置の基準となるプレイヤー座標
    const DirectX::XMFLOAT3 playerPos = m_pPlayer->GetPos();

    // フィールドの一辺が GROUND_SCALE、中心が原点の場合の半分の長さ
    constexpr float FIELD_HALF_SIZE = GROUND_SCALE * 0.5f;

    // フィールドを縦横それぞれ4分割する
    constexpr int GRID_DIVISIONS = 4;

    // 1区画あたりの幅と奥行き
    constexpr float CELL_SIZE =
        GROUND_SCALE / static_cast<float>(GRID_DIVISIONS);

    // 各区画にいる敵と、最近スポーンした敵の数を記録する
    int occupancy[GRID_DIVISIONS][GRID_DIVISIONS] = {};

    // 指定座標が属する区画のカウントを1増やす
    auto addToOccupancy = [&](float posX, float posZ)
        {
            // ワールド座標を区画番号に変換する
            int cellX = static_cast<int>(
                (posX + FIELD_HALF_SIZE) / CELL_SIZE);
            int cellZ = static_cast<int>(
                (posZ + FIELD_HALF_SIZE) / CELL_SIZE);

            // フィールドの端でも配列の範囲外にならないようにする
            cellX = (std::max)(0, (std::min)(GRID_DIVISIONS - 1, cellX));
            cellZ = (std::max)(0, (std::min)(GRID_DIVISIONS - 1, cellZ));

            // この区画の混雑度を増やす
            ++occupancy[cellZ][cellX];
        };

    // 現在アクティブな敵を区画ごとに数える
    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        Enemy* enemy = m_pEnemy[i];

        // 存在しない敵、または非アクティブな敵は数えない
        if (enemy == nullptr || !enemy->IsActive())
            continue;

        // 敵の現在位置を取得して、その区画の混雑度に加える
        const DirectX::XMFLOAT3 pos = enemy->GetPos();
        addToOccupancy(pos.x, pos.z);
    }

    // 最近スポーンした場所も混雑度に加える
    // 敵を倒した直後に同じ場所へ補充されるのを避けやすくする
    for (const auto& history : m_spawnHistory)
    {
        addToOccupancy(history.x, history.z);
    }

    // 最も混雑度が低かった候補位置を保存する変数
    float bestX = 0.0f;
    float bestZ = 0.0f;

    // 最初の候補が必ず選ばれるよう、比較用の値を最大整数にする
    int bestOccupancy = (std::numeric_limits<int>::max)();

    // 有効な候補位置が見つかったかどうか
    bool foundPosition = false;

    // 有効な位置を見つけやすくするため、候補を複数回調べる
    const int attemptCount = SPAWN_RETRY * 8;

    for (int retry = 0; retry < attemptCount; ++retry)
    {
        // 今回調べる候補位置
        float candidateX = 0.0f;
        float candidateZ = 0.0f;

        if (isInitial)
        {
            // 初期スポーンでは、プレイヤーの周囲から候補を選ぶ

            // プレイヤーの周囲360度から方向をランダムに選ぶ
            const float randomAngle =
                static_cast<float>(rand()) / RAND_MAX *
                DirectX::XM_2PI;

            // 半径を決めるための乱数
            const float randomRadius =
                static_cast<float>(rand()) / RAND_MAX;

            // 初期スポーンの最小距離と最大距離を二乗する
            const float minR2 =
                INITIAL_SPAWN_MIN_RADIUS * INITIAL_SPAWN_MIN_RADIUS;

            const float maxR2 =
                INITIAL_SPAWN_MAX_RADIUS * INITIAL_SPAWN_MAX_RADIUS;

            // 円環内で位置が偏りにくいよう、面積を基準に半径を決める
            const float radius = std::sqrt(
                minR2 + (maxR2 - minR2) * randomRadius
            );

            // 選んだ方向と距離から候補位置を計算する
            candidateX =
                playerPos.x + std::cos(randomAngle) * radius;

            candidateZ =
                playerPos.z + std::sin(randomAngle) * radius;
        }
        else
        {
            // 通常スポーンでは、フィールド全体から候補を選ぶ

            // X方向とZ方向それぞれの乱数
            const float randomX =
                static_cast<float>(rand()) / RAND_MAX;

            const float randomZ =
                static_cast<float>(rand()) / RAND_MAX;

            // フィールド中央を基準に、左右対称の範囲から座標を決める
            candidateX =
                -FIELD_HALF_SIZE +
                randomX * (FIELD_HALF_SIZE * 2.0f);

            candidateZ =
                -FIELD_HALF_SIZE +
                randomZ * (FIELD_HALF_SIZE * 2.0f);
        }

        // プレイヤーや敵との距離など、スポーン条件を満たさない候補は除外する
        if (!IsValidSpawnPosition(candidateX, candidateZ, isInitial))
            continue;

        // 初期スポーンは、条件を満たした最初の候補をそのまま使う
        if (isInitial)
        {
            x = candidateX;
            z = candidateZ;
            return true;
        }

        // 通常スポーン候補が属する区画番号を求める
        int cellX = static_cast<int>(
            (candidateX + FIELD_HALF_SIZE) / CELL_SIZE);
        int cellZ = static_cast<int>(
            (candidateZ + FIELD_HALF_SIZE) / CELL_SIZE);

        // フィールド端で区画番号が範囲外にならないようにする
        cellX = (std::max)(0, (std::min)(GRID_DIVISIONS - 1, cellX));
        cellZ = (std::max)(0, (std::min)(GRID_DIVISIONS - 1, cellZ));

        // 候補位置の区画にいる敵や最近のスポーン数を取得する
        const int candidateOccupancy = occupancy[cellZ][cellX];

        // これまでの候補より混雑度が低ければ、候補位置を更新する
        if (candidateOccupancy < bestOccupancy)
        {
            bestX = candidateX;
            bestZ = candidateZ;
            bestOccupancy = candidateOccupancy;
            foundPosition = true;
        }
    }

    // 有効な候補が1つも見つからなかった場合は、スポーンしない
    if (!foundPosition)
        return false;

    // 最も混雑度が低かった候補を出力する
    x = bestX;
    z = bestZ;
    return true;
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
//どの敵を出すかの設定
bool EnemyManager::WaveCreateEnemy(int slot) const
{
    // 範囲外のスロットは生成対象にしない
    if (slot < 0 || slot >= MAX_ENEMY)
        return false;

    // WaveManagerが設定されていない場合は生成しない
    if (m_pWaveManager == nullptr)
        return false;


    switch (m_pWaveManager->GetWaveState())
    {
    case WAVE_1:
        // 0～70はChargeEnemy
        return slot <= MAX_ChargeEnemy_SLOT;

    case WAVE_2:
        // 0～70のChargeEnemyと71～90のBulletEnemy
        return slot <= MAX_BulletEnemy_SLOT;

    case WAVE_3:
        // 全スロットを対象にする
        return true;

    default:
        return false;
    }
}
//エフェクトストップ
void EnemyManager::StopHealEffect(Enemy* enemy)
{
    if (enemy == nullptr)
        return;

    if (enemy->GetHandle() >= 0)
    {
        if (m_pEffekseer != nullptr)
            m_pEffekseer->Stop(enemy->GetHandle());

        enemy->SetHandle(-1);
    }
}
void EnemyManager::StopAllEnemyEffects()
{
    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        StopHealEffect(m_pEnemy[i]);
    }
}


