#include "Explosion.h"
#include "Player.h"
#include "EnemyManager.h"
#include "EffekseerManager.h"
#include "CombatSystem.h"
#include "GameTime.h"
#include "Profiler.h"
#include "Geometory.h"
#include <cmath>

Explosion::Explosion()
	: m_isActive(false)
	, m_currentIndex(0)
	, m_interval(0.05f)
	, m_timer(0.0f)
	, m_segmentIndex(0)
	, m_segmentT(0.0f)
	, m_speed(40.0f)
	, m_effectScale(0.4f)
	, m_effectSpeed(1.4f)
{

}

Explosion::~Explosion()
{
	
}

void Explosion::Update(Player* player,CombatSystem* combatSystem,EffekseerManager* effekseer)
{
 
    if (!player || !combatSystem || !effekseer)
        return;

    // 爆破待ちの軌跡があれば爆破を開始
    CheckStart(player);
    if (!m_isActive)
        return;
    
    const int lastIndex =static_cast<int>(m_points.size()) - 1;

    if (m_segmentIndex >= lastIndex)
        return;

    // 現在の区間内の位置
    const auto& a = m_points[m_segmentIndex];
    const auto& b = m_points[m_segmentIndex + 1];

    DirectX::XMFLOAT3 pos;

    pos.x = a.x + (b.x - a.x) * m_segmentT;
    pos.y = a.y + (b.y - a.y) * m_segmentT;
    pos.z = a.z + (b.z - a.z) * m_segmentT;

    // Only one living effect. Recreate when a finite effect naturally ends.
    m_visualTime += GameTime::UnScaleDeltaTime();
    m_retryTimer -= GameTime::UnScaleDeltaTime();
    if (!effekseer->IsPlaying(m_explosionEffectHandle) && m_retryTimer <= 0.0f)
    {
        auto effectPos = pos;
        effectPos.y += 0.5f;

        m_explosionEffectHandle =effekseer->PlayExploEffect(effectPos,m_effectScale,m_effectSpeed);
        m_retryTimer = 0.10f;
    }

    const float dt = GameTime::DeltaTime();

    float remaining =(std::max)(0.0f, m_speed * dt);

    // 移動前の位置も攻撃判定する
    combatSystem->CheckTrajectoryExplosion(pos,m_hitEnemies);

    // 攻撃判定の移動間隔
    constexpr float ATTACK_STEP = 0.5f;

    // 1フレームで複数の区間を移動可能にする
    while (remaining > 0.0f &&m_segmentIndex < lastIndex)
    {
        const auto& start =m_points[m_segmentIndex];

        const auto& end =m_points[m_segmentIndex + 1];

        const float dx = end.x - start.x;
        const float dy = end.y - start.y;
        const float dz = end.z - start.z;

        const float length =sqrtf(dx * dx + dy * dy + dz * dz);

        // 長さがほぼ0の区間
        if (length < 0.0001f)
        {
            pos = end;

            ++m_segmentIndex;
            m_segmentT = 0.0f;

            continue;
        }

        const float segmentRemaining =length * (1.0f - m_segmentT);

        const float move = (std::min)(remaining,(std::min)(segmentRemaining, ATTACK_STEP));

        m_segmentT += move / length;
        remaining -= move;

        if (move >= segmentRemaining)
            m_segmentT = 1.0f;

        pos.x = start.x + dx * m_segmentT;
        pos.y = start.y + dy * m_segmentT;
        pos.z = start.z + dz * m_segmentT;

        // 移動位置で範囲攻撃
        combatSystem->CheckTrajectoryExplosion(pos,m_hitEnemies);

        // 次の区間へ
        if (m_segmentT >= 1.0f)
        {
            ++m_segmentIndex;
            m_segmentT = 0.0f;
        }
    }

    m_visualPos = pos;
    // 既存のエフェクトを移動
    if (m_explosionEffectHandle >= 0)
    {
        auto effectPos = pos;
        effectPos.y += 0.5f;

        effekseer->SetPosition(m_explosionEffectHandle,effectPos);
    }

    // 爆破位置までの軌跡を消す
    player->SetBurningTrail(m_points,m_segmentIndex,pos);

    // 最後まで到達したら終了
    if (m_segmentIndex >= lastIndex)
    {
        if (m_explosionEffectHandle >= 0)
        {
            effekseer->Stop(m_explosionEffectHandle);

            m_explosionEffectHandle = -1;
        }

        m_isActive = false;
        m_points.clear();
        m_hitEnemies.clear();
    }
}


void Explosion::Draw()
{
    if (!m_isActive) return;
    // Always-visible moving electric vortex, even if a particle asset ends.
    auto c=m_visualPos; c.y=0.15f;
    const float t=m_visualTime;
    for (int k=0;k<3;++k)
    {
        float r=0.38f+k*0.29f+0.035f*std::sin(t*12.0f+k);
        Geometory::AddRing(c,r,0.035f,{0.15f,0.75f,2.2f,0.55f},36);
        for (int i=0;i<6;++i)
        {
            float a=t*(6.0f+k)+i*DirectX::XM_2PI/6;
            DirectX::XMFLOAT3 x{c.x+std::cos(a)*r,c.y+0.12f,c.z+std::sin(a)*r};
            DirectX::XMFLOAT3 y{c.x+std::cos(a+0.35f)*(r+0.16f),c.y+0.22f,c.z+std::sin(a+0.35f)*(r+0.16f)};
            Geometory::AddRibbon(x,y,0.07f,{0.55f,1.4f,3.0f,1.0f});
        }
    }
}

void Explosion::Start(const std::vector<DirectX::XMFLOAT3> points)
{
	if (points.size() < 2)
	{
		return;
	}

	m_points = points;
	m_currentIndex = 0;
	m_segmentIndex = 0;
	m_segmentT = 0.0f;

	m_timer = 0.0f;
    m_visualPos = points.front();
    m_visualTime = 0.0f;
    m_retryTimer = 0.0f;

	m_hitEnemies.clear();

	m_isActive = true;

}

void Explosion::CheckStart(Player* player)
{
	if (!player||m_isActive)
	{
		return;
	}
	// プレイヤーから爆発用の座標を取得
	const auto& points = player->GetExplosionPoints();

	if (points.size()<2)
	{
		return;
	}
    //爆破する座標が存在するか確認
    Start(points);
    // 爆破予定軌跡を初期表示
    player->SetBurningTrail(
        m_points,
        0,
        m_points.front()
    );

    // 開始した爆破だけ待機列から削除
    player->ClearExplosionPoints();
}

bool Explosion::IsActive() const
{
	return m_isActive;
}

void Explosion::Cancel(EffekseerManager* effekseer)
{
    if(effekseer && m_explosionEffectHandle>=0)effekseer->Stop(m_explosionEffectHandle);
    m_explosionEffectHandle=-1;m_isActive=false;m_points.clear();m_hitEnemies.clear();
}
