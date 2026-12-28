#include "Geometory.h"
#include <cmath>
#include "PlayerTrajectory.h"
#include "Profiler.h"
#include "GameTime.h"

PlayerTrajectory::PlayerTrajectory()
	: m_pos{ 0.0f,0.0f,0.0f }
	, m_scale{ 0.5f,0.025f,1.0f }
	, m_addDistance( 0.1f )
	, m_lifeTime( 5.0f )
{

}

PlayerTrajectory::~PlayerTrajectory()
{

}

void PlayerTrajectory::Update()
{
	// 経過時間の取得
	float dt = GameTime::DeltaTime();

	m_visualTime += dt;
	// 各座標の経過時間を更新
	for (auto& time : m_pointTimes)
	{
		time += dt;
	}


	EffectUpdate(dt);

	
	// ========================================
    // 軌跡の消滅境界を進める
    // ========================================

	// 透明化開始まで待機
	if (m_fadeDelayTimer < m_fadeDelay )
	{
		m_fadeDelayTimer += dt;
	}
	else
	{
		m_fadeDistance += m_fadeSpeed * dt;
	}

	// フェードが完了した古い線分を削除
	while (m_points.size() >= 2)
	{
		const float dx = m_points[1].x - m_points[0].x;
		const float dz = m_points[1].z - m_points[0].z;

		const float segmentLength = sqrtf(dx * dx + dz * dz);

		// 先頭の線分の終点までが消滅済みか確認
		if (m_trailDistanceOffset + segmentLength >=
			m_fadeDistance - m_fadeWidth)
		{
			break;
		}

		// 削除した線分の距離を累計
		m_trailDistanceOffset += segmentLength;

		
		// 古い座標を削除
		m_points.erase(m_points.begin());
		m_pointTimes.erase(m_pointTimes.begin());
		m_fadePointTimer.erase(m_fadePointTimer.begin());
	}

	// 軌跡が古くなり、座標が1つだけ残った場合
	if (m_points.size() == 1 &&
		m_trailDistanceOffset < m_fadeDistance - m_fadeWidth)
	{
		m_points.clear();
		m_pointTimes.clear();
		m_fadePointTimer.clear();

		// 次に追加される軌跡を境界位置から開始する
		m_trailDistanceOffset = m_fadeDistance;
	}
	
    // ========================================
    // 軌跡上のランダムな位置に放電を発生
    // ========================================

    if (m_pEffekseer == nullptr ||
        m_points.size() < 2)
    {
        m_sparkTimer = 0.0f;
		StopAllTrailSparks();
        return;
    }

    m_sparkTimer += dt;

    if (m_sparkTimer < m_sparkInterval)
        return;

    m_sparkTimer -= m_sparkInterval;

    // ランダムな線分を選択
    std::uniform_int_distribution<size_t> segmentDist(
        0,
        m_points.size() - 2
    );

    const size_t index = segmentDist(m_sparkRandom);

    const DirectX::XMFLOAT3& p1 = m_points[index];
    const DirectX::XMFLOAT3& p2 = m_points[index + 1];

	// ========================================
   // 選択した線分の残り寿命を計算
   // ========================================
	const float oldestAge = (std::max)(
		m_pointTimes[index],
		m_pointTimes[index + 1]
		);

	const float remainingLife = (std::max)(
		0.0f,
		m_lifeTime - oldestAge
		);

	// もうすぐ消える線分には生成しない
	if (remainingLife <= 0.0f)
	{
		return;
	}


    // 線分上のランダムな位置を決定
    std::uniform_real_distribution<float> ratioDist(
        0.0f,
        1.0f
    );

    const float t = ratioDist(m_sparkRandom);

    DirectX::XMFLOAT3 sparkPos;

    sparkPos.x = p1.x + (p2.x - p1.x) * t;
    sparkPos.y = p1.y + (p2.y - p1.y) * t + 0.1f;
    sparkPos.z = p1.z + (p2.z - p1.z) * t;

    // 軌跡の方向
    const float angle = atan2f(
        p2.x - p1.x,
        p2.z - p1.z
    );

// ========================================
// Effekseerの放電エフェクトを再生
// ========================================
	const Effekseer::Handle handle =
		m_pEffekseer->PlayTrailEffect(
			sparkPos,
			0.15f,
			1.5f,
			angle
		);

	// ========================================
	// 発生させた放電の寿命を記録
	// ========================================
	if (handle >= 0)
	{
		TrailSpark spark;

		spark.handle = handle;
		spark.remainingLife = remainingLife;

		m_trailSparks.push_back(spark);
	}
}

