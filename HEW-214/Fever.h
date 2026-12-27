#pragma once

class Fever
{
public:
	// 更新処理
	void Update(float deltaTIme);

	// 敵撃破時のゲージ加算
	void OnEnemyKilled(int count = 1);

	// フィーバー開始
	bool Start();
	// フィーバー終了
	void End();

	// ゲージの取得
	float GetFever() const;
	// ゲージの割合取得
	float GetFeverRatio() const;

	// 残り時間取得
	float GetRemainingTime() const;

	// 発動可能か
	bool CanActivate() const;
	// フィーバー中か
	bool IsActive() const;

	//フィーバーゲージの加算
	float AddFever(float);
private:
	float m_fever = 0.0f;
	float m_remainingTime = 0.0f;
	bool m_isActive = false;
};