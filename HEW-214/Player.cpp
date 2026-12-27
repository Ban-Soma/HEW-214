#include "Player.h"
#include "ResultData.h"
#include <DirectXMath.h>
#include <ShaderList.h>
#include "Geometory.h"
#include "ElectricVisual.h"
#include "ChargeVisualProfile.h"
#include "SceneGame.h"
#include "Input.h"
#include "EnemyManager.h"
#include "CollisionManager.h"
#include <Xinput.h>
#include <cmath>
#include<algorithm>
#include "PlayerTrajectory.h"
#include "GameTime.h"
#include "WallManager.h"
#include "EffekseerManager.h"
#include "OverheatEffect.h"
#include "Profiler.h"
#pragma comment(lib, "Xinput.lib")

// Dehines.hに追加したいけどのちにコンフリクト起きそうだからここに仮置き
// Set true only when testing the legacy continuous lightning.efk.
constexpr bool USE_LEGACY_DASH_EFFECT = false;
constexpr float BODY_ARC_RADIUS = 0.48f;
constexpr float BODY_ARC_WIDTH = 0.035f;
constexpr float LIFE_HEAL_DURATION = 0.65f;
constexpr float DASH_START_SPEED = 8.0f;   // ダッシュ開始時の速度
constexpr float DASH_MAX_SPEED = 35.0f;     // ダッシュの最高速度
constexpr float DASH_ACCELERATION = 100.0f; // ダッシュの加速度
constexpr float DASH_DECELERATION = 180.0f; // ダッシュの減速度

constexpr float DASH_BUFFER_TIME = 0.15f; // 先行入力の受付時間

constexpr float DAMAGE_FLASH_TIME = 0.6f; // 先行入力の受付時間
constexpr float DAMAGE_FLASH_INTERVAL = 0.1f; // 先行入力の受付時間


Player::Player()
    // プレイヤーの基本情報
	:m_state(State::IDLE)
	, m_Life(PLAYER_LIFE)
	//モデル描画
	,m_pModel(nullptr)
	// 入力情報
	, m_prevRT(false)      // 前フレームRT入力状態
	, m_nowRT(false)        // RTを押しているか
	, m_stickDirX(0.0f)
	, m_stickDirZ(0.0f)
	//矢印
	, m_arrowAngle(0.0f)
	, m_showArrow(false)
	// ダッシュ用
	, m_dashDirX(0.0f)     // 移動方向X
	, m_dashDirZ(0.0f)      // 移動方向Z
	, m_dashDistance(DASH_DISTANCE)  // ダッシュ距離
	, m_dashSpeed(DASH_START_SPEED)    // 1秒間の移動距離(ダッシュ速度)
	, m_dashRemaining(0.0f) // 残りの移動距離
	// プレイヤーの関連クラス
	, m_trajectory(nullptr)
	,m_pEnergy(nullptr)
	,m_pCombo(nullptr)
	// 外部クラス 
	, m_pCamera(nullptr)
	,m_pWallManager(nullptr)
{
	m_pCombo = new Combo(this);
	m_pEnergy = new Energy;
	!m_energyOrb.Initialize();
	m_trajectory = new PlayerTrajectory;
}

Player::~Player()
{
	StopEffectHandle(m_forceEffectHandle);
    StopEffectHandle(m_dashEffectHandle);
    StopEffectHandle(m_overHeatEffectHandle);
	SAFE_DELETE(m_trajectory);
	SAFE_DELETE(m_pEnergy);
	SAFE_DELETE(m_pCombo);
	m_afterimage.Shutdown();
	m_energyOrb.Shutdown();
	SAFE_DELETE(m_pModel);
}

// ==================================================
// 基本更新
// ==================================================
void Player::Update()
{
	PROFILE_SCOPE("Player_Up");
	// ゲーム内の経過時間を取得
	const float dt = GameTime::DeltaTime();

	// 被弾時の点滅処理
	UpdateDamageFlash();

	// ***** 毎フレームの初期化 *****
	ResetFrameData();

	// ***** アニメーション・エネルギー更新 *****
	if(m_pModel)
	{
		m_pModel->Step(dt);
	}

	m_pEnergy->Update(dt);
	m_energyOrb.Update(GameTime::UnScaleDeltaTime());
    m_visualTime += GameTime::UnScaleDeltaTime();
    m_dashEffectRetry=(std::max)(0.0f,m_dashEffectRetry-GameTime::UnScaleDeltaTime());
    m_lifeHealFlash = (std::max)(0.0f,m_lifeHealFlash-GameTime::UnScaleDeltaTime());
	// オーバーヒート演出更新
	OverheatEffect::Update(IsOverHeated(),GameTime::UnScaleDeltaTime());
	//残像エフェクトの更新
	m_afterimage.Update(dt);
	// ***** 先行入力の有効時間更新 *****
	UpdateDashBuffer();

	// ***** 入力処理 *****
	UpdateInput();

	// フィーバー更新処理
	UpdateFever();

	UpdateDashInput();

	// ***** 状態別の更新処理 *****
	UpdateState();
	UpdateDashPreview();

	// ***** 入力履歴の保存 *****
	m_prevRT = m_nowRT;

	// ***** 軌跡の更新 *****
	m_trajectory->Update();
	m_pCombo->UpdateCombo(GameTime::DeltaTime());

}

// ========================================
// 毎フレームの初期化
// ========================================
void Player::ResetFrameData()
{
	// 現在のRT入力状態を初期化
	m_nowRT = false;

	// フィーバーボタンの入力状態を初期化
	m_nowFeverButton = false;

	// 方向入力がなければ矢印を表示しない
	m_showArrow = false;
	m_showDashPreview = false;

	// 前フレームの移動予定を無効化
	m_hasDashStep = false;

}


// ==================================================
// 描画
// ==================================================
void Player::Draw()
{
	PROFILE_SCOPE("P:Draw");
	// 残像を先に描画
	m_afterimage.Draw(m_pModel,m_pCamera,m_scale);
	if (m_pModel && m_isVisible) {
		//モデルを表示するためのワールド座標を計算
		DirectX::XMFLOAT4X4 fWorld;
		DirectX::XMMATRIX world;
		DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(m_pos.x, m_pos.y, m_pos.z);
		DirectX::XMMATRIX Rx = DirectX::XMMatrixRotationX(m_rotation.x);
		DirectX::XMMATRIX Ry = DirectX::XMMatrixRotationY(m_rotation.y);
		DirectX::XMMATRIX Rz = DirectX::XMMatrixRotationZ(m_rotation.z);
		DirectX::XMMATRIX R = Rx * Ry * Rz;//回転行列のみを掛け合わせて格納
		DirectX::XMMATRIX S = DirectX::XMMatrixScaling(m_scale.x, m_scale.y, m_scale.z);
		world = S * R * T;
		world = DirectX::XMMatrixTranspose(world);
		DirectX::XMStoreFloat4x4(&fWorld, world);

		//シェーダーに必要なデータを設定
		ShaderList::SetWorld(fWorld);
		ShaderList::SetView(m_pCamera->GetViewMatrix());
		ShaderList::SetProjection(m_pCamera->GetProjectionMatrix());

		//モデルに使用する各種シェーダーの設定
		m_pModel->SetVertexShader(ShaderList::GetVS(ShaderList::VS_ANIME));
		m_pModel->SetPixelShader(ShaderList::GetPS(ShaderList::PS_PBR));
		ShaderList::SetPBRMaterial(0.5f, 0.2f);
		ShaderList::SetCameraPos(m_pCamera->GetPos());
		SetDepthTest(DEPTH_ENABLE);
		if (m_pModel->UsesGlobalBones())
		{
			m_pModel->SetGlobalBones();
		}
		//メッシュ別にモデルを表示
		for (int i = 0; i < m_pModel->GetMeshNum(); ++i)
		{
			//モデルのメッシュを取得
			const Model::Mesh* mesh = m_pModel->GetMesh(i);
			//メッシュに割り当てられるマテリアルを取得
			Model::Material material = *m_pModel->GetMaterial(mesh->materialID);
			//シェーダーにマテリアルを設定
			ShaderList::SetMaterial(material);
			//モデルの描画(内部的に一括で行っていた描画処理を、メッシュごとの描画処理に変更)
			m_pModel->Draw(i);
		}
	}
	if (m_pEnergy && m_pCamera && m_Life>0)
	{
		m_energyOrb.Draw(
			*m_pEnergy,
			*m_pCamera,
			m_pos
		);
	}
    if (m_pCamera) Geometory::DrawEffectTriangles(m_pCamera->GetViewMatrix(),m_pCamera->GetProjectionMatrix());
	// 軌跡の描画
	m_trajectory->Draw(m_pCamera);
    // Solid ground preview: no overlapping parallel raster lines or preview clone.
    if (m_showDashPreview && m_pCamera)
    {
        DirectX::XMFLOAT3 start=m_pos, end=m_dashPreviewPos;
        start.y=end.y=0.13f;
        Geometory::AddRibbon(start,end,0.10f,{0.9f,0.22f,0.12f,0.85f});
        Geometory::AddRing(end,0.42f,0.06f,{1.0f,0.4f,0.12f,1.0f},40);
        Geometory::AddRing(end,0.27f,0.025f,{1.0f,0.65f,0.3f,0.55f},32);
        Geometory::DrawEffectTriangles(m_pCamera->GetViewMatrix(),m_pCamera->GetProjectionMatrix(),false);
    }
    if (m_pCamera && m_Life > 0)
    {
        // Jagged blue-white discharges, kept near the body at all times.
        // Short, irregular bolts replace the previous symmetric thin spirals.
        const auto eye=m_pCamera->GetPos();
        const bool dash=IsDashing();
        const bool fever=IsFever();
        const int combo=m_pCombo?m_pCombo->GetCombo():0;
        const auto charge=ChargeVisual::GetProfile(combo,m_state==State::MOVE,dash,fever,IsOverHeated());
        const int arcs=charge.arcs;
        const std::uint32_t tick=ElectricVisual::Tick(m_visualTime);
        for(int j=0;j<arcs;++j)
        {
            const std::uint32_t seed=tick*139u+std::uint32_t(j)*971u+11u;
            const float angle=ElectricVisual::Random(seed)*DirectX::XM_2PI;
            const float endAngle=angle+(ElectricVisual::Random(seed+2u)>0.5f?1.0f:-1.0f)*(0.65f+ElectricVisual::Random(seed+3u)*0.9f);
            const float r=BODY_ARC_RADIUS*charge.radiusScale;
            const float h=0.16f+ElectricVisual::Random(seed+5u)*0.46f;
            DirectX::XMFLOAT3 a{m_pos.x+std::cos(angle)*r,m_pos.y+h,m_pos.z+std::sin(angle)*r};
            DirectX::XMFLOAT3 b{m_pos.x+std::cos(endAngle)*r,m_pos.y+h+0.50f+ElectricVisual::Random(seed+6u)*0.28f,m_pos.z+std::sin(endAngle)*r};
            const float alpha=(dash||fever?0.92f:0.61f)*(0.68f+0.32f*ElectricVisual::Random(seed+7u));
            ElectricVisual::Bolt(a,b,eye,seed,6,(dash||fever?0.22f:0.14f)*(1.0f+0.12f*charge.tier),
                BODY_ARC_WIDTH*charge.widthScale,alpha,false,true);
        }
        if(charge.streaks>0)
        {
            // Tapered irregular discharges flowing backward along the actual dash direction.
            // These follow the player, not independently spawned Effekseer emitters.
            for(int j=0;j<charge.streaks;++j)
            {
                const std::uint32_t seed=tick*179u+std::uint32_t(j)*334u+31u;
                const float side=(j-(charge.streaks-1)*0.5f)*0.25f;
                const float length=(0.95f+ElectricVisual::Random(seed)*0.68f)*(1.0f+0.15f*charge.tier);
                DirectX::XMFLOAT3 a{m_pos.x+m_dashDirZ*side,m_pos.y+0.35f+0.22f*j,m_pos.z-m_dashDirX*side};
                DirectX::XMFLOAT3 b{a.x-m_dashDirX*length,a.y-0.18f,a.z-m_dashDirZ*length};
                ElectricVisual::Bolt(a,b,eye,seed,5,0.21f,0.045f*(1.0f+0.12f*charge.tier),0.90f,false,j==1);
            }
        }
        if (m_fever.CanActivate())
        {
            auto c=m_pos;c.y=0.14f;
            float pulse=0.55f+0.35f*std::sin(m_visualTime*7.0f);
            Geometory::AddRing(c,0.72f,0.055f,{2.0f,1.2f,0.12f,pulse},32);
        }
        if (m_lifeHealFlash > 0.0f)
        {
            // Life recovery: emerald energy converges, then rises in a short burst.
            const float t=1.0f-m_lifeHealFlash/LIFE_HEAL_DURATION;
            const float gather=(std::max)(0.0f,1.0f-t/0.55f);
            const float lifeFade=1.0f-t;
            const auto eye=m_pCamera->GetPos();
            const auto tick=ElectricVisual::Tick(m_visualTime,20.0f);
            auto c=m_pos; c.y+=0.08f;
            Geometory::AddRing(c,0.42f+0.80f*t,0.05f,
                {0.12f,1.6f,0.43f,lifeFade*0.80f},32);
            for(int j=0;j<7;++j)
            {
                const float angle=j*DirectX::XM_2PI/7.0f+m_visualTime*1.8f;
                const float r=0.24f+0.84f*gather;
                const float y=0.26f+(j%3)*0.27f+0.95f*t;
                DirectX::XMFLOAT3 a{m_pos.x+std::cos(angle)*r,m_pos.y+y,m_pos.z+std::sin(angle)*r};
                DirectX::XMFLOAT3 b{m_pos.x+std::cos(angle+0.36f)*0.20f,m_pos.y+y+0.18f,m_pos.z+std::sin(angle+0.36f)*0.20f};
                ElectricVisual::Bolt(a,b,eye,tick*239u+std::uint32_t(j)*13u,4,0.11f,0.035f,lifeFade,true,false);
                ElectricVisual::Diamond(a,eye,0.048f+0.04f*lifeFade,{0.3f,2.1f,0.7f,lifeFade});
            }
        }
        Geometory::DrawEffectTriangles(m_pCamera->GetViewMatrix(),m_pCamera->GetProjectionMatrix());
    }
}

void Player::DrawShadow(
	const DirectX::XMFLOAT4X4& lightView,
	const DirectX::XMFLOAT4X4& lightProjection)
{
	if (m_pModel == nullptr) return;

	using namespace DirectX;

	// 通常描画と同じワールド行列
	XMMATRIX T = XMMatrixTranslation(
		m_pos.x, m_pos.y, m_pos.z);

	XMMATRIX Rx = XMMatrixRotationX(m_rotation.x);
	XMMATRIX Ry = XMMatrixRotationY(m_rotation.y);
	XMMATRIX Rz = XMMatrixRotationZ(m_rotation.z);

	XMMATRIX R = Rx * Ry * Rz;

	XMMATRIX S = XMMatrixScaling(
		m_scale.x, m_scale.y, m_scale.z);

	XMMATRIX world = S * R * T;

	XMFLOAT4X4 fWorld;
	XMStoreFloat4x4(
		&fWorld,
		XMMatrixTranspose(world)
	);

	// ShadowMapから取得するView/Projectionは
	// 転置前なので、既存のVS_WORLDに合わせて転置
	XMFLOAT4X4 fLightView;
	XMFLOAT4X4 fLightProjection;

	XMStoreFloat4x4(&fLightView,XMMatrixTranspose(XMLoadFloat4x4(&lightView)));

	XMStoreFloat4x4(&fLightProjection,XMMatrixTranspose(XMLoadFloat4x4(&lightProjection)));

	ShaderList::SetWorld(fWorld);
	ShaderList::SetView(fLightView);
	ShaderList::SetProjection(fLightProjection);

	// 既存のVS_WORLDを使用
	m_pModel->SetVertexShader(
		ShaderList::GetVS(ShaderList::VS_WORLD)
	);
	

	// モデルだけ深度描画
	m_pModel->DrawShadow();
}

void Player::UpdateDashPreview()
{
	m_showDashPreview = false;

	// No preview while dashing, incapacitated, or without directional input.
	if (!m_showArrow || !CanStartDash() || !m_pModel || !m_pCamera)
		return;

	const float lenSq = m_stickDirX * m_stickDirX + m_stickDirZ * m_stickDirZ;
	if (lenSq <= 0.000001f || m_dashDistance <= 0.0f)
		return;

	const float invLen = 1.0f / std::sqrt(lenSq);
	const float dirX = m_stickDirX * invLen;
	const float dirZ = m_stickDirZ * invLen;

	const DirectX::XMFLOAT3 start = m_pos;
	DirectX::XMFLOAT3 end = start;
	end.x += dirX * m_dashDistance;
	end.z += dirZ * m_dashDistance;

	// Preview up to the first wall. Reflection after contact is not simulated.
	if (m_pWallManager)
	{
		WallManager::WallHit hit = {};
		if (m_pWallManager->SweepCircleXZ(start, end, PLAYER_COLLISION, hit))
		{
			const float safeT = (std::max)(0.0f,
				(std::min)(1.0f, hit.t - 0.01f));
			end.x = start.x + dirX * m_dashDistance * safeT;
			end.z = start.z + dirZ * m_dashDistance * safeT;
		}
	}

	m_dashPreviewPos = end;
	m_dashPreviewRotation = m_rotation;
	m_dashPreviewRotation.y = std::atan2(dirX, dirZ);
	m_showDashPreview = true;
}

// ==================================================
// 入力
// ==================================================

// ========================================
// 入力処理全体
// ========================================
void Player::UpdateInput()
{
	// キーボード入力
	UpdateKeyboardInput();
	// コントローラー入力
	UpdateControllerInput();
}

// ========================================
// キーボード入力
// ========================================
void Player::UpdateKeyboardInput()
{
	// 入力方向の初期化
	float keyX = 0.0f;
	float keyZ = 0.0f;

	// WASDによる方向入力
	if (IsKeyPress('W')) keyZ += 1.0f;
	if (IsKeyPress('S')) keyZ -= 1.0f;
	if (IsKeyPress('A')) keyX -= 1.0f;
	if (IsKeyPress('D')) keyX += 1.0f;

	if (IsKeyPress('H'))
	{
		m_Life=PLAYER_LIFE;
	}
	// 入力ベクトルの長さを求める
	const float length = std::sqrt(keyX * keyX + keyZ * keyZ);

	// 方向入力がなければ処理終了
	if (length <= 0.0f) return;

	// 斜め入力でも移動速度が変わらないように正規化
	keyX /= length;
	keyZ /= length;

	// 入力方向を設定する
	// ダッシュ中はモデルの向きを変更しない
	SetInputDirection(keyX, keyZ);
}

// ========================================
// コントローラー入力
// ========================================
void Player::UpdateControllerInput()
{
	// コントローラーの入力情報
	XINPUT_STATE state{};

	// コントローラーが接続されていなければ終了
	if (XInputGetState(0, &state) != ERROR_SUCCESS) return;
	//r2トリガーの入力処理
	m_nowRT = state.Gamepad.bRightTrigger > 30;
	// フィーバー発動用のYボタン入力
	m_nowFeverButton = (state.Gamepad.wButtons & XINPUT_GAMEPAD_Y) != 0;

	// ***** 左スティック入力 *****

	// スティック入力を約-1.0～1.0の範囲に変換
	float x = state.Gamepad.sThumbLX / 32768.0f;
	float z = state.Gamepad.sThumbLY / 32768.0f;
	// スティック入力の大きさ
	const float length = sqrtf(x * x + z * z);

	// ***** デッドゾーン判定 *****
	if (length >= 0.2f && m_pCamera)
	{
		// 入力方向を正規化
		x /= length;
		z /= length;

		// ***** カメラ基準の前方向を求める *****
		DirectX::XMFLOAT3 camPos = m_pCamera->GetPos();
		DirectX::XMVECTOR vForward = DirectX::XMVectorSet(
			m_pos.x - camPos.x, 0.0f,
			m_pos.z - camPos.z, 0.0f
		);

		// 前方向を正規化
		vForward = DirectX::XMVector3Normalize(vForward);
		DirectX::XMFLOAT3 forward;
		DirectX::XMStoreFloat3(&forward, vForward);


		// ***** カメラ基準の右方向を求める *****
		DirectX::XMFLOAT3 right
		{
			forward.z,
			0.0f,
			-forward.x
		};


		// ***** ワールド座標の入力方向へ変換 *****
		const float moveX = right.x * x + forward.x * z;
		const float moveZ = right.z * x + forward.z * z;

		if (state.Gamepad.wButtons & XINPUT_GAMEPAD_B)
		{
			m_Life = PLAYER_LIFE;
		}

		// 入力方向を設定
		SetInputDirection(moveX, moveZ);

	}

}



// ========================================
// 入力方向の設定
// ========================================
void Player::SetInputDirection(float dirX, float dirZ)
{
	// 入力された方向を保存
	m_stickDirX = dirX;
	m_stickDirZ = dirZ;

	// 入力方向から矢印の回転角度を求める
	m_arrowAngle = atan2f(dirX, dirZ);

	// プレイヤーの向きも変更する場合
	if (!IsDashing())
	{
		m_rotation.y = m_arrowAngle;
	}

	// 方向入力があるため矢印を表示する
	m_showArrow = true;

}


// ==================================================
// 状態管理
// ==================================================
void Player::SetState(State state)
{
	if (m_state == State::DASH && state != State::DASH)
    {
        StopEffectHandle(m_dashEffectHandle);
        StopEffectHandle(m_forceEffectHandle);
    }

	m_state = state;
}

Player::State Player::GetState()
{
	return m_state;
}

void Player::Heal(int amount)
{
	if (amount <= 0 || m_Life <= 0 || m_Life >= PLAYER_LIFE)
		return;

	m_Life = (std::min)(PLAYER_LIFE, m_Life + amount);
    m_lifeHealFlash = LIFE_HEAL_DURATION;
}

// ========================================
// 状態別の更新処理
// ========================================
void Player::UpdateState()
{
	switch (m_state)
	{
	case State::IDLE:   UpdateIdle();   break;
	case State::MOVE:   UpdateMove();   break;
	case State::DASH:   UpdateDash();   break;
	case State::DAMAGE: UpdateDamage(); break;
	case State::STUN:   UpdateStun();   break;
	case State::DEAD:   UpdateDead();   break;
	}
}

// 待機状態
void Player::UpdateIdle()
{
	// 方向入力がある場合は方向指定状態へ
	if (m_showArrow)
	{
		SetState(State::MOVE);
	}
}


// 通常移動
void Player::UpdateMove()
{
	// 方向入力がなければ待機
	if (!m_showArrow)
	{
		SetState(State::IDLE);
		return;
	}
}

// ダッシュ中の移動予定の計算
void Player::UpdateDash()
{
	// ゲーム内の経過時間を取得
	const float dt = GameTime::DeltaTime();

	if (m_dashRemaining <= EPSILON)
	{
		m_dashRemaining = 0.0f;
		return;
	}

	// ダッシュ方向ベクトルの長さを計算
	const float length = sqrtf(m_dashDirX * m_dashDirX + m_dashDirZ * m_dashDirZ);

	// 方向ベクトルがほぼ0ならダッシュを終了する準備
	if (length <= 0.000001f)
	{
		m_dashRemaining = 0.0f;
		return;
	}

	// ダッシュ方向を正規化
	m_dashDirX /= length;
	m_dashDirZ /= length;

	// ***** ダッシュ速度の更新 *****

	// 加速処理を行い、今フレームの移動距離を取得
	const float distance = UpdateDashSpeed(dt);


	// ====================================
	// 壁への接近を予測
	// ====================================

	if (m_pWallManager != nullptr)
	{
		const float lookAheadDistance = (std::min)(m_dashRemaining, m_dashSpeed * SLOW_LEAD_TIME);

		DirectX::XMFLOAT3 start = m_pos;
		DirectX::XMFLOAT3 end = start;

		end.x += m_dashDirX * lookAheadDistance;
		end.z += m_dashDirZ * lookAheadDistance;

		WallManager::WallHit hit;

		if (m_pWallManager->SweepCircleXZ(start, end, PLAYER_COLLISION, hit))
		{
			GameTime::StartReflectionSlow();
		}
	}

	// ====================================
	// 今フレームの移動予定を作成
	// ====================================
	PrepareDashSegment(distance);
}

// 被弾
void Player::UpdateDamage()
{
}

// 行動不可
void Player::UpdateStun()
{
}

// 死亡
void Player::UpdateDead()
{
	DeadPlayerAction();
}

// ダッシュを開始できるか判定
bool Player::CanStartDash() const
{
	// IDLEまたはMOVE状態でなければ開始できない
	if (m_state != State::IDLE && m_state != State::MOVE)
	{
		return false;
	}

	// オーバーヒート中は開始できない
	if (IsOverHeated())
	{
		return false;
	}

	// すべての条件を満たしている
	return true;
}






// ==================================================
// ダッシュ処理
// ==================================================

// ダッシュ開始時の処理 (※実際の座標移動はここでは行わない)
void Player::StartDash(float dirX, float dirZ)
{
	// ダッシュ開始条件を満たしていなければ終了
	if (!CanStartDash())
	{
		return;
	}

	// ***** ダッシュ方向の設定 *****

	// 入力された方向ベクトルの長さを計算
	const float length = sqrtf(
		dirX * dirX + dirZ * dirZ
	);

	// 方向が指定されていない場合は処理を終了
	if (length < 0.0001f)
		return;

	// ダッシュ方向を正規化
	m_dashDirX = dirX / length;
	m_dashDirZ = dirZ / length;

	// ***** ダッシュ情報の初期化 *****

	// ダッシュ距離
	m_dashRemaining = m_dashDistance;

	// ダッシュ開始速度リセット
	m_dashSpeed = DASH_START_SPEED;

	// 新しいダッシュID (ダッシュごとに識別番号を更新)
	++m_dashId;
	++ResultStorage::Get().blinkCount;

	// 未入力時間をリセット
	m_autoDashTimer = 0.0f;

	// エネルギー消費
	if (!IsFever())
	{
		m_pEnergy->ConsumeDash();
	}

	// 軌跡の開始地点
	m_trajectory->AddPoint(m_pos);

	// プレイヤーの向きをダッシュ方向にする
	m_rotation.y = atan2f(
		m_dashDirX,
		m_dashDirZ
	);

	// ダッシュ状態に変更
	SetState(State::DASH);
	// ダッシュエフェクト開始
	if (m_pEffekseer != nullptr)
	{
		const Effekseer::Handle handle =
			m_pEffekseer->Play(
				m_pos.x,
				m_pos.y + 0.5f,
				m_pos.z
			);

		if (handle >= 0)
		{
			// エフェクトを10%に縮小
			m_pEffekseer->SetScale(handle, 0.1f);

			// ブリンク方向に合わせる
			// エフェクトの正面が逆なので180度補正
			const float angle = atan2f(
				m_dashDirX,
				m_dashDirZ
			) + DirectX::XM_PI;

			m_pEffekseer->SetRotation(
				handle,
				0.0f,
				angle,
				0.0f
			);

			// 再生速度
			m_pEffekseer->SetSpeed(handle, 3.0f);
		}
	}
	// ダッシュ継続エフェクト（既存の開始時ソニックブームとは別）
	StopEffectHandle(m_dashEffectHandle);
	if (USE_LEGACY_DASH_EFFECT && m_pEffekseer && !IsOverHeated())
	{
		DirectX::XMFLOAT3 effectPos = m_pos;
		effectPos.y += 0.5f;
		m_dashEffectHandle = m_pEffekseer->PlayDashEffect(
			effectPos, 0.25f, 1.0f);

        m_dashEffectRetry=0.15f;
		UpdateDashEffectPosition();
	}

	// ダッシュアニメーションを再生
	ChangeAnimation(m_dashAnime, true);
}

// ダッシュ速度の更新と移動距離の計算
float Player::UpdateDashSpeed(float dt)
{
	// 経過時間がなければ移動しない
	if (dt <= 0.0f)
		return 0.0f;

	// ***** 速度更新前の情報 *****

	// 加速・減速前の速度を保存
	const float previousSpeed = m_dashSpeed;


	// ***** 加速後の速度を計算 *****

	// 時間経過に応じて加速
	const float acceleratedSpeed =
		m_dashSpeed + DASH_ACCELERATION * dt;


	// ***** 残り距離から許容速度を計算 *****

	// ダッシュ終了地点で開始速度まで減速するための速度上限
	const float brakingSpeed = sqrtf(
		DASH_START_SPEED * DASH_START_SPEED +
		2.0f * DASH_DECELERATION * m_dashRemaining
	);

	// ***** 現在のダッシュ速度を決定 *****

	// 加速後の速度と最高速度を比較
	m_dashSpeed = (std::min)(acceleratedSpeed,DASH_MAX_SPEED);

	// 残り距離に応じて速度を制限
	m_dashSpeed = (std::min)(m_dashSpeed,brakingSpeed);

	// 開始速度を下回らないようにする
	m_dashSpeed = (std::max)(m_dashSpeed,DASH_START_SPEED);

	// ***** 今フレームの移動距離を計算 *****

	// 速度更新前と更新後の平均速度
	const float averageSpeed = (previousSpeed + m_dashSpeed) * 0.5f;

	// 今フレームの移動距離を返す
	return averageSpeed * dt;
}

// 移動予定の始点と終点の作成
void Player::PrepareDashSegment(float distance)
{
	// 以前の移動予定を無効にする
	m_hasDashStep = false;

	// ダッシュ中でない、または残り距離がない場合は終了
	if (!IsDashing() || m_dashRemaining <= 0.0001f)
		return;

	// 移動距離を0‐残り移動距離の範囲に制限
	distance = (std::max)(0.0f,
		(std::min)(distance, m_dashRemaining));

	// 移動距離がほぼ0なら処理しない
	if (distance <= 0.0001f)
		return;

	// 反射後の現在座標が新しい開始座標
	m_dashStepStart = m_pos;  // 現在の座標を移動開始地点として保存
	m_dashPreviousPos = m_pos;  // 移動前の座標を保存
	m_dashStepEnd = m_pos;  // 移動終了予定座標の初期値を現在座標にする

	// ダッシュ方向に移動距離加算
	m_dashStepEnd.x += m_dashDirX * distance;
	m_dashStepEnd.z += m_dashDirZ * distance;

	// 有効な移動予定が作成されたことを示す
	m_hasDashStep = true;
}

// 実際の移動座標の確定
void Player::CommitDashStep(float t)
{
	if (!m_hasDashStep)
		return;

	// tを0～1の範囲に制限する
	t = (std::max)(0.0f, (std::min)(t, 1.0f));

	// 移動予定の座標差を求める
	const float dx = m_dashStepEnd.x - m_dashStepStart.x;
	const float dz = m_dashStepEnd.z - m_dashStepStart.z;

	// 実際に移動できた地点
	m_pos.x = m_dashStepStart.x + dx * t;
	m_pos.y = m_dashStepStart.y +
		(m_dashStepEnd.y - m_dashStepStart.y) * t;
	m_pos.z = m_dashStepStart.z + dz * t;

	// 実際に進んだ距離だけ消費
	const float actualDistance =
		sqrtf(dx * dx + dz * dz) * t;

	m_dashRemaining = (std::max)(
		0.0f,
		m_dashRemaining - actualDistance
		);

	m_hasDashStep = false;

	//残像エフェクトの位置を登録
	// 実際に移動した位置が確定した後
	m_afterimage.RecordSegment(m_dashStepStart,m_pos,m_rotation);
	//実際に移動した軌跡に登録
	m_trajectory->AddPoint(m_pos);
}

// 壁に衝突した際の反射
void Player::ReflectDash(
	const DirectX::XMFLOAT3& normal)
{
	if (!IsDashing())
		return;

	// ダッシュ方向と壁の法線の内積を計算
	const float dot =
		m_dashDirX * normal.x +
		m_dashDirZ * normal.z;

	// 反射後の広報を計算
	m_dashDirX -= 2.0f * dot * normal.x;
	m_dashDirZ -= 2.0f * dot * normal.z;

	// 向きを反射方向に更新
	m_rotation.y = atan2f(
		m_dashDirX,
		m_dashDirZ
	);

	m_arrowAngle = m_rotation.y;

	// 反射地点を軌跡へ追加
	m_trajectory->AddPoint(m_pos);
}

// ダッシュ中の残り移動距離の追加
void Player::AddDashDistance(float distance)
{
	if (!IsDashing() || distance <= 0.0f)
		return;

	m_dashRemaining += distance;
}

// 基準ダッシュ距離を増加させる(※現在のダッシュ速度を変更する関数ではない)
float Player::GetAddDishSpeed(float Addspeed)
{
	m_dashDistance += Addspeed;
	m_dashSpeed += Addspeed*2.0f;
	return m_dashSpeed;
}

// ダッシュの終了判定
void Player::FinalizeDashStep()
{
	if (!IsDashing())
		return;

	if (m_dashRemaining <= EPSILON)
	{
		m_dashRemaining = 0.0f;
		EndDash();
	}
}

// 指定座標でダッシュ終了
void Player::StopDashAt(const DirectX::XMFLOAT3& pos)
{
	if (!IsDashing())return;
	m_pos = pos;
	EndDash();
}

// ダッシュ終了時の処理
void Player::EndDash()
{
	if (m_state != State::DASH)
		return;

	// 残り移動距離を0にする
	m_dashRemaining = 0.0f;

	// ダッシュ速度を初期値に戻す
	m_dashSpeed = DASH_START_SPEED;

	// 残っている移動予定を無効化
	m_hasDashStep = false;

	// エネルギークラスにダッシュ終了通知・軌跡の終了地点記録
	m_pEnergy->OnDashEnd();
	m_trajectory->AddPoint(m_pos);

    // Dash-end ring disabled: keep the dash state, timing and hit logic unchanged.
    // DashEnd.efk remains loaded so it can be enabled again later.

	// ***** 状態変更 *****
	// ダッシュエフェクト停止
	StopEffectHandle(m_dashEffectHandle);
	// 方向入力がある場合 
	if (m_showArrow)
	{
		// 入力方向へモデルを向ける
		m_rotation.y = atan2f(m_stickDirX, m_stickDirZ);
		// 矢印も入力方向に戻す
		m_arrowAngle = m_rotation.y;

		// 方向指定状態へ移行
		SetState(State::MOVE);
	}
	else
	{
		// 待機状態へ移行
		SetState(State::IDLE);
	}
	// 通常アニメーションへ戻す
	ChangeAnimation(m_idleAnime, true);
}

void Player::ResetDashSpeed()
{
	m_dashSpeed = DASH_SPEED;
	m_dashDistance = DASH_DISTANCE;
}


// ==================================================
// ダッシュ情報
// ==================================================

// ダッシュ中か
bool Player::IsDashing() const
{
	return m_state == State::DASH;
}

// 有効な移動予定があるか
bool Player::HasDashStep() const
{
	return m_hasDashStep;
}

// ダッシュの残り移動距離
float Player::GetDashRemaining() const
{
	return m_dashRemaining;
}

// ダッシュの識別番号
std::uint64_t Player::GetDashId() const
{
	return m_dashId;
}

// ダッシュ移動前の座標
DirectX::XMFLOAT3 Player::GetDashPreviousPos() const
{
	return m_dashPreviousPos;
}

// 移動開始予定座標
const DirectX::XMFLOAT3& Player::GetDashStepStart() const
{
	return m_dashStepStart;
}

// 移動終了予定座標
const DirectX::XMFLOAT3& Player::GetDashStepEnd() const
{
	return m_dashStepEnd;
}


// ==================================================
// ダッシュ入力・自動ダッシュ
// ==================================================

// ========================================
// ダッシュ入力の更新
// ========================================
void Player::UpdateDashInput()
{
	// SpaceキーまたはRTが押された瞬間を判定
	const bool dashPressed =
		IsKeyTrigger(VK_SPACE) ||
		(m_nowRT && !m_prevRT);

	// ダッシュ中の先行入力
	if (IsDashing())
	{
		// ダッシュ中にボタンが押され、方向が指定されている場合
		if (dashPressed && m_showArrow && !IsOverHeated())
		{
			// 次のダッシュ入力として保存
			SaveDashBuffer(m_stickDirX,m_stickDirZ);
		}

		// ダッシュ中は新しいダッシュを開始しない
		return;
	}

	// ダッシュを開始できない状態なら終了
	if (!CanStartDash())
	{
		return;
	}

	// 手動ダッシュの開始条件
	if (dashPressed && m_showArrow && !IsOverHeated())
	{
		// 古い先行入力を消去
		ClearDashBuffer();

		// 入力方向へダッシュ
		StartDash(m_stickDirX, m_stickDirZ);

		return;
	}

	// 保存された先行入力の実行
	// 先行入力からダッシュが開始された場合
	if (TryStartBufferedDash())
	{
		return;
	}


	// 手動ダッシュを開始しなかった場合
	// 自動ダッシュを更新する
	UpdateAutoDash();
}


// ========================================
// 自動ダッシュの更新
// ========================================
void Player::UpdateAutoDash()
{
	// ダッシュを開始できない状態なら終了
	if (!CanStartDash())
	{
		return;
	}

	// コンボ数に応じた自動ダッシュ間隔を取得
	const float interval = GetAutoDashInterval();

	// 自動ダッシュ間隔が無効なら処理しない
	if (interval <= 0.0f)
		return;

	// 自動ダッシュまでの時間を進める
	m_autoDashTimer += GameTime::UnScaleDeltaTime();

	if (m_autoDashTimer < interval)
		return;

	// 現在プレイヤーが向いている方向
	const float angle = m_rotation.y;

	const float dirX = sinf(angle);
	const float dirZ = cosf(angle);

	// 状態変更やエネルギー消費なども
	// StartDash側でまとめて処理する
	StartDash(dirX, dirZ);

	// 強制ダッシュが実際に開始された場合のみ単発再生
	if (IsDashing() && m_pEffekseer)
	{
		// プレイヤーと同じ位置
		DirectX::XMFLOAT3 effectPos = m_pos;

        StopEffectHandle(m_forceEffectHandle);
		m_forceEffectHandle =
			m_pEffekseer->PlayForceEffect(
				effectPos, 0.1f, 3.0f);

		if (m_forceEffectHandle >= 0)
		{
			// ダッシュ方向に角度を合わせる
			const float angle =
				atan2f(m_dashDirX, m_dashDirZ);

			m_pEffekseer->SetRotation(
				m_forceEffectHandle,
				0.0f, angle+DirectX::XM_PI, 0.0f);
		}
	}
}



// 自動ダッシュの発生間隔の計算
float Player::GetAutoDashInterval() const
{
	// 現在のコンボ数を取得
	const int combo = m_pCombo->GetCombo();

	// 10コンボごとに0.2秒短縮
	const int stepCount = combo / COMBO_STEP;

	// 基本間隔から短縮時間を引く
	const float interval =
		BASE_INTERVAL -
		stepCount * REDUCTION_PER_STEP;

	// 最小間隔を下回らないようにする
	return (std::max)(MIN_INTERVAL, interval);
}

// 自動ダッシュまでの残り時間
float Player::GetAutoDashRemaining() const
{
	return (std::max)(
		0.0f,
		GetAutoDashInterval() - m_autoDashTimer
		);
}

// 自動ダッシュまでの残り時間の割合
float Player::GetAutoDashRatio() const
{
	const float interval = GetAutoDashInterval();

	if (interval <= 0.0f)
		return 0.0f;

	const float ratio =
		GetAutoDashRemaining() / interval;

	return (std::max)(
		0.0f,
		(std::min)(ratio, 1.0f)
		);
}


// ==================================================
// 先行入力
// ==================================================

// 先行入力を保存
void Player::SaveDashBuffer(float dirX, float dirZ)
{
	// ダッシュ中でなければ保存しない
	if (!IsDashing())
		return;

	// オーバーヒート中は保存しない
	if (IsOverHeated())
		return;


	// ***** 入力方向の確認 *****

	// 入力方向ベクトルの長さを計算
	const float length = sqrtf(dirX * dirX + dirZ * dirZ);

	// 有効な方向入力がなければ保存しない
	if (length <= EPSILON)
		return;


	// ***** 先行入力の保存 *****

	// 入力方向を正規化して保存
	m_bufferDirX = dirX / length;
	m_bufferDirZ = dirZ / length;

	// 先行入力が保存されている状態にする
	m_hasDashBuffer = true;

	// 先行入力の有効時間を設定
	m_dashBufferTimer = DASH_BUFFER_TIME;
}

// 保存されている先行入力を消去
void Player::ClearDashBuffer()
{
	// 先行入力を無効化
	m_hasDashBuffer = false;

	// 有効時間を初期化
	m_dashBufferTimer = 0.0f;

	// 保存されている方向を初期化
	m_bufferDirX = 0.0f;
	m_bufferDirZ = 0.0f;
}

// 先行入力の有効時間を更新
void Player::UpdateDashBuffer()
{
	// 先行入力が保存されていなければ終了
	if (!m_hasDashBuffer)
		return;


	// ***** 入力を無効化する条件 *****

	// オーバーヒート中は先行入力を消去
	if (IsOverHeated())
	{
		ClearDashBuffer();
		return;
	}

	// 操作不能状態なら先行入力を消去
	if (m_state == State::DAMAGE ||
		m_state == State::STUN ||
		m_state == State::DEAD)
	{
		ClearDashBuffer();
		return;
	}


	// ***** 有効時間の更新 *****

	// スロー演出の影響を受けない経過時間を取得
	const float dt = GameTime::UnScaleDeltaTime();

	// 先行入力の残り有効時間を減らす
	m_dashBufferTimer -= dt;

	// 有効時間が終了した場合
	if (m_dashBufferTimer <= 0.0f)
	{
		ClearDashBuffer();
	}
}

// 保存された先行入力からダッシュを開始
bool Player::TryStartBufferedDash()
{
	// 先行入力が保存されていなければ終了
	if (!m_hasDashBuffer)
		return false;

	// ダッシュを開始できない状態なら終了
	if (!CanStartDash())
		return false;


	// ***** 保存された入力方向を取得 *****

	const float dirX = m_bufferDirX;
	const float dirZ = m_bufferDirZ;


	// ***** ダッシュ開始 *****

	// 保存された方向へダッシュ
	StartDash(dirX, dirZ);

	// 実際にダッシュが開始されたか確認
	if (!IsDashing())
	{
		ClearDashBuffer();
		return false;
	}

	// 使用した先行入力を消去
	ClearDashBuffer();

	// ダッシュ開始成功
	return true;
}

// ==================================================
// モデル・アニメーション
// ==================================================

bool Player::LoadFbx(const char* file)
{
	//モデルが生成されてなかったら生成する
	if (m_pModel == nullptr) {
		m_pModel = new Model();

	}
	if (!m_pModel->Load(file))
	{
		return false;
	}
	m_idleAnime = m_pModel->AddAnimation("Assets/Animation/hero_idle.fbx");
	m_dashAnime = m_pModel->AddAnimation("Assets/Animation/hero_dash.fbx");
	if (m_idleAnime != Model::ANIME_NONE)
	{
		m_pModel->Play(m_idleAnime, true);
		m_currentAnime = m_idleAnime;
	}
	return true;

}

void Player::ChangeAnimation(Model::AnimeNo anime,bool loop)
{
	if (m_pModel == nullptr)
		return;

	if (anime == Model::ANIME_NONE)
		return;

	// 同じアニメーションなら切り替えない
	if (m_currentAnime == anime)
		return;

	// アニメーション切り替え
	m_pModel->Play(anime, loop);

	m_currentAnime = anime;
}

// 被弾時の処理
void Player::UpdateDamageFlash()
{
	if (m_damageFlashTimer > 0.0f)
	{
		m_damageFlashTimer -= GameTime::UnScaleDeltaTime();

		if (m_damageFlashTimer > 0.0f)
		{
			m_isVisible = static_cast<int>(m_damageFlashTimer / DAMAGE_FLASH_INTERVAL) % 2 != 0;
		}
		else
		{
			m_damageFlashTimer = 0.0f;
			m_isVisible = true;
		}
	}
}

// ==================================================
// エフェクト
// ==================================================
void Player::StopEffectHandle(int& handle)
{
	if (m_pEffekseer && handle >= 0)
		m_pEffekseer->Stop(handle);

	handle = -1;
}
void Player::UpdateDashEffectPosition()
{
	if (!m_pEffekseer || !IsDashing())
		return;

	const float angle =
		atan2f(m_dashDirX, m_dashDirZ);
	

	// 通常ダッシュエフェクト
	if (IsOverHeated()) StopEffectHandle(m_dashEffectHandle);
    if (USE_LEGACY_DASH_EFFECT && !IsOverHeated() && m_dashEffectRetry<=0.0f && !m_pEffekseer->IsPlaying(m_dashEffectHandle))
    {
        DirectX::XMFLOAT3 pos = m_pos;
        pos.y += 0.5f;
        m_dashEffectHandle = m_pEffekseer->PlayDashEffect(pos,0.25f,1.0f);
        m_dashEffectRetry=0.15f;
    }
    if (m_dashEffectHandle >= 0)
	{
		DirectX::XMFLOAT3 pos = m_pos;
		pos.y += 0.5f;

		m_pEffekseer->SetPosition(
			m_dashEffectHandle, pos);

		m_pEffekseer->SetRotation(
			m_dashEffectHandle,
			0.0f, angle + DirectX::XM_PI, 0.0f);
	}

	// 強制ダッシュエフェクト
	if (m_forceEffectHandle >= 0)
	{
        auto pos=m_pos; pos.y+=0.5f;
        m_pEffekseer->SetPosition(m_forceEffectHandle,pos);
		m_pEffekseer->SetRotation(
			m_forceEffectHandle,
			0.0f, angle+DirectX::XM_PI, 0.0f);
	}
}
void Player::UpdateOverHeatEffect()
{
	if (!m_pEffekseer)
		return;

	if (!IsOverHeated() || GetLife() <= 0)
	{
		StopEffectHandle(m_overHeatEffectHandle);
		return;
	}

	DirectX::XMFLOAT3 effectPos = m_pos;
	effectPos.y += 0.5f;

	if (m_overHeatEffectHandle < 0)
	{
		m_overHeatEffectHandle = m_pEffekseer->PlayOverHeatEffect(
			effectPos, 0.25f, 1.0f);
	}

	if (m_overHeatEffectHandle >= 0)
		m_pEffekseer->SetPosition(m_overHeatEffectHandle, effectPos);
}

void Player::UpdateDamageEffect()
{
	if (m_pEffekseer == nullptr) return;

	DirectX::XMFLOAT3 effectPos = m_pos;
	effectPos.y += 0.5f;

    m_pEffekseer->PlayDamageEffect(effectPos,0.25f,1.0f);
}

void Player::SetEffekseerManager(
	EffekseerManager* manager)
{
	m_pEffekseer = manager;
	if (m_trajectory != nullptr)
	{
		m_trajectory->SetEffekseerManager(manager);
	}
}
// ==================================================
// 当たり判定・ダメージ
// ==================================================

// 敵との接触判定
int Player::HitPlayer(Enemy** Enemys)
{
	DirectX::XMFLOAT3 PlayerPos = GetPos();
	DirectX::XMFLOAT3 PlayerScale = GetScale();

	for (int i = 0; i < MAX_ENEMY; i++) {
		// 関数宣言もスペル修正
		if (Enemys[i] == nullptr) { continue; }

		DirectX::XMFLOAT3 EnemyPos = Enemys[i]->GetPos();
		DirectX::XMFLOAT3 EnemyScale = Enemys[i]->GetScale();

		//敵とプレイヤーとの距離計算
		float DistanceX = PlayerPos.x - EnemyPos.x;
		float DistanceZ = PlayerPos.z - EnemyPos.z;

		//幅を半分ずつ足した距離を接触の境界にする処理
		float limitX = (PlayerScale.x + EnemyScale.x) * 0.5;
		float limitZ = (PlayerScale.z + EnemyScale.z) * 0.5;

		if (DistanceX * DistanceX + DistanceZ * DistanceZ < limitX * limitX + limitZ * limitZ) {
			return i;
		}
	}

	//最後まで見つからなかったら-1
	return -1;
}

//プレイヤーが死んだとき倒れる
void Player::DeadPlayerAction()
{
	const float dt = GameTime::UnScaleDeltaTime();

	constexpr float targetAngle = DirectX::XM_PIDIV2; // 90度
	constexpr float fallSpeed = 2.5f;                  // ラジアン/秒

	const float difference = targetAngle - m_rotation.x;
	const float step = fallSpeed * dt;

	// 目標角度を超えないように回転させる
	if (std::fabs(difference) <= step)
	{
		m_rotation.x = targetAngle;
	}
	else
	{
		m_rotation.x += (difference > 0.0f) ? step : -step;
	}
}

void Player::TakeDamage(int damage)
{
	// 死亡後に被弾処理や死亡エフェクトを繰り返さない
	if (m_state == State::DEAD || m_Life <= 0)
		return;

	// フィーバー中はダメージを受けない
	if (IsFever())
		return;

	if (damage > 0 && m_Life > 0)
		++ResultStorage::Get().damageCount;

	m_Life = (std::max)(0, m_Life - damage);

	m_damageFlashTimer = DAMAGE_FLASH_TIME;
	m_isVisible = false;

	UpdateDamageEffect();

	ResetDashSpeed();
	//カメラシェイク
	m_pCamera->StartShake(0.30f, 0.25f);

	if (m_pCombo != nullptr)
	{
		m_pCombo->ResetCombo();
	}
	m_pEnergy->OnEnemyKilled();

	if (m_Life == 0)
	{
		m_damageFlashTimer = 0.0f;
		m_isVisible = true;

		SetState(State::DEAD);

		StopEffectHandle(m_dashEffectHandle);
		StopEffectHandle(m_overHeatEffectHandle);

		if (m_pEffekseer)
		{
			DirectX::XMFLOAT3 effectPos = m_pos;
			effectPos.y += 0.5f;
			m_pEffekseer->PlayDeadEffect(effectPos, 0.25f, 1.0f);
		}
	}
}

int Player::GetLife() const
{
	return m_Life;
}


// ==================================================
// エネルギー・コンボ
// ==================================================
Energy* Player::GetEnergy()
{
	return m_pEnergy;
}

const Energy* Player::GetEnergy() const
{
	return m_pEnergy;
}

bool Player::IsOverHeated() const
{
	// フィーバー中はオーバーヒートを無視
	if (IsFever())
		return false;

	return m_pEnergy->IsOverheated();
}

Combo* Player::GetCombo()
{
	return m_pCombo;
}


// ==================================================
// フィーバータイム更新処理
// ==================================================

// フィーバー更新処理
void Player::UpdateFever()
{
	// 死亡時はフィーバー終了
	if (m_state == State::DEAD)
	{
		m_fever.End();
		return;
	}

	// スロー演出の影響を受けない時間
	m_fever.Update(GameTime::UnScaleDeltaTime());

	// FキーorYボタンが押された瞬間を判定
	const bool feverPrassed = IsKeyTrigger('F') || (m_nowFeverButton && !m_prevFeverButton);

	// フィーバー開始
	if (feverPrassed)
	{
		if (m_fever.Start())
		{
			// 被弾時の点滅を解除
			m_damageFlashTimer = 0.0f;
			m_isVisible = true;
		}
	}
}

Fever* Player::GetFever()
{
	return &m_fever;
}

const Fever* Player::GetFever() const
{
	return &m_fever;
}

bool Player::IsFever() const
{
	return m_fever.IsActive();
}


// ==================================================
// 軌跡爆破
// ==================================================

const std::vector<DirectX::XMFLOAT3>& Player::GetExplosionPoints() const
{
	return m_trajectory->GetExplosionPoints();
}

void Player::ClearExplosionPoints()
{
	m_trajectory->ClearExplosionPoints();
}
void Player::SetBurningTrail(const std::vector<DirectX::XMFLOAT3>& points,size_t segmentIndex,const DirectX::XMFLOAT3& pos)
{
	if (m_trajectory != nullptr)
	{
		m_trajectory->SetBurningTrail(points,segmentIndex,pos);
	}
}


// ==================================================
// 外部クラス
// ==================================================
void Player::SetCamera(Camera* camera)
{
	m_pCamera = camera;
}

float Player::GetRotationY() const
{
	return m_rotation.y;
}

void Player::SetWallManager(WallManager* wallManager)
{
	m_pWallManager = wallManager;
}

WallManager* Player::GetWallManager() const
{
	return m_pWallManager;
}

PlayerAfterimage* Player::GetPlayerAfterimage() 
{
	return &m_afterimage;
}
