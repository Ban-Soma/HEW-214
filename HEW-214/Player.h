#pragma once
#include <DirectXMath.h>
#include <GameObject.h>
#include "PlayerTrajectory.h"
#include "Model.h"
#include "Camera.h"
#include "Combo.h"
#include "Energy.h"
#include "WallManager.h"
#include <cstdint>
#include "PlayerAfterimage.h"
#include "EnergyOrb.h"
#include "Fever.h"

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
		STUN,   // 行動不能（エネルギー切れなど）
		DEAD,   // 死亡
	};

private:
	// ========================================
	// プレイヤーの基本情報
	// ========================================
	State m_state; // 現在の状態
	int m_Life;    // 現在のライフ

	// 被弾時の点滅
	float m_damageFlashTimer = 0.0f; // 点滅の残り時間
	bool m_isVisible = true;         // モデルの表示状態


	// ========================================
	// モデル・アニメーション
	// ========================================
	Model* m_pModel;

	Model::AnimeNo m_idleAnime = Model::ANIME_NONE;
	Model::AnimeNo m_moveAnime = Model::ANIME_NONE;
	Model::AnimeNo m_dashAnime = Model::ANIME_NONE;
	Model::AnimeNo m_currentAnime = Model::ANIME_NONE;


	// ========================================
	// 入力情報
	// ========================================
	bool m_prevRT;       // 前フレームのRT入力状態
	bool m_nowRT;        // RTボタンが押されているか

	float m_stickDirX;   // X軸の入力方向を保持
	float m_stickDirZ;   // Z軸の入力方向を保持

	// フィーバー発動用ボタン
	bool m_prevFeverButton = false; // 前フレーム
	bool m_nowFeverButton = false;  // 現在フレーム

	// ========================================
	// ダッシュ方向・矢印
	// ========================================
	float m_arrowAngle; // 矢印の回転角度
	bool m_showArrow;   // 方向入力があるか
	bool m_showDashPreview = false;
	DirectX::XMFLOAT3 m_dashPreviewPos = {};
	DirectX::XMFLOAT3 m_dashPreviewRotation = {};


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
	bool m_hasDashBuffer = false;   // 先行入力が保存されているか
	float m_dashBufferTimer = 0.0f; // 先行入力の残り有効時間

	float m_bufferDirX = 0.0f;      // 保存したダッシュ方向X
	float m_bufferDirZ = 0.0f;      // 保存したダッシュ方向Z


	// ========================================
	// プレイヤーの関連クラス
	// ========================================
	PlayerTrajectory* m_trajectory; // 軌跡管理
	Energy* m_pEnergy;              // エネルギー管理
	EnergyOrb m_energyOrb;
	Combo* m_pCombo;                // コンボ管理
	PlayerAfterimage m_afterimage;	//残像エフェクト
	Fever m_fever;                  // フィーバータイム

	// ========================================
	// 外部クラスへの参照
	// ========================================
	Camera* m_pCamera;              // カメラ
	WallManager* m_pWallManager;    // 壁管理


	

	EffekseerManager* m_pEffekseer = nullptr;

	
	int m_dashEffectHandle = -1;
	int m_overHeatEffectHandle = -1;
	int m_forceEffectHandle = -1;
	void StopEffectHandle(int& handle);

	float m_clearActionTimer = 0.0f;
	float m_clearActionDuration = 0.7f;
	float m_clearStartY = 0.0f;
	float m_clearJumpHeight = 0.8f;
	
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

	void UpdateDashPreview(); // ダッシュ到着地点の予測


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

	//回復
	void Heal(int amount);


	// ========================================
	// ダッシュ処理
	// ========================================
	void StartDash(float dirX, float dirZ);
	void EndDash();

	void StopDashAt(const DirectX::XMFLOAT3& pos);

	// 現在位置からダッシュ移動予定の線分を作成
	void PrepareDashSegment(float distance);

	void CommitDashStep(float t);
	void FinalizeDashStep();

	void ReflectDash(const DirectX::XMFLOAT3& normal);

	// 反射後に残り移動距離を延長
	void AddDashDistance(float distance);

	// 残りダッシュ距離を取得
	float GetDashRemaining() const;

	// 基準ダッシュ距離の増加
	float GetAddDishSpeed(float Addspeed);

	
	
	void SetEffekseerManager(EffekseerManager* manager);


	void UpdateDashEffectPosition();
	void UpdateOverHeatEffect();

	void ResetDashSpeed();


	// ========================================
	// ダッシュ情報の取得
	// ========================================
	bool IsDashing() const;
	bool HasDashStep() const;

	std::uint64_t GetDashId() const;

	DirectX::XMFLOAT3 GetDashPreviousPos() const;

	const DirectX::XMFLOAT3& GetDashStepStart() const;
	const DirectX::XMFLOAT3& GetDashStepEnd() const;


	// ========================================
	// 自動ダッシュ
	// ========================================

	// コンボに応じた強制ダッシュの間隔
	float GetAutoDashInterval() const;

	// 強制ダッシュまでの残り時間
	float GetAutoDashRemaining() const;

	// ゲージ用の割合（1.0f～0.0f）
	float GetAutoDashRatio() const;


	// ========================================
	// 当たり判定・ダメージ
	// ========================================

	// プレイヤーと敵が重なった時の処理
	int HitPlayer(Enemy** Enemys);
	//プレイヤーが死んだとき倒れる
	void DeadPlayerAction();
	void TakeDamage(int damage);
	int GetLife() const;


	// ========================================
	// エネルギー・コンボ
	// ========================================
	Energy* GetEnergy();
	const Energy* GetEnergy() const;

	bool IsOverHeated() const;

	Combo* GetCombo();

	// ========================================
	// フィーバータイム
	// ========================================
	Fever* GetFever();
	const Fever* GetFever() const;

	bool IsFever() const;


	// ========================================
	// 外部クラスの設定・取得
	// ========================================
	void SetCamera(Camera* camera); // カメラの設定
	float GetRotationY() const;

	void StartClearAction();
	void UpdateClearAction(float deltaTime);
	bool IsClearActionFinished() const;

	void SetWallManager(WallManager* wallManager);
	WallManager* GetWallManager() const;

	PlayerAfterimage* GetPlayerAfterimage();
