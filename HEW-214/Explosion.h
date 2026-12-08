#pragma once
#include <DirectXMath.h>

class Explosion
{
private:
	DirectX::XMFLOAT3 m_pos; // 座標
	DirectX::XMFLOAT3 m_scale; // 拡大率
	float m_lifeTime; // 爆発の寿命
	float m_timer; // 経過時間

public:
	Explosion();
	~Explosion();
	void Reset(const DirectX::XMFLOAT3& pos, float lifeTime);
	// 更新処理
	void Update();
	// 描画処理
	void Draw();
	
	bool IsAlive() const;



};