void PlayerTrajectory::Draw(Camera* camera)
{
	
	// 通常軌跡
	m_renderer.Draw(m_points,m_pointTimes,m_fadePointTimer, m_lifeTime,m_visualTime,camera, 1.0f, m_fadeDistance, m_fadeWidth, true, m_trailDistanceOffset);

	// 発光軌跡専用の描画
	auto DrawHighlight =[&](const std::vector<DirectX::XMFLOAT3>& points)
		{
			if (points.size() < 2)
				return;

			// 爆破待ちの軌跡は寿命によって消えない
			m_highlightTimes.assign(points.size(), 0.0f);
			m_highlightFadeTimes.assign(points.size(), 0.0f);

			m_renderer.Draw(points,m_highlightTimes,m_highlightFadeTimes, m_lifeTime,m_visualTime,camera,3.0f, 0.0f, 0.5f, false);
		};

	// 爆破中の軌跡
	DrawHighlight(m_burningPoints);

	// 爆破待ちの軌跡
	for (const auto& path : m_pendingExplosionPaths)
	{
		DrawHighlight(path);
	}
}

// 2次元の外積
float PlayerTrajectory::Cross2D(float ax, float az, float bx, float bz)
{
	return ax * bz - az * bx;
}

// 軌跡の交差判定
bool PlayerTrajectory::CheckIntersection(const DirectX::XMFLOAT3& startA, const DirectX::XMFLOAT3& endA, const DirectX::XMFLOAT3& startB, const DirectX::XMFLOAT3& endB, DirectX::XMFLOAT3& intersection)
{
	// Aの開始地点から終了地点までのベクトル
	float ax = endA.x - startA.x;
	float az = endA.z - startA.z;

	// Bの開始地点から終了地点までのベクトル
	float bx = endB.x - startB.x;
	float bz = endB.z - startB.z;

	// 開始地点同士の差
	float qx = startB.x - startA.x;
	float qz = startB.z - startA.z;

	// 外積を計算
	float cross = Cross2D(ax, az, bx, bz);

	// 外積が0なら平行
	if (fabsf(cross) < 1e-6f)
	{
		return false;
	}

	// AとBの交差位置を計算
	float t = Cross2D(qx, qz, bx, bz) / cross;
	float u = Cross2D(qx, qz, ax, az) / cross;

	// 線分の範囲内に交差位置があるか判定
	if (t >= 0.0f && t <= 1.0f && u >= 0.0f && u <= 1.0f)
	{
		// 交差位置を計算
		intersection.x = startA.x + t * ax;
		intersection.y = startA.y + t * (endA.y - startA.y); // Y座標も補間
		intersection.z = startA.z + t * az;
		return true;
	}

	return false;
}

void PlayerTrajectory::SetBurningTrail(const std::vector<DirectX::XMFLOAT3>& points,size_t segmentIndex,const DirectX::XMFLOAT3& pos)
{
	m_burningPoints.clear();

	// 爆破終了
	if (points.size() < 2 ||
		segmentIndex >= points.size() - 1)
	{
		return;
	}

	// 現在の爆破位置を軌跡の始点にする
	m_burningPoints.push_back(pos);

	// まだ爆破していない座標を保存
	m_burningPoints.insert(
		m_burningPoints.end(),
		points.begin() + segmentIndex + 1,
		points.end()
	);
}

void PlayerTrajectory::SetPos(float x, float y, float z)
{
	m_pos.x = x;
	m_pos.y = y;
	m_pos.z = z;
}

void PlayerTrajectory::SetScale(float x, float y, float z)
{
	m_scale.x = x;
	m_scale.y = y;
	m_scale.z = z;
}

DirectX::XMFLOAT3 PlayerTrajectory::GetPos()
{
	return m_pos;
}

DirectX::XMFLOAT3 PlayerTrajectory::GetScale()
{
	return m_scale;
}

