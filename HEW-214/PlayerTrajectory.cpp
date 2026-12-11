#include "Geometory.h"
#include <cmath>
#include "PlayerTrajectory.h"
#include "Profiler.h"
#include "GameTime.h"




PlayerTrajectory::PlayerTrajectory()
	: m_pos{ 0.0f,0.0f,0.0f }
	, m_scale{ 0.04f,0.025f,1.0f }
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
	/*for (size_t i = 0; i < m_pointTimes.size(); ++i)
	{
		m_pointTimes[i] += dt;
	}*/
	for (auto& time : m_pointTimes)
	{
		time += dt;
	}

	EffectUpdate(dt);
	// 軌跡の寿命を超えた座標を削除
	while (!m_pointTimes.empty() && m_pointTimes.front() > m_lifeTime)
	{
		m_pointTimes.erase(m_pointTimes.begin());
		m_points.erase(m_points.begin());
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

//void PlayerTrajectory::Draw()
//{
//    PROFILE_SCOPE("Trafectory.Drow");
//    // 座標が2つ未満なら描画しない
//    if (m_points.size() < 2)
//        return;
//
//    for (int i = 0; i < (int)m_points.size() - 1; i++)
//    {
//       DirectX::XMFLOAT3 p1 = m_points[i];
//       DirectX::XMFLOAT3 p2 = m_points[i + 1];
//
//        // 2点間の方向と距離
//        float dx = p2.x - p1.x;
//        float dz = p2.z - p1.z;
//
//        float length = sqrtf(dx * dx + dz * dz);
//
//        m_scale.z = length;
//        // 中間地点
//        m_pos.x = (p1.x + p2.x) * 0.5f;
//        m_pos.y= (p1.y + p2.y) * 0.5f;
//        m_pos.z = (p1.z + p2.z) * 0.5f;
//
//        // Y軸回転
//        float angle = atan2f(dx, dz);
//
//        // 軌跡の大きさ
//		// 軌跡の経過時間
//		const float age = m_pointTimes[i];
//
//		// 残り寿命の割合（1.0 → 0.0）
//		const float lifeRatio = (std::max)(
//			0.0f,
//			1.0f - age / m_lifeTime
//			);
//
//		// 電気が脈動する表現
//		const float pulse =
//			1.0f + sinf(age * 30.0f) * 0.15f;
//
//		// 太さを時間経過で細くする
//		const float width =
//			m_scale.x * lifeRatio * pulse;
//
//		// スケール行列
//		DirectX::XMMATRIX S = DirectX::XMMatrixScaling(
//			width,
//			m_scale.y,
//			m_scale.z
//		);
//
//        // 回転
//        DirectX::XMMATRIX R = DirectX::XMMatrixRotationY(angle);
//
//        // 移動
//        DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(
//            m_pos.x,
//            m_pos.y,
//            m_pos.z
//        );
//
//        DirectX::XMMATRIX mat = S * R * T;
//
//        mat = XMMatrixTranspose(mat);
//
//        DirectX::XMFLOAT4X4 fMat;
//        XMStoreFloat4x4(&fMat, mat);
//
//        Geometory::SetWorld(fMat);
//        Geometory::DrawBox();
//    }
//
//	// 交差した場所を小さな箱で描画
//
//	/*for (auto& intersection : m_intersectionPoints)
//	{
//		DirectX::XMMATRIX S = 
//			DirectX::XMMatrixScaling(0.05f, 0.5f, 0.05f);
//		DirectX::XMMATRIX T = 
//			DirectX::XMMatrixTranslation(intersection.x, intersection.y, intersection.z);
//		
//		DirectX::XMMATRIX mat = S * T;
//		
//		mat = XMMatrixTranspose(mat);
//		
//		DirectX::XMFLOAT4X4 fMat;
//		
//		XMStoreFloat4x4(&fMat, mat);
//		
//		Geometory::SetWorld(fMat);
//		Geometory::DrawBox();
//	}*/
//}

void PlayerTrajectory::Draw(Camera* camera)
{
	m_renderer.Draw(m_points, m_pointTimes, m_lifeTime, m_visualTime, camera);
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
		return;
	}

	// 前回の座標
	DirectX::XMFLOAT3 last = m_points.back();

	// 前回の座標との距離
	float dx = pos.x - last.x;
	float dz = pos.z - last.z;

	float distance = sqrtf(dx * dx + dz * dz);

	// 一定距離移動したら座標を保存
	//if (distance >= m_addDistance)
	//{
	//	// 新しい座標を保存
	//	m_points.push_back(pos);
	//	// 経過時間を初期化
	//	m_pointTimes.push_back(0.0f);
	//}


	// 一定距離未満なら座標を追加しない
	if (distance < m_addDistance)
	{
		return;
	}


	// 新しく追加した座標と既存の座標との比較
	// 最後の線分は隣接する線分と交差しないので、最後の線分を除いた座標との交差判定を行う
	if (m_points.size() >= 3)
	{
		for (int i = 0; i < (int)m_points.size() - 2; i++)
		{
			DirectX::XMFLOAT3 hitPos;
			
			// 交差したか判定
			if (CheckIntersection(
				m_points[i], m_points[i + 1],
				last, pos,
				hitPos))
			{
				// 交差した瞬間の座標を保存
				m_explosionPoints = m_points;
				m_explosionPoints.push_back(pos);


				// 軌跡をすべて削除
				m_points.clear();
				m_pointTimes.clear();
				m_intersectionPoints.clear();

				return;
			
			}


		
		}
	}

	// 交差していなければ座標を保存
	m_points.push_back(pos);
	m_pointTimes.push_back(0.0f);



	// 保存数が上限を超えたら古い座標を削除
	/*if (m_points.size() > MAX_POINTS)
	{
		m_points.erase(m_points.begin());
		m_pointTimes.erase(m_pointTimes.begin());
	}*/

	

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