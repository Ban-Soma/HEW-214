#pragma once
#include "Camera.h"

//デバッグ用カメラ
class CameraDebug : public Camera {
private:
	float m_radXZ; //カメラの横回転
	float m_radY; //カメラの縦回転
	float m_radius; //カメラと注視点の距離
	// 前フレームのプレイヤー座標
	DirectX::XMFLOAT3 m_previousPlayerPos = {};
	// カメラが追いかける目標位置
	DirectX::XMFLOAT3 m_followTarget = {};
	// 追従初期化済みか
	bool m_followInitialized = false;
public:
	//コンストラクタ
	CameraDebug();
	//デストラクタ
	~CameraDebug();
	//更新処理
	void Update() final;
	void FollowPlayer(const DirectX::XMFLOAT3& playerPos,bool isDashing) override;
};