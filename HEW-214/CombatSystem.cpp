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
#include "Defines.h"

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
void CombatSystem::Register(Player* player, EnemyManager* enemyManager)
{
    m_pPlayer = player;
    m_pEnemyManager = enemyManager;
}
void CombatSystem::Update()
{
    const float dt = GameTime::UnScaleDeltaTime();
    m_ShockwaveManager.Update();
    m_ElectricEffectManager.Update(GameTime::UnScaleDeltaTime());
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
    // ˆÚ“®—\’è‚ª‚È‚¢ê‡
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
        // ”½ËŒã‚ÍV‚µ‚¢ˆÚ“®•ûŒü‚ÅŒvZ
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

        // •Ç‚Æ‚ÌÕ“Ë
        WallManager::WallHit wallHit = {};
        bool hitWall = false;

        if (wallManager != nullptr)
        {
            hitWall = wallManager->SweepCircleXZ(start,end,PLAYER_COLLISION,wallHit);
        }

        const float wallT = hitWall ? wallHit.t : 1.0f;

        // “G‚Ö‚ÌUŒ‚”»’è
        ProcessDashEnemyHits(start,end,hitWall,wallT);

        // ˆÚ“®‚ğŠm’è
        const float t = hitWall ? wallHit.t : 1.0f;

        const float traveled = segmentDistance * t;

        m_pPlayer->CommitDashStep(t);

        frameRemaining = (std::max)(0.0f,frameRemaining - traveled);

        // •Ç‚É“–‚½‚Á‚Ä‚¢‚È‚¯‚ê‚ÎI—¹
        if (!hitWall)
            break;

        // –³ŒÀ”½Ë–h~
        if (traveled <= EPSILON)
            break;

        // •Ç”½Ë
        m_pPlayer->ReflectDash(wallHit.normal);

        // ”½Ëƒ{[ƒiƒX
        m_pPlayer->AddDashDistance(WALL_REFLECT_BONUS);

        // ƒXƒ[ˆ—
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
    // 1. –½’†Œó•â‚ğ’T‚·
    // =====================================
    for (int i = 0; i < MAX_ENEMY; ++i)
    {
        Enemy* enemy = enemies[i];

        if (enemy == nullptr ||!enemy->IsActive() ||!enemy->IsAlive())
        {
            continue;
        }

        // “¯‚¶ƒ_ƒbƒVƒ…‚Å–½’†Ï‚İ
        if (m_dashHitEnemies.find(enemy) !=m_dashHitEnemies.end())
        {
            continue;
        }

        float hitT = 0.0f;

        if (!CollisionManager::CheckSwapCricle(start,end,PLAYER_COLLISION,enemy->GetPos(),ENEMY_COLLISON,hitT))
        {
            continue;
        }

        // •Ç‚ÌŒü‚±‚¤‚Ì“G‚ÍUŒ‚‚µ‚È‚¢
        if (hitWall && hitT >= wallT - 0.00001f)
            continue;

        enemyHits.push_back({ enemy, hitT });
    }

    // =====================================
    // 2. –½’†ˆÊ’u‚ª‹ß‚¢‡‚Éƒ\[ƒg
    // =====================================
    std::sort(enemyHits.begin(),enemyHits.end(),[](const EnemyHit& a, const EnemyHit& b)
        {
            return a.t < b.t;
        }
    );

    // =====================================
    // 3. “G‚Éƒ_ƒ[ƒW‚ğ—^‚¦‚é
    // =====================================
    for (const EnemyHit& hit : enemyHits)
    {
        Enemy* enemy = hit.enemy;

        if (!enemy->IsActive() || !enemy->IsAlive())
            continue;

        // 1‰ñ‚Ìƒ_ƒbƒVƒ…‚Å“¯‚¶“G‚ğ•¡”‰ñUŒ‚‚µ‚È‚¢
        if (!m_dashHitEnemies.insert(enemy).second)
            continue;

        enemy->TakeDamage(1);

        // ¡‰ñ‚ÌUŒ‚‚Å€–S‚µ‚½ê‡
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

    // ƒGƒlƒ‹ƒM[‰ñ•œ
    m_pPlayer->GetEnergy()->OnEnemyKilled();

    // Wave‚ÌŒ‚”j”‚ğ‰ÁZ
    if (m_pWaveManager != nullptr)
    {
        m_pWaveManager->AddDeadEnemyCount();
    }

    // “dŒ‚ƒ‰ƒCƒg
    if (m_pElectricLights != nullptr)
    {
        DirectX::XMFLOAT3 lightPos = enemyPos;
        lightPos.y = 1.5f;

        m_pElectricLights->SpawnFlash(lightPos,50.0f,300.0f,0.40f);
    }

    // ÕŒ‚”g
    m_ShockwaveManager.Spawn(enemyPos);

    // —‹ƒGƒtƒFƒNƒg
    LightningSettings settings;

    settings.width = 0.007f;
    settings.jitter = 0.06f;
    settings.segments = 12;
    settings.lifetime = 0.15f;
    settings.refreshInterval = 0.035f;
    settings.branchProbability = 0.25f;
    settings.branchLength = 0.30f;
    settings.maxBranches = 6;

    DirectX::XMFLOAT3 effectPos = enemyPos;
    effectPos.y = 0.5f;

    // Œ‚”j‰¹
    g_sound.PlaySe(SeCue::Kaminari);

    m_ElectricEffectManager.SpawnRadial(effectPos,9,0.7f,2.8f,settings);

    // Œ‚”j‚ÌƒXƒ[
    GameTime::Killslow();
    //ƒRƒ“ƒ{‚Ì‰ÁZ
    m_pPlayer->GetCombo()->AddCombo(1);

    if (m_pPlayer->GetCombo()->GetCombo() <= 30) {
        m_pPlayer->GetAddDishSpeed(0.3f);
    }
    // ƒJƒƒ‰ƒVƒFƒCƒN
    if (m_pCamera != nullptr)
    {
        m_pCamera->StartShake(0.15f, 0.25f);
    }
}
void CombatSystem::UpdateNormalCombat()
{
    // HP‚ª0ˆÈ‰º‚È‚ç”í’e”»’è‚ğs‚í‚È‚¢
    if (m_pPlayer->GetLife() <= 0)
        return;

    // –³“GŠÔ’†‚Í”í’e‚µ‚È‚¢
    if (m_damageCooldown > 0.0f)
        return;

    // “G‚Æ‚ÌÚG”»’è
    if (CheckEnemyCollision())
        return;

    // ’e‚Æ‚ÌÚG”»’è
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

        // ‚±‚±‚ÅƒvƒŒƒCƒ„[‚Ì”í’eˆ—‚ğŒÄ‚Ô
        
        // ¦ÀÛ‚Ìƒ_ƒ[ƒWAPI‚É‡‚í‚¹‚ÄÚ‘±‚·‚é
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

    // ’e‚ÌÕ“Ë”¼Œa
    // BULLET_SCALE‚ğ‰¼‚Ì”¼Œa‚Æ‚µ‚Äg—p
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

        // ƒvƒŒƒCƒ„[‚Öƒ_ƒ[ƒW
        m_pPlayer->TakeDamage(1);

        // –½’†‚µ‚½’e‚ğÁ‚·
        bullet.SetActive(false);

        // ”í’eŒã‚Ì–³“GŠÔ‚ğŠJn
        m_damageCooldown = DAMAGE_INVINCIBLE_TIME;

        return true;
    }

    return false;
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