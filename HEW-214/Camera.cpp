#include "Defines.h"
#include "Camera.h"
#include <cmath>
#include <algorithm>

Camera::Camera()
	:m_pos{CAMERA_m_POS_x,CAMERA_m_POS_y,CAMERA_m_POS_z}
	,m_look{ CAMERA_m_LOOK_x,CAMERA_m_LOOK_y,CAMERA_m_LOOK_z}
	,m_up{CAMERA_m_UP_x,CAMERA_m_UP_y,CAMERA_m_UP_z}
	,m_fovy(DirectX::XMConvertToRadians(60.0f))//角度をラジアン角に変更する関数
	,m_aspect(16.0f / 9.0f)
	,m_near(CMETER(30.0f))
	,m_far(METER(100.0f))
{
}

Camera::~Camera()
{
}

DirectX::XMFLOAT4X4 Camera::GetViewMatrix(bool transpose)
{
	using namespace DirectX;
	//カメラ向きから方向の取得
	const XMVECTOR eye = XMLoadFloat3(&m_pos);
	const XMVECTOR target = XMLoadFloat3(&m_look);

	const XMVECTOR forward = XMVector3Normalize(target - eye);
	const XMVECTOR up = XMVectorSet(0, 1, 0, 0);

	const XMVECTOR right = XMVector3Normalize(XMVector3Cross(up, forward));

	const XMVECTOR shake = right * m_shakeOffset.x + up * m_shakeOffset.y;
	//ビュー変換行列の作成
	const XMMATRIX view = XMMatrixLookAtLH(eye+shake,target+shake,up);

	const XMMATRIX result = transpose ? XMMatrixTranspose(view) : view;
	
	//読み取りデータに変換
	DirectX::XMFLOAT4X4 mat;
	DirectX::XMStoreFloat4x4(&mat,result);

	//計算結果を取得
	return mat;
}

DirectX::XMFLOAT4X4 Camera::GetProjectionMatrix(bool transpose)
{
	//プロジェクション変換行列の作成
	DirectX::XMMATRIX proj;
	proj = DirectX::XMMatrixPerspectiveFovLH(m_fovy,m_aspect,m_near,m_far);
	if (transpose)
	{
		proj = DirectX::XMMatrixTranspose(proj);
	}

	//読み取りデータに変換
	DirectX::XMFLOAT4X4 mat;
	DirectX::XMStoreFloat4x4(&mat, proj);

	//計算結果を取得
	return mat;
}

DirectX::XMFLOAT3 Camera::GetPos()
{
	return m_pos;
}

DirectX::XMFLOAT3 Camera::GetLook()
{
	return m_look;
}

void Camera::SetLook(DirectX::XMFLOAT3 SetLook)
{
	m_look = SetLook;
}

void Camera::FollowPlayer(const DirectX::XMFLOAT3& playerPos,bool isDashing)
{
	
}

void Camera::StartShake(float intensity, float duration)
{
	if(intensity<=0.0f || duration <= 0.0f)
	{
		return;
	}
	m_shakeIntensity = (std::max)(m_shakeIntensity, intensity);
	m_shakeDuration = duration;
	m_shakeRemaining = duration;
}

void Camera::UpdateShake(float deltaTime)
{
	m_shakeOffset = { 0.0f, 0.0f, 0.0f };
	if (m_shakeRemaining <= 0.0f)return ;
	m_shakeRemaining = (std::max)(0.0f, m_shakeRemaining - deltaTime);
	m_shakePhase += deltaTime;

	const float fade = m_shakeRemaining / m_shakeDuration;

	const float strength = m_shakeIntensity * fade;

	const float shakeX = sinf(m_shakePhase * 95.0f) * strength;
	const float shakeY = cosf(m_shakePhase * 130.0f) * strength*0.6f;

	m_shakeOffset.x = shakeX;
	m_shakeOffset.y = shakeY;	
}

void Camera::StartResultCamera(const DirectX::XMFLOAT3& playerPos, float playerRotationY)
{
	using namespace DirectX;

	m_isResultCamera = true;
	m_resultCameraTimer = 0.0f;

	// プレイヤーの座標を保存
	m_resultPlayerPos = playerPos;
	// 現在の注視点を保存
	m_resultStartLook = m_look;
	// プレイヤーから見た現在のカメラ位置
	const float dx = m_pos.x - playerPos.x;
	const float dz = m_pos.z - playerPos.z;
	// 現在カメラの角度・距離・高さ
	m_resultStartAngle = atan2f(dx, dz);
	m_resultStartRadius = sqrtf(dx * dx + dz * dz);
	m_resultStartHeight = m_pos.y - playerPos.y;
	// プレイヤーの正面を目標角度にする
	m_resultTargetAngle = playerRotationY;
	// 最短方向に回り込むため角度補正
	float angleDifference = m_resultTargetAngle - m_resultStartAngle;
	angleDifference = XMScalarModAngle(angleDifference);
	m_resultTargetAngle = m_resultStartAngle + angleDifference;
	
	// 演出終了時のカメラ位置設定
	m_resultTargetRadius = METER(4.0f);
	m_resultTargetHeight = METER(2.0f);
	// プレイヤーの中心を注視
	m_resultTargetLook = playerPos;
	m_resultTargetLook.y += METER(0.8f);

	// カメラシェイクを解除
	m_shakeRemaining = 0.0f;
	m_shakeIntensity = 0.0f;
	m_shakeOffset = { 0.0f,0.0f,0.0f };
}