private:
	// ========================================
	// 毎フレームの初期化
	// ========================================
	void ResetFrameData();


	// ========================================
	// 入力処理
	// ========================================
	void UpdateInput();           // 入力処理全体の管理

	void UpdateKeyboardInput();   // キーボード入力の取得
	void UpdateControllerInput(); // コントローラー入力の取得

	// 入力方向と矢印の設定
	void SetInputDirection(
		float dirX, float dirZ
	);

	void UpdateDashInput(); // ダッシュ入力の判定
	void UpdateAutoDash();  // 自動ダッシュの更新


	// ========================================
	// 状態別更新処理
	// ========================================
	void UpdateState(); // 現在の状態に応じた更新

	void UpdateIdle();
	void UpdateMove();
	void UpdateDash();
	void UpdateDamage();
	void UpdateStun();
	void UpdateDead();

	// ダッシュ開始条件の判定
	bool CanStartDash() const;

	// フィーバー更新処理
	void UpdateFever();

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

	void UpdateDamageFlash();
	void UpdateDamageEffect();

	// ========================================
	// ダッシュ速度管理
	// ========================================

	// 加速・減速処理と今フレームの移動距離計算
	float UpdateDashSpeed(float dt);

	//DirectX::XMFLOAT3 m_dashPreviousPos{};	
public:
	// ========================================
	// 爆破する軌跡の管理
	// ========================================
	
	// 爆発用軌跡の座標を取得
	const std::vector<DirectX::XMFLOAT3>& GetExplosionPoints() const;

	// 爆発用軌跡の座標をクリア
	void ClearExplosionPoints();

	void SetBurningTrail(const std::vector<DirectX::XMFLOAT3>& points,size_t segmentIndex,const DirectX::XMFLOAT3& pos);
};