#pragma once
#include <DirectXMath.h>
#include <vector>
#include "TrajectoryRenderer.h"
#include <random>
#include "EffekseerManager.h"
#include <deque>

#include <algorithm>

class Player;
class Camera;


class PlayerTrajectory
{
private:
	struct TrailSpark
	{
		Effekseer::Handle handle = -1;
		float remainingLife = 0.0f;
	};

private:
	DirectX::XMFLOAT3 m_pos;//座標
	DirectX::XMFLOAT3  m_scale;//拡大率

	// 軌跡の座標を保存
	std::vector<DirectX::XMFLOAT3> m_points;

	// 各座標が追加されてからの経過時間を保存
	std::vector<float> m_pointTimes;

	// 爆発する軌跡の座標を保存
	// 爆破待ちの軌跡
	std::deque<std::vector<DirectX::XMFLOAT3>>m_pendingExplosionPaths;

	// 爆破中の未通過軌跡
	std::vector<DirectX::XMFLOAT3> m_burningPoints;

	// 発光軌跡の描画用
	std::vector<float> m_highlightTimes;

	// 交差した場所
	std::vector<DirectX::XMFLOAT3> m_intersectionPoints;

	// 軌跡の最大保存数
	static const int MAX_POINTS = 100;

	// 軌跡を追加する間隔
	float m_addDistance;
	// 軌跡が残る時間
	float m_lifeTime;

	//軌跡描画用
	TrajectoryRenderer m_renderer;
	float m_visualTime = 0.0f;
	EffekseerManager* m_pEffekseer = nullptr;
	
	std::vector<TrailSpark> m_trailSparks;
	float m_sparkTimer = 0.0f;

	// 放電発生間隔
	float m_sparkInterval = 0.12f;

	// 放電位置の乱数生成
	std::mt19937 m_sparkRandom{ 12345u };

	// 軌跡の消滅処理
	float m_fadeDistance = 0.0f; // 消滅境界の位置
	float m_trailDistanceOffset = 0.0f;
	float m_fadeSpeed = 5.0f; // 透明化の速度
	float m_fadeWidth = 3.0f; // 透明化の範囲

	float m_fadeDelay = 2.0f; // 透明化が始まるまでの時間
	float m_fadeDelayTimer = 0.0f; // 透明化開始までの経過時間

	float m_pointFadeDelay = 2.0f; // 各ポイントの透明化が始まるまでの時間
	float m_pointFadeDuration = 2.0f; // 透明化にかかる時間

	std::vector<float> m_fadePointTimer; // 各ポイントのフェード用経過時間
	std::vector<float> m_highlightFadeTimes; // ポイントごとのフェードも適用しない
private:
	// ２次元の外積
	static float Cross2D(float ax, float az, float bx, float bz);

	// 軌跡の交差判定
	static bool CheckIntersection(
		const DirectX::XMFLOAT3& startA,
		const DirectX::XMFLOAT3& endA, 
		const DirectX::XMFLOAT3& startB, 
		const DirectX::XMFLOAT3& endB, 
		DirectX::XMFLOAT3& intersection);

	// 放電をすべて停止
	void StopAllTrailSparks();
	void EffectUpdate(float dt);

	// 軌跡の消滅速度の設定
	void SetFadeSpeed(float speed);

	// フェード幅を設定
	void SetFadeWidth(float width);
	
public:
	PlayerTrajectory();
	~PlayerTrajectory();

	//更新処理
	void Update();
	//描画処理
	//void Draw();
	void Draw(Camera* camera);
	//座標の設定
	void SetPos(float x, float y, float z);
	//拡大率の設定
	void SetScale(float x, float y, float z);
	//座標の取得
	DirectX::XMFLOAT3 GetPos();
	//大きさの取得
	DirectX::XMFLOAT3 GetScale();

	// 軌跡の座標を追加
	void AddPoint(DirectX::XMFLOAT3 pos);

	// 爆発する軌跡の座標を取得
	const std::vector<DirectX::XMFLOAT3>& GetExplosionPoints() const;

	// 爆発用の軌跡座標をクリア
	void ClearExplosionPoints();


	void SetEffekseerManager(EffekseerManager* manager);
	// 爆破の進行状況を軌跡に反映
	void SetBurningTrail(const std::vector<DirectX::XMFLOAT3>& points,size_t segmentIndex,const DirectX::XMFLOAT3& pos);
};