void Camera::UpdateResultCamera(float deltaTime)
{
	if (!m_isResultCamera)
		return;

	m_resultCameraTimer += deltaTime;

	m_resultCameraTimer = (std::min)(m_resultCameraTimer, m_resultCameraDuration);
	// 演出の進行度0.0-1.0
	float t = m_resultCameraTimer / m_resultCameraDuration;
	// SmmothStepによる補間
	t = t * t * (3.0f - 2.0f * t);
	// カメラの角度を補間
	const float angle = m_resultStartAngle +
		(m_resultTargetAngle - m_resultStartAngle) * t;
	// カメラの距離を補間
	const float radius = m_resultStartRadius +
		(m_resultTargetRadius - m_resultStartRadius) * t;
	// カメラの高さを補間
	const float height = m_resultStartHeight +
		(m_resultTargetHeight - m_resultStartHeight) * t;

	// カメラの位置の計算
	m_pos.x = m_resultPlayerPos.x + sinf(angle) * radius;
	m_pos.y = m_resultPlayerPos.y + height;
	m_pos.z = m_resultPlayerPos.z + cosf(angle) * radius;

	// 注視点の補間
	m_look.x = m_resultStartLook.x +
		(m_resultTargetLook.x - m_resultStartLook.x) * t;
	m_look.y = m_resultStartLook.y +
		(m_resultTargetLook.y - m_resultStartLook.y) * t;
	m_look.z = m_resultStartLook.z +
		(m_resultTargetLook.z - m_resultStartLook.z) * t;

}

bool Camera::IsResultCameraFinished() const
{
	return m_isResultCamera && m_resultCameraTimer >= m_resultCameraDuration;
}

void Camera::StartIntroCamera(const DirectX::XMFLOAT3& playerPos, float playerRotateY)
{
	// 通常プレイ時のカメラ位置を保存
	m_introNormalPos = m_pos;
	m_introNormalLook = m_look;
	// 終了演出用カメラの設定を再利用
	StartResultCamera(playerPos, playerRotateY);
	// 開始演出用の初期化
	m_isIntroCamera = true;
	m_introCameraTimer = 0.0f;
	// 終了演出用カメラのフラグを解除
	m_isResultCamera = false;

	// 補間開始時点のカメラ位置を設定
	UpdateIntroCamera(0.0f);
}

void Camera::UpdateIntroCamera(float deltaTime)
{
	if (!m_isIntroCamera)
		return;

	// 経過時間を加算＆急激なカメラ移動防止
	m_introCameraTimer += (std::min)(deltaTime,1.0f / 30.0f);
	// カメラ移動終了
	if (m_introCameraTimer >= m_introCameraDuration)
	{
		m_introCameraTimer = m_introCameraDuration;

		// 通常プレイ時の位置に戻す
		m_pos = m_introNormalPos;
		m_look = m_introNormalLook;
		
		m_isIntroCamera = false;
		return;
	}

	// 進行度0.0-1.0
	float t = m_introCameraTimer / m_introCameraDuration;
	// イージング
	t = t * t * (3.0f - 2.0f * t);

	// カメラの角度を補間
	const float angle = m_resultTargetAngle +
		(m_resultStartAngle - m_resultTargetAngle) * t;
	// カメラの距離を補間
	const float radius = m_resultTargetRadius +
		(m_resultStartRadius - m_resultTargetRadius) * t;
	// カメラの高さを補間
	const float height = m_resultTargetHeight +
		(m_resultStartHeight - m_resultTargetHeight) * t;

	// カメラの位置の計算
	m_pos.x = m_resultPlayerPos.x + sinf(angle) * radius;
	m_pos.y = m_resultPlayerPos.y + height;
	m_pos.z = m_resultPlayerPos.z + cosf(angle) * radius;

	// 注視点の補間
	m_look.x = m_resultTargetLook.x +
		(m_introNormalLook.x - m_resultTargetLook.x) * t;
	m_look.y = m_resultTargetLook.y +
		(m_introNormalLook.y - m_resultTargetLook.y) * t;
	m_look.z = m_resultTargetLook.z +
		(m_introNormalLook.z - m_resultTargetLook.z) * t;

}
