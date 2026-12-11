#pragma once
#include <DirectXMath.h>
#include <vector>

class Player;

class PlayerTrajectory
{
private:
	DirectX::XMFLOAT3 m_pos;//座標
	DirectX::XMFLOAT3  m_scale;//拡大率

	// 軌跡の座標を保存
	std::vector<DirectX::XMFLOAT3> m_points;

	// 各座標が追加されてからの経過時間を保存
	std::vector<float> m_pointTimes;

	// 爆発する軌跡の座標を保存
	std::vector<DirectX::XMFLOAT3> m_explosionPoints;

	// 交差した場所
	std::vector<DirectX::XMFLOAT3> m_intersectionPoints;

	// 軌跡の最大保存数
	static const int MAX_POINTS = 100;

	// 軌跡を追加する間隔
	float m_addDistance;

	// ２次元の外積
	static float Cross2D(float ax, float az, float bx, float bz);

	// 軌跡の交差判定
	static bool CheckIntersection(
		const DirectX::XMFLOAT3& startA,
		const DirectX::XMFLOAT3& endA, 
		const DirectX::XMFLOAT3& startB, 
		const DirectX::XMFLOAT3& endB, 
		DirectX::XMFLOAT3& intersection);

	// 軌跡が残る時間
	float m_lifeTime;


public:
	PlayerTrajectory();
	~PlayerTrajectory();

	//更新処理
	void Update();
	//描画処理
	void Draw();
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

};
