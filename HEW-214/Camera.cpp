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