#pragma once
//カメラの基本クラス
#include <DirectXMath.h>

class Camera {
protected:
	DirectX::XMFLOAT3 m_pos; //座標
	DirectX::XMFLOAT3 m_look; //注視点
	DirectX::XMFLOAT3 m_up; //上方ベクトル
	float m_fovy; //画角
	float m_aspect; //アスペクト比
	float m_near; //ニアグリップ
	float m_far; //ファーグリップ
	float m_shakeDuration = 0.0f;
	float m_shakeRemaining = 0.0f;
	float m_shakeIntensity = 0.0f;
	float m_shakePhase = 0.0f;
	DirectX::XMFLOAT3 m_shakeOffset = { 0.0f, 0.0f, 0.0f };

	// 終了演出用カメラ
	bool m_isResultCamera = false;
	// 演出時間
	float m_resultCameraTimer = 0.0f;
	float m_resultCameraDuration = 0.8f;
	// 演出開始時のカメラ情報
	float m_resultStartAngle  = 0.0f;
	float m_resultStartRadius = 0.0f;
	float m_resultStartHeight = 0.0f;
	DirectX::XMFLOAT3 m_resultStartLook = {};
	// 演出終了時のカメラ情報
	float m_resultTargetAngle  = 0.0f;
	float m_resultTargetRadius = 4.0f;
	float m_resultTargetHeight = 2.0f;
	DirectX::XMFLOAT3 m_resultPlayerPos = {};
	DirectX::XMFLOAT3 m_resultTargetLook = {};
	// 開始演出用カメラの情報
	bool m_isIntroCamera = false;
	float m_introCameraTimer = 0.0f;
	float m_introCameraDuration = 1.8f;
	// 通常プレイ時のカメラ情報
	DirectX::XMFLOAT3 m_introNormalPos = {};
	DirectX::XMFLOAT3 m_introNormalLook = {};
	

public:
	//コンストラクタ
	Camera();
	//デストラクタ
	virtual ~Camera(); //継承を行うならデストラクタにはvirtualをつける
	//更新処理
	virtual void Update() = 0;
	//ビュー変換行列の取得（デフォルトでは転置済みの行列を計算
	DirectX::XMFLOAT4X4 GetViewMatrix(bool transpose = true);
	//プロジェクション変換行列の取得(デフォルトでは転置済みの行列を計算
	DirectX::XMFLOAT4X4 GetProjectionMatrix(bool transpose = true);
	//座標の取得
	DirectX::XMFLOAT3 GetPos();
	//注視点の取得
	DirectX::XMFLOAT3 GetLook();

	//注視点のセット
	void SetLook(DirectX::XMFLOAT3);

	virtual void FollowPlayer(const DirectX::XMFLOAT3& playerPos,bool isDashing);

	void StartShake(float intensity, float duration);
	void UpdateShake(float deltaTime);

	// 終了演出用カメラ　開始・更新・移動完了判定
	void StartResultCamera(const DirectX::XMFLOAT3& playerPos,float playerRotationY);
	void UpdateResultCamera(float deltaTime);
	bool IsResultCameraFinished() const;

	// 開始演出用カメラ
	void StartIntroCamera(const DirectX::XMFLOAT3& playerPos, float playerRotateY);
	void UpdateIntroCamera(float deltaTime);
};