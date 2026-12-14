#include "CameraDebug.h"
#include "Input.h"
#include "Defines.h"
#include "Player.h"
#include <Xinput.h>
#include "GameTime.h"
#include <cmath>

CameraDebug::CameraDebug()
	:m_radXZ(0.0f)
	,m_radY(0.0f)
	,m_radius(METER(16.0f))
{
	m_radY =  CAMERA_RADY;
}

CameraDebug::~CameraDebug()
{
}

void CameraDebug::Update()
{
	//直接数字で一道速度を設定するより、
	//一秒間の移動距離から１フレームの速度が計算できるとよい
	const float speed = METER(2.0f) / FPS;//一秒間で5メートル進む
	
	// Xboxコントローラー
	// コントローラーの入力情報を格納する構造体
	XINPUT_STATE state{};

	//カメラ位置の移動
	//回り込みの処理
	if (XInputGetState(0, &state) == ERROR_SUCCESS) {//XInputGetStateは、コントローラーが接続されていればERROR_SUCCESSを返す
		//state.Gamepad.sThumbRXは、右スティックの左右方向の値傾きなしだと、値は0。右に傾けると値は＋左は-
		{
			if (state.Gamepad.sThumbRX > XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE) //値が右スティックのデッドゾーンより大きいなら傾けていると判断
			{
				m_radXZ += speed;
			}
			else if (state.Gamepad.sThumbRX < -XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE)//値が左スティックのデッドゾーンより小さいなら傾けていると判断
			{
				m_radXZ -= speed;
			}
		}

		if (IsKeyPress(VK_RIGHT)) {}
	}
	//カメラの距離を替える処理
	if (IsKeyPress('Q')) { m_radius += speed; }
	if (IsKeyPress('E')) { m_radius -= speed; }

	//カメラ位置の計算
	m_pos.x = cos(m_radY) * -sin(m_radXZ) * m_radius + m_look.x;
	m_pos.y = sin(m_radY) * m_radius + m_look.y;
	m_pos.z = cos(m_radY) * -cos(m_radXZ) * m_radius + m_look.z;

	UpdateShake(GameTime::UnScaleDeltaTime());
}


void CameraDebug::FollowPlayer(
    const DirectX::XMFLOAT3& playerPos,
    bool isDashing)
{
    // 初回はプレイヤーの位置に合わせる
    if (!m_followInitialized)
    {
        m_previousPlayerPos = playerPos;
        m_followTarget = playerPos;
        m_look = playerPos;

        m_followInitialized = true;
        return;
    }

    // ======================================
    // 1. プレイヤーの移動量を計算
    // ======================================
    const float dx =playerPos.x - m_previousPlayerPos.x;

    const float dy =playerPos.y - m_previousPlayerPos.y;

    const float dz =playerPos.z - m_previousPlayerPos.z;

    // ======================================
    // 2. 移動量を目標位置に加算
    // ======================================
    m_followTarget.x += dx;
    m_followTarget.y += dy;
    m_followTarget.z += dz;

    // ======================================
    // 3. 状態によって追従速度を変える
    // ======================================
    const float followSpeed =isDashing ? CAMERA_FOLLOW_SPEED_DASH : CAMERA_FOLLOW_SPEED_IDLE;

    // FPSに依存しない補間
    const float dt = GameTime::UnScaleDeltaTime();

    const float t =1.0f - expf(-followSpeed * dt);

    // ======================================
    // 4. 注視点を徐々に追従させる
    // ======================================
    m_look.x +=(m_followTarget.x - m_look.x) * t;

    m_look.y +=(m_followTarget.y - m_look.y) * t;

    m_look.z +=(m_followTarget.z - m_look.z) * t;

    // ======================================
    // 5. 次フレーム用に保存
    // ======================================
    m_previousPlayerPos = playerPos;
}
