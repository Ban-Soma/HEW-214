#pragma once
#include <DirectXMath.h>
#include <vector>
#include "TrajectoryRenderer.h"
#include <random>
#include "EffekseerManager.h"
#include <deque>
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
	DirectX::XMFLOAT3 m_pos;//À•W
	DirectX::XMFLOAT3  m_scale;//Šg‘å—¦

	// ‹OÕ‚ÌÀ•W‚ğ•Û‘¶
	std::vector<DirectX::XMFLOAT3> m_points;

	// ŠeÀ•W‚ª’Ç‰Á‚³‚ê‚Ä‚©‚ç‚ÌŒo‰ßŠÔ‚ğ•Û‘¶
	std::vector<float> m_pointTimes;

	// ”š”­‚·‚é‹OÕ‚ÌÀ•W‚ğ•Û‘¶
	// ”š”j‘Ò‚¿‚Ì‹OÕ
	std::deque<std::vector<DirectX::XMFLOAT3>>m_pendingExplosionPaths;

	// ”š”j’†‚Ì–¢’Ê‰ß‹OÕ
	std::vector<DirectX::XMFLOAT3> m_burningPoints;

	// ”­Œõ‹OÕ‚Ì•`‰æ—p
	std::vector<float> m_highlightTimes;

	// Œğ·‚µ‚½êŠ
	std::vector<DirectX::XMFLOAT3> m_intersectionPoints;

	// ‹OÕ‚ÌÅ‘å•Û‘¶”
	static const int MAX_POINTS = 100;

	// ‹OÕ‚ğ’Ç‰Á‚·‚éŠÔŠu
	float m_addDistance;
	// ‹OÕ‚ªc‚éŠÔ
	float m_lifeTime;

	//‹OÕ•`‰æ—p
	TrajectoryRenderer m_renderer;
	float m_visualTime = 0.0f;
	EffekseerManager* m_pEffekseer = nullptr;
	
	std::vector<TrailSpark> m_trailSparks;
	float m_sparkTimer = 0.0f;

	// •ú“d”­¶ŠÔŠu
	float m_sparkInterval = 0.12f;

	// •ú“dˆÊ’u‚Ì—”¶¬
	std::mt19937 m_sparkRandom{ 12345u };
private:
	// ‚QŸŒ³‚ÌŠOÏ
	static float Cross2D(float ax, float az, float bx, float bz);

	// ‹OÕ‚ÌŒğ·”»’è
	static bool CheckIntersection(
		const DirectX::XMFLOAT3& startA,
		const DirectX::XMFLOAT3& endA, 
		const DirectX::XMFLOAT3& startB, 
		const DirectX::XMFLOAT3& endB, 
		DirectX::XMFLOAT3& intersection);

	// •ú“d‚ğ‚·‚×‚Ä’â~
	void StopAllTrailSparks();
	void EffectUpdate(float dt);
	
public:
	PlayerTrajectory();
	~PlayerTrajectory();

	//XVˆ—
	void Update();
	//•`‰æˆ—
	//void Draw();
	void Draw(Camera* camera);
	//À•W‚Ìİ’è
	void SetPos(float x, float y, float z);
	//Šg‘å—¦‚Ìİ’è
	void SetScale(float x, float y, float z);
	//À•W‚Ìæ“¾
	DirectX::XMFLOAT3 GetPos();
	//‘å‚«‚³‚Ìæ“¾
	DirectX::XMFLOAT3 GetScale();

	// ‹OÕ‚ÌÀ•W‚ğ’Ç‰Á
	void AddPoint(DirectX::XMFLOAT3 pos);

	// ”š”­‚·‚é‹OÕ‚ÌÀ•W‚ğæ“¾
	const std::vector<DirectX::XMFLOAT3>& GetExplosionPoints() const;

	// ”š”­—p‚Ì‹OÕÀ•W‚ğƒNƒŠƒA
	void ClearExplosionPoints();


	void SetEffekseerManager(EffekseerManager* manager);
	// ”š”j‚Ìisó‹µ‚ğ‹OÕ‚É”½‰f
	void SetBurningTrail(const std::vector<DirectX::XMFLOAT3>& points,size_t segmentIndex,const DirectX::XMFLOAT3& pos);
};
