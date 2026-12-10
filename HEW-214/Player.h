#pragma once
#include <DirectXMath.h>
#include <GameObject.h>
#include"PlayerTrajectory.h"
#include "Model.h"
#include "Camera.h"
#include "Combo.h"
#include "Energy.h"
#include "WallManager.h"
#include <cstdint>

class Enemy;
class EffekseerManager;

class Player : public GameObject {
public:
	// プレイヤーの状態
	enum State {
		IDLE,   // 待機
		MOVE,   // 通常移動
		DASH,   // ダッシュ
		DAMAGE, // 被弾
		STUN,   // 行動不能(エネルギー切れなど？)
		DEAD,   // 死亡
	};

private:
	State m_state; // 現在の状態

	Model* m_pModel;
	Model::AnimeNo m_idleAnime = Model::ANIME_NONE;
	Model::AnimeNo m_moveAnime = Model::ANIME_NONE;
	Model::AnimeNo m_dashAnime = Model::ANIME_NONE;
	Model::AnimeNo m_currentAnime = Model::ANIME_NONE;

	WallManager* m_pWallManager;
	//DirectX::XMFLOAT3 m_pos;//座標
	//DirectX::XMFLOAT3  m_scale;//拡大率
	// ダッシュ用
	float m_dashDirX;      // 移動方向X
	float m_dashDirZ;      // 移動方向Z
	float m_dashDistance;  // ダッシュ距離
	float m_dashSpeed;    // 1フレームの移動量
	float m_dashRemaining; // 残りの移動距離
	bool m_prevRT;        // 前フレームRT入力状態
	bool m_nowRT;         // RTボタンが押されているか
	// このフレームで移動する予定の線分
	DirectX::XMFLOAT3 m_dashStepStart = {};
	DirectX::XMFLOAT3 m_dashStepEnd = {};
	bool m_hasDashStep = false;
	// ダッシュ未入力の経過時間
	float m_autoDashTimer = 0.0f;
	// 強制ダッシュまでの時間
	float m_autoDashInterval = 3.0f;
	

	//矢印
	float m_arrowAngle;  //矢印の回転速度
	float m_stickDirX;   //X軸のスティックを保持
	float m_stickDirZ;	//Y軸のスティックを保持
	bool m_showArrow;//矢印を表示するか
	int m_Life;

	// 軌跡
	PlayerTrajectory* m_trajectory;
	//カメラ
	Camera* m_pCamera; //カメラ
	Energy* m_pEnergy;

	std::uint64_t m_dashId = 0;
	// Effekseer管理クラス
	EffekseerManager* m_pEffekseer = nullptr;

	// ダッシュ中のエフェクトのハンドル
	int m_dashEffectHandle = -1;
	Combo* m_pCombo;
public:
	Player();
	~Player();
	//更新処理
	void Update();
	//描画処理
	void Draw();
	void DrawShadow(
		const DirectX::XMFLOAT4X4& lightView,
		const DirectX::XMFLOAT4X4& lightProjection
	);
	//矢印の描画
	void DrawArrow();
	//プレイヤーと敵が重なった時の処理
	int HitPlayer(Enemy** Enemys);
	//カメラの設定
	void SetCamera(Camera* camera);

	bool LoadFbx(const char* file);

	// 状態の設定
	void SetState(State state);
	// 状態の取得
	State GetState();

	Energy* GetEnergy();
	const Energy* GetEnergy()const;
	bool IsOverHeated()const;
	std::uint64_t GetDashId() const;
	void SetWallManager(WallManager* wallManager);
	Combo* GetCombo();
	

	DirectX::XMFLOAT3 GetDashPreviousPos()const;
	void FinalizeDashStep();
	void StopDashAt(const DirectX::XMFLOAT3& pos);
	bool IsDashing()const;
	bool HasDashStep() const;
	const DirectX::XMFLOAT3& GetDashStepStart() const;
	const DirectX::XMFLOAT3& GetDashStepEnd() const;
	WallManager* GetWallManager() const;
	void CommitDashStep(float t);
	void StartDash(float dirX, float dirZ);
	void ReflectDash(const DirectX::XMFLOAT3& normal);
	// 現在位置からダッシュ移動線分を作り直す
	void PrepareDashSegment(float distance);

	// 反射後に残り移動距離を延長
	void AddDashDistance(float distance);

	// 残りダッシュ距離を取得
	float GetDashRemaining() const;
	//ダッシュのスピードの獲得
	float GetAddDishSpeed(float Addspeed);
	
	void EndDash();
	void SetEffekseerManager(EffekseerManager* manager);

	// ダッシュエフェクトの位置更新
	void UpdateDashEffectPosition();
	void TakeDamage(int damage);
	int GetLife() const;
	//コンボに応じた強制ダッシュ猶予
	float GetAutoDashInterval() const;	
	//強制ダッシュまでの残り時間
	float GetAutoDashRemaining() const;
	//ゲージ用の割合(1.0->0.0f
	float GetAutoDashRatio() const;	
private:
	// 状態別の更新処理
	void UpdateIdle();
	void UpdateMove();
	void UpdateDash();
	void UpdateDamage();
	void UpdateStun();
	void UpdateDead();
	void ChangeAnimation(Model::AnimeNo anime, bool loop);
	DirectX::XMFLOAT3 m_dashPreviousPos{};
};