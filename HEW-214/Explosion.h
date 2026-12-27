#pragma once
#include <DirectXMath.h>
#include <vector>

class Player;
class EnemyManager;
class EffekseerManager;
class CombatSystem;
class Enemy;

class Explosion
{
private:
	
	int m_currentIndex; // 爆発の寿命
	float m_timer; // 経過時間
	float m_interval; // 爆破間隔

	int m_segmentIndex; // 爆発が現在進んでいる区間
	float m_segmentT; // 区間内の進行速度
	float m_speed; // 爆発の進行速度

	float m_effectScale; // エフェクトの大きさ
	float m_effectSpeed; // エフェクトが進む速さ

	std::vector<DirectX::XMFLOAT3> m_points;

	std::vector<Enemy* > m_hitEnemies; // 爆発が当たった敵
	bool m_isActive;

	int m_explosionEffectHandle = -1;
    DirectX::XMFLOAT3 m_visualPos{};
    float m_visualTime = 0.0f;
    float m_retryTimer = 0.0f;

public:
	Explosion();
	~Explosion();
	
	// 更新処理
	void Update(Player* player, CombatSystem* enemyManager, EffekseerManager* effekseer);
	// 描画処理
	void Draw();
	// 爆発の始点
	void Start(const std::vector<DirectX::XMFLOAT3> points);
	// 
	void CheckStart(Player* player);
	bool IsActive() const;
    void Cancel(EffekseerManager* effekseer);
	



};