void PlayerTrajectory::AddPoint(DirectX::XMFLOAT3 pos)
{
	// 最初の座標
	if (m_points.empty())
	{
		m_points.push_back(pos);
		m_pointTimes.push_back(0.0f);
		m_fadePointTimer.push_back(0.0f);
		return;
	}

	// 前回の座標
	DirectX::XMFLOAT3 last = m_points.back();

	// 前回の座標との距離
	float dx = pos.x - last.x;
	float dz = pos.z - last.z;

	float distance = dx * dx + dz * dz;


	// 一定距離未満なら座標を追加しない
	if (distance < m_addDistance*m_addDistance)
	{
		return;
	}
	bool intersected = false;

	DirectX::XMFLOAT3 nearestHit{};
	float nearestT = 2.0f;

	// 交差地点を検索
// フェードによって完全に透明になった部分は判定しない

// 透明化が始まる距離
	/*const float collisionStartDistance =
		(std::max)(m_trailDistanceOffset,
			m_fadeDistance - m_fadeWidth);*/

	// 現在の線分の開始距離
	/*float distanceAlongTrail = m_trailDistanceOffset;*/

	for (size_t i = 0; i + 2 < m_points.size(); ++i)
	{
		const auto& a = m_points[i];
		const auto& b = m_points[i + 1];

		const float segmentDx = b.x - a.x;
		const float segmentDy = b.y - a.y;
		const float segmentDz = b.z - a.z;

		const float segmentLength = sqrtf(
			segmentDx * segmentDx +
			segmentDz * segmentDz
		);

		if (segmentLength < 0.0001f)
			continue;

		//const float segmentEndDistance =
		//	distanceAlongTrail + segmentLength;

		//// 線分全体が透明なら判定しない
		//if (segmentEndDistance <= collisionStartDistance)
		//{
		//	distanceAlongTrail = segmentEndDistance;
		//	continue;
		//}
		// 両端のポイントが完全に透明なら交差判定しない
		const float fadeEndTime =
			m_pointFadeDelay + m_pointFadeDuration;

		if (m_fadePointTimer[i] >= fadeEndTime &&
			m_fadePointTimer[i + 1] >= fadeEndTime)
		{
			continue;
		}

		// 判定に使用する線分の始点
		//DirectX::XMFLOAT3 checkStart = a;

		//// フェード境界が線分の途中にある場合は始点をずらす
		//if (distanceAlongTrail < collisionStartDistance)
		//{
		//	const float clipT =
		//		(collisionStartDistance - distanceAlongTrail)
		//		/ segmentLength;

		//	checkStart.x = a.x + segmentDx * clipT;
		//	checkStart.y = a.y + segmentDy * clipT;
		//	checkStart.z = a.z + segmentDz * clipT;
		//}

		DirectX::XMFLOAT3 hitPos;

		if (CheckIntersection(
			a, b, last, pos, hitPos))
		{
			const float t =
				((hitPos.x - last.x) * dx +
					(hitPos.z - last.z) * dz) / distance;

			// 移動開始地点での接触を除外
			if (t > 0.0001f && t <= 1.0f)
			{
				// 移動方向で最初に交差する地点
				if (t < nearestT)
				{
					nearestT = t;
					nearestHit = hitPos;
					intersected = true;
				}
			}
		}

		/*distanceAlongTrail = segmentEndDistance;*/
	}

	if (intersected)
	{
		// 新しい線分上の高さに合わせる
		nearestHit.y =last.y + (pos.y - last.y) * nearestT;

		// 通常軌跡を爆破待ちに移す
		m_pendingExplosionPaths.emplace_back();
		auto& path = m_pendingExplosionPaths.back();

		path.swap(m_points);

		// 新しい通常軌跡の距離をリセット
		m_fadeDistance = 0.0f;
		m_trailDistanceOffset = 0.0f;

		// 透明化開始までの時間をリセット
		m_fadeDelayTimer = 0.0f;

		// 正確な交差地点を爆破の終点にする
		path.push_back(nearestHit);

		m_pointTimes.clear();
		m_intersectionPoints.clear();
		m_fadePointTimer.clear();

		StopAllTrailSparks();

		// 交差地点から新しい通常軌跡を開始
		m_points.push_back(nearestHit);
		m_pointTimes.push_back(0.0f);
		m_fadePointTimer.push_back(0.0f);

		const float rx = pos.x - nearestHit.x;
		const float rz = pos.z - nearestHit.z;

		if (rx * rx + rz * rz > 0.000001f)
		{
			m_points.push_back(pos);
			m_pointTimes.push_back(0.0f);
			m_fadePointTimer.push_back(0.0f);
		}

		return;
	}

	m_points.push_back(pos);
	m_pointTimes.push_back(0.0f);
	m_fadePointTimer.push_back(0.0f);
}

void PlayerTrajectory::SetEffekseerManager(
	EffekseerManager* manager)
{
	m_pEffekseer = manager;
}

// ==================================================
// 放電エフェクトをすべて停止
// ==================================================
void PlayerTrajectory::StopAllTrailSparks()
{
	if (m_pEffekseer != nullptr)
	{
		for (const auto& spark : m_trailSparks)
		{
			if (spark.handle >= 0)
				m_pEffekseer->Stop(spark.handle);
		}
	}
	m_trailSparks.clear();
}

void PlayerTrajectory::EffectUpdate(float dt)
{
	// ========================================
	// 既存の放電エフェクトの寿命を更新
	// ========================================
	for (auto it = m_trailSparks.begin();
		it != m_trailSparks.end();)
	{
		it->remainingLife -= dt;

		if (it->remainingLife <= 0.0f)
		{
			if (m_pEffekseer != nullptr &&
				it->handle >= 0)
			{
				m_pEffekseer->Stop(it->handle);
			}
			it = m_trailSparks.erase(it);
		}
		else
			++it;
	}
}

void PlayerTrajectory::SetFadeSpeed(float speed)
{
	m_fadeSpeed = (std::max)(0.0f, speed);
}

void PlayerTrajectory::SetFadeWidth(float width)
{
	m_fadeWidth = (std::max)(0.0f, width);
}

const std::vector<DirectX::XMFLOAT3>& PlayerTrajectory::GetExplosionPoints() const
{
	static const std::vector<DirectX::XMFLOAT3> empty;

	if (m_pendingExplosionPaths.empty())
		return empty;

	return m_pendingExplosionPaths.front();
}

void PlayerTrajectory::ClearExplosionPoints()
{
	if (!m_pendingExplosionPaths.empty())
		m_pendingExplosionPaths.pop_front();
}