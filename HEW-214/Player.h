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
	// ========================================
	// プレイヤーの基本情報
	// ========================================
	State m_state; // 現在の状態
	int m_Life;    // 現在のライフ

	
	// ========================================
	// モデル・アニメーション
	// ========================================
	Model* m_pModel;

	Model::AnimeNo m_idleAnime = Model::ANIME_NONE;
	Model::AnimeNo m_moveAnime = Model::ANIME_NONE;
	Model::AnimeNo m_currentAnime = Model::ANIME_NONE;


	// ========================================
	// 入力情報
	// ========================================
	bool m_prevRT;        // 前フレームRT入力状態
	bool m_nowRT;         // RTボタンが押されているか

	float m_stickDirX;   //X軸のスティックを保持
	float m_stickDirZ;	//Y軸のスティックを保持


	// ========================================
	// ダッシュ方向の矢印
	// ========================================
	float m_arrowAngle;  //矢印の回転速度
	bool m_showArrow;//矢印を表示するか


	// ========================================
	// ダッシュの基本情報
	// ========================================
	float m_dashDirX;       // ダッシュ方向X
	float m_dashDirZ;       // ダッシュ方向Z

	float m_dashDistance;   // 基準ダッシュ距離
	float m_dashSpeed;      // 現在のダッシュ速度
	float m_dashRemaining;  // 残りのダッシュ距離

	std::uint64_t m_dashId = 0; // ダッシュ識別番号


	// ========================================
	// ダッシュ移動予定
	// ========================================
	// このフレームで移動する予定の線分
	DirectX::XMFLOAT3 m_dashStepStart = {};
	DirectX::XMFLOAT3 m_dashStepEnd = {};

	// 移動前の座標
	DirectX::XMFLOAT3 m_dashPreviousPos{};

	// 有効な移動予定が存在するか
	bool m_hasDashStep = false;


	// ========================================
	// 自動ダッシュ
	// ========================================
	// ダッシュ未入力の経過時間
	float m_autoDashTimer = 0.0f;
	// 強制ダッシュまでの時間
	float m_autoDashInterval = 3.0f;


	// ========================================
	// 先行入力
	// ========================================
	bool m_hasDashBuffer = false;       // 先行入力が保存されているか
	float m_dashBufferTimer = 0.0f;     // 先行入力の残り有効時間

	float m_bufferDirX = 0.0f;          // 保存したダッシュ方向X
	float m_bufferDirZ = 0.0f;          // 保存したダッシュ方向Z


	// ========================================
	// プレイヤーの関連クラス
	// ========================================
	PlayerTrajectory* m_trajectory; // 軌跡管理
	Energy* m_pEnergy;              // エネルギー管理
	Combo* m_pCombo;                // コンボ管理


	// ========================================
	// 外部クラスへの参照
	// ========================================
	Camera* m_pCamera;              //カメラ
	WallManager* m_pWallManager;    // 壁管理
	
	
public:
	// ========================================
	// コンストラクタ・デストラクタ
	// ========================================
	Player();
	~Player();


	// ========================================
	// 基本更新・描画
	// ========================================
	void Update();
	void Draw();
	void DrawShadow(
		const DirectX::XMFLOAT4X4& lightView,
		const DirectX::XMFLOAT4X4& lightProjection
	);
	void DrawArrow();  //矢印の描画


	// ========================================
	// モデル
	// ========================================
	bool LoadFbx(const char* file);


	// ========================================
	// 状態管理
	// ========================================
	
	// 状態の設定
	void SetState(State state);
	// 状態の取得
	State GetState();


	// ========================================
	// ダッシュ処理
	// ========================================
	void StartDash(float dirX, float dirZ);
	void EndDash();

	void StopDashAt(const DirectX::XMFLOAT3& pos);

	void PrepareDashSegment(float distance); // 現在位置からダッシュ移動線分を作り直す
	void CommitDashStep(float t);
	void FinalizeDashStep();

	void ReflectDash(const DirectX::XMFLOAT3& normal);

	void AddDashDistance(float distance); // 反射後に残り移動距離を延長

	
	float GetDashRemaining() const;        // 残りダッシュ距離を取得
	float GetAddDishSpeed(float Addspeed); //ダッシュのスピードの獲得


	// ========================================
	// ダッシュ情報の取得
	// ========================================
	bool IsDashing()const;
	bool HasDashStep() const;

	std::uint64_t GetDashId() const;

	DirectX::XMFLOAT3 GetDashPreviousPos()const;

	const DirectX::XMFLOAT3& GetDashStepStart() const;
	const DirectX::XMFLOAT3& GetDashStepEnd() const;


	// ========================================
	// 自動ダッシュ
	// ========================================
	float GetAutoDashInterval() const;  //コンボに応じた強制ダッシュ猶予
	float GetAutoDashRemaining() const; //強制ダッシュまでの残り時間
	float GetAutoDashRatio() const;     //ゲージ用の割合(1.0->0.0f


	// ========================================
	// 当たり判定・ダメージ
	// ========================================
	int HitPlayer(Enemy** Enemys); //プレイヤーと敵が重なった時の処理

	void TakeDamage(int damage);
	int GetLife();
	
	
	// ========================================
	// エネルギー・コンボ
	// ========================================
	Energy* GetEnergy();
	bool IsOverHeated()const;

	Combo* GetCombo();


	// ========================================
	// 外部クラスの設定・取得
	// ========================================
	void SetCamera(Camera* camera); //カメラの設定

	void SetWallManager(WallManager* wallManager);
	WallManager* GetWallManager() const;
	
	
private:

	// ========================================
	// 毎フレームの初期化
	// ========================================
	void ResetFrameData();


	// ========================================
	// 入力処理
	// ========================================
	void UpdateInput();  // 入力処理全体の管理

	void UpdateKeyboardInput();   // キーボード入力の取得
	void UpdateControllerInput(); // コントローラー入力取得

	void SetInputDirection(       // 入力方向と矢印の設定
		float dirX, float dirZ
	);

	void UpdateDashInput();  // ダッシュ入力の判定
	void UpdateAutoDash();   // 自動ダッシュの更新

	
	// ========================================
	// 状態別更新処理
	// ========================================
	void UpdateState();  // 現在の状態に応じた更新

	void UpdateIdle();
	void UpdateMove();
	void UpdateDash();
	void UpdateDamage();
	void UpdateStun();
	void UpdateDead();

	// ダッシュ開始条件の判定
	bool CanStartDash() const;


	// ========================================
	// 先行入力
	// ========================================

	// 先行入力を保存
	void SaveDashBuffer(float dirX, float dirZ);

	// 先行入力を消去
	void ClearDashBuffer();

	// 先行入力の有効時間を更新
	void UpdateDashBuffer();

	// 保存された先行入力からダッシュを開始
	bool TryStartBufferedDash();


	// ========================================
	// アニメーション
	// ========================================
	void ChangeAnimation(Model::AnimeNo anime, bool loop);


	// ========================================
	// ダッシュ速度管理
	// ========================================

	// 加速処理と今フレームの移動距離計算
	float UpdateDashSpeed(float dt);
	
};