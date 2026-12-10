#include "Player.h"
#include <DirectXMath.h>
#include <ShaderList.h>
#include "Geometory.h"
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
#pragma comment(lib, "Xinput.lib")


Player::Player()
//モデル描画
	:m_pModel(nullptr)
	, m_state(State::IDLE)
	// ダッシュ用
	, m_dashDirX(0.0f)     // 移動方向X
	, m_dashDirZ(0.0f)      // 移動方向Z
	, m_dashDistance(DASH_DISTANCE)  // ダッシュ距離
	, m_dashSpeed(DASH_SPEED)    // 1フレームの移動量
	, m_dashRemaining(0.0f) // 残りの移動距離
	, m_prevRT(false)      // 前フレームRT入力状態
	, m_nowRT(false)        // RTを押しているか 
	//矢印表示
	, m_arrowAngle(0.0f)
	, m_stickDirX(0.0f)
	, m_stickDirZ(0.0f)
	, m_showArrow(false)
	//カメラ
	, m_pCamera(nullptr)
	, m_trajectory(nullptr)
	,m_Life(PLAYER_LIFE)
	,m_pWallManager(nullptr)
{
	m_pCombo = new Combo;
	m_pEnergy = new Energy;
	m_trajectory = new PlayerTrajectory;
}

Player::~Player()
{
	SAFE_DELETE(m_trajectory);
	SAFE_DELETE(m_pEnergy);
	SAFE_DELETE(m_pCombo);
	SAFE_DELETE(m_pModel);
}

void Player::Update()
{
	m_pModel->Step(GameTime::DeltaTime());
	m_nowRT = false;
	m_showArrow = false;
	
	const float dt = GameTime::DeltaTime();
	m_pEnergy->Update(dt);
	// ===== キーボード方向入力 =====
	float keyX = 0.0f;
	float keyZ = 0.0f;

	if (IsKeyPress('W')) keyZ += 1.0f;
	if (IsKeyPress('S')) keyZ -= 1.0f;
	if (IsKeyPress('A')) keyX -= 1.0f;
	if (IsKeyPress('D')) keyX += 1.0f;

	const float keyLength = std::sqrt(
		keyX * keyX + keyZ * keyZ
	);

	if (keyLength > 0.0f)
	{
		// 斜め入力でも速度が変わらないよう正規化
		keyX /= keyLength;
		keyZ /= keyLength;

		// ダッシュ方向候補
		m_stickDirX = keyX;
		m_stickDirZ = keyZ;

		// 矢印とプレイヤーの向き
		m_arrowAngle = std::atan2(keyX, keyZ);

		// ダッシュ中は反射方向を優先
		if (m_state != State::DASH)
		{
			m_rotation.y = m_arrowAngle;
		}

		m_showArrow = true;
	}


	// Xboxコントローラー
	// コントローラーの入力情報を格納する構造体
	XINPUT_STATE state{};

	// 入力状態を初期化
	m_hasDashStep = false;
	if (XInputGetState(0, &state) == ERROR_SUCCESS)
	{
		// 左スティック
		float x = state.Gamepad.sThumbLX / 32768.0f;
		float z = state.Gamepad.sThumbLY / 32768.0f;

		// デッドゾーン
		float length = sqrtf(x * x + z * z);

		float moveX = 0.0f;
		float moveZ = 0.0f;

		if (length >= 0.2f && m_pCamera)
		{
			// 入力方向を単位化
			x /= length; z /= length;

			// カメラからプレイヤーに向かう水平前方向を求める
			DirectX::XMFLOAT3 camPos = m_pCamera->GetPos();
			DirectX::XMVECTOR vForward = DirectX::XMVectorSet(m_pos.x - camPos.x, 0.0f, m_pos.z - camPos.z, 0.0f);
			vForward = DirectX::XMVector3Normalize(vForward);
			DirectX::XMFLOAT3 forward;
			DirectX::XMStoreFloat3(&forward, vForward);

			// 水平右方向
			DirectX::XMFLOAT3 right{ forward.z,0.0f,-forward.x };

			// スティック入力をワールド座標の移動方向に変換
			moveX = right.x * x + forward.x * z;
			moveZ = right.z * x + forward.z * z;

			m_stickDirX = moveX;
			m_stickDirZ = moveZ;
			//矢印の回転
			m_arrowAngle = atan2f(moveX, moveZ);
			//プレイヤの回転
			m_rotation.y = atan2f(moveX, moveZ);
			m_showArrow = true;
		}

		// スティックがデッドゾーン内でもRT状態を記録する
		m_nowRT = state.Gamepad.bRightTrigger > 30;


	}


	const bool dashPressed =IsKeyTrigger(VK_SPACE) ||(m_nowRT && !m_prevRT);

	// 待機・通常移動中だけカウント
	if (m_state == State::IDLE ||
		m_state == State::MOVE)
	{
		// 通常ダッシュ入力があった場合
		if (dashPressed && m_showArrow &&
			!m_pEnergy->IsOverheated())
		{
			StartDash(
				m_stickDirX,
				m_stickDirZ
			);
		}
		else
		{
			const float interval = GetAutoDashInterval();
			if (!m_pEnergy->IsOverheated() && interval > 0.0f)
			{
				m_autoDashTimer += GameTime::UnScaleDeltaTime();
				if (m_autoDashTimer >= interval)
				{
					const float angle = m_rotation.y;
					const float dirX = sinf(angle);
					const float dirZ = cosf(angle);

					StartDash(dirX, dirZ);
				}
			}
		}
	}
		
	// ステート別の更新処理
	switch (m_state)
	{
	case State::IDLE: UpdateIdle(); break;
	case State::MOVE: UpdateMove(); break;
	case State::DASH: UpdateDash(); break;
	case State::DAMAGE: UpdateDamage(); break;
	case State::STUN: UpdateStun(); break;
	case State::DEAD: UpdateDead(); break;
	}

	// 前フレームのRT入力状態を取得
	m_prevRT = m_nowRT;

	// 軌跡の更新
	m_trajectory->Update();

	m_pCombo->UpdateCombo(GameTime::DeltaTime());
}

void Player::SetEffekseerManager(
	EffekseerManager* manager)
{
	m_pEffekseer = manager;
}
void Player::Draw()
{
	if (m_pModel) {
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
		ShaderList::SetPBRMaterial(0.3f, 0.5f);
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
			//深度テストの有効化
		}
	}
	CollisionManager::DrawDebugSphere(m_pos, PLAYER_COLLISION+0.3);
	// 軌跡の描画
	m_trajectory->Draw();
	//矢印の描画
	if (m_showArrow) DrawArrow();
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

void Player::DrawArrow()
{
	//プレイヤーの足元の高さ
	float arrowY = m_pos.y - m_scale.y * 0.5f + 0.03f;

	//矢印の読み込み
	 // 矢印を構成するパーツの描画
	auto DrawArrowPart = [&](float x, float z,
		float scaleX, float scaleZ,
		float angle)
		{
			DirectX::XMMATRIX S = DirectX::XMMatrixScaling(scaleX, 0.025f, scaleZ);
			DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(x, 0.0f, z);
			DirectX::XMMATRIX R = DirectX::XMMatrixRotationY(m_arrowAngle + angle);
			DirectX::XMMATRIX TPlayer = DirectX::XMMatrixTranslation(m_pos.x, arrowY, m_pos.z);
			DirectX::XMMATRIX mat = S * T * R * TPlayer;
			mat = DirectX::XMMatrixTranspose(mat);
			DirectX::XMFLOAT4X4 fMat;
			DirectX::XMStoreFloat4x4(&fMat, mat);

			Geometory::SetWorld(fMat);
			Geometory::DrawBox();
		};

	// 矢印の棒部分
	DrawArrowPart(0.0f, 0.20f, 0.04f, ARROW_SCALE_Z, 0.0f);
}

int Player::HitPlayer(Enemy** Enemys)
{
	DirectX::XMFLOAT3 PlayerPos = GetPos();
	DirectX::XMFLOAT3 PlayerScale = GetScale();

	for (int i = 0; i < MAX_ENEMY; i++) {
		// 関数宣言もスペル修正
		if (&Enemys[i] == nullptr) { continue; }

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

void Player::SetCamera(Camera* camera)
{
	m_pCamera = camera;
}

bool Player::LoadFbx(const char* file)
{
	//モデルが生成されてなかったら生成する
	if (m_pModel == nullptr) {
		m_pModel = new Model();
		
	}
	if(!m_pModel->Load(file))
	{
		return false;
	}
	m_idleAnime = m_pModel->AddAnimation("Assets/Animation/hero_idle.fbx");
	m_dashAnime = m_pModel->AddAnimation("Assets/Animation/hero_dash.fbx");
	if(m_idleAnime!=Model::ANIME_NONE)
	{
		m_pModel->Play(m_idleAnime, true);
		m_currentAnime = m_idleAnime;
	}
	return true;
}

void Player::ChangeAnimation(	Model::AnimeNo anime,bool loop)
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


void Player::SetState(State state)
{
	m_state = state;
}

Player::State Player::GetState()
{
	return m_state;
}

// 待機状態
void Player::UpdateIdle()
{
	// 方向が指定されている場合
	if (m_showArrow)
	{
			SetState(State::DASH);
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


void Player::UpdateDash()
{
	const float dt = GameTime::DeltaTime();

	if (m_dashRemaining <= 0.0001f)
	{
		m_dashRemaining = 0.0f;
		return;
	}

	const float length = sqrtf(m_dashDirX * m_dashDirX +m_dashDirZ * m_dashDirZ);

	if (length <= 0.000001f)
	{
		m_dashRemaining = 0.0f;
		return;
	}

	m_dashDirX /= length;
	m_dashDirZ /= length;

	// ====================================
	// 壁への接近を予測
	// ====================================
	

	if (m_pWallManager != nullptr)
	{
		const float lookAheadDistance = (std::min)(m_dashRemaining,m_dashSpeed * SLOW_LEAD_TIME);

		DirectX::XMFLOAT3 start = m_pos;
		DirectX::XMFLOAT3 end = start;

		end.x += m_dashDirX * lookAheadDistance;
		end.z += m_dashDirZ * lookAheadDistance;

		WallManager::WallHit hit;

		if (m_pWallManager->SweepCircleXZ(start,end,PLAYER_COLLISION,hit))
		{
			GameTime::StartReflectionSlow();
		}
	}

	// ====================================
	// 今フレームの移動予定を作成
	// ====================================
	const float distance = m_dashSpeed * dt;
	PrepareDashSegment(distance);
}
void Player::CommitDashStep(float t)
{
	if (!m_hasDashStep)
		return;

	t = (std::max)(0.0f, (std::min)(t, 1.0f));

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
}

void Player::ReflectDash(
	const DirectX::XMFLOAT3& normal)
{
	if (!IsDashing())
		return;

	const float dot =
		m_dashDirX * normal.x +
		m_dashDirZ * normal.z;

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


void Player::PrepareDashSegment(float distance)
{
	m_hasDashStep = false;

	if (!IsDashing() || m_dashRemaining <= 0.0001f)
		return;

	distance = (std::max)(0.0f,
		(std::min)(distance, m_dashRemaining));

	if (distance <= 0.0001f)
		return;

	// 反射後の現在座標が新しい開始座標
	m_dashStepStart = m_pos;
	m_dashPreviousPos = m_pos;
	m_dashStepEnd = m_pos;

	m_dashStepEnd.x += m_dashDirX * distance;
	m_dashStepEnd.z += m_dashDirZ * distance;

	m_hasDashStep = true;
}

void Player::AddDashDistance(float distance)
{
	if (!IsDashing() || distance <= 0.0f)
		return;

	m_dashRemaining += distance;
}

float Player::GetDashRemaining() const
{
	return m_dashRemaining;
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
}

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
	return m_pEnergy->IsOverheated();
}

std::uint64_t Player::GetDashId() const
{
	return m_dashId;
}

void Player::SetWallManager(WallManager* wallManager)
{
	m_pWallManager = wallManager;
}

Combo* Player::GetCombo()
{
	return m_pCombo;
}

DirectX::XMFLOAT3 Player::GetDashPreviousPos() const
{
	return m_dashPreviousPos;
}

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


void Player::StartDash(float dirX, float dirZ)
{
	if (IsDashing())
		return;

	if (m_pEnergy->IsOverheated())
		return;

	const float length = sqrtf(
		dirX * dirX + dirZ * dirZ
	);

	if (length < 0.0001f)
		return;

	// ダッシュ方向を正規化
	m_dashDirX = dirX / length;
	m_dashDirZ = dirZ / length;

	// ダッシュ距離
	m_dashRemaining = m_dashDistance;

	// 新しいダッシュID
	++m_dashId;

	// 未入力時間をリセット
	m_autoDashTimer = 0.0f;

	// エネルギー消費
	m_pEnergy->ConsumeDash();

	// 軌跡の開始地点
	m_trajectory->AddPoint(m_pos);

	// プレイヤーの向きをダッシュ方向にする
	m_rotation.y = atan2f(
		m_dashDirX,
		m_dashDirZ
	);

	// ダッシュ状態に変更
	SetState(State::DASH);
	// ダッシュアニメーションを再生
	ChangeAnimation(m_dashAnime, true);
	if (m_pEffekseer != nullptr)
	{
		const Effekseer::Handle handle =m_pEffekseer->Play(m_pos.x,m_pos.y + 0.5f,m_pos.z);

		if (handle >= 0)
		{
			// エフェクトを10%の大きさにする
			m_pEffekseer->SetScale(handle, 0.1f);

			// +Z方向がエフェクトの正面という前提
			const float angle = std::atan2(m_dashDirX, m_dashDirZ)+DirectX::XM_PI;

			// ブリンク方向に回転
			m_pEffekseer->SetRotation(handle, 0.0f,angle,0.0f);
			m_pEffekseer->SetSpeed(handle, 5.0f);
		}
	}
}
void Player::UpdateDashEffectPosition()
{
	if (m_pEffekseer == nullptr ||
		m_dashEffectHandle < 0)
	{
		return;
	}

	if (!IsDashing())
		return;

	DirectX::XMFLOAT3 effectPos = m_pos;
	effectPos.y += 0.5f;

	m_pEffekseer->SetPosition(
		m_dashEffectHandle,
		effectPos
	);
}

void Player::StopDashAt(const DirectX::XMFLOAT3& pos)
{
	if (!IsDashing())return;
	m_pos = pos;
	EndDash();
}

void Player::EndDash()
{
	if (m_state != State::DASH)
		return;

	m_dashRemaining = 0.0f;

	m_pEnergy->OnDashEnd();
	m_trajectory->AddPoint(m_pos);

	// ダッシュエフェクト停止
	if (m_pEffekseer != nullptr &&
		m_dashEffectHandle >= 0)
	{
		m_pEffekseer->Stop(m_dashEffectHandle);
	}

	m_dashEffectHandle = -1;
	if (m_showArrow)
	{
		SetState(State::MOVE);
	}
	else
	{
		SetState(State::IDLE);
	}
	// 通常アニメーションへ戻す
	ChangeAnimation(m_idleAnime, true);
}


float Player::GetAutoDashInterval() const
{


	const int combo = m_pCombo->GetCombo();

	// 10コンボごとに0.2秒短縮
	const int stepCount = combo / COMBO_STEP;

	const float interval =
		BASE_INTERVAL -
		stepCount * REDUCTION_PER_STEP;

	return (std::max)(MIN_INTERVAL, interval);
}

float Player::GetAutoDashRemaining() const
{
	return (std::max)(
		0.0f,
		GetAutoDashInterval() - m_autoDashTimer
		);
}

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


bool Player::IsDashing() const
{
	return m_state == State::DASH;
}
bool Player::HasDashStep() const
{
	return m_hasDashStep;
}

const DirectX::XMFLOAT3& Player::GetDashStepStart() const
{
	return m_dashStepStart;
}

const DirectX::XMFLOAT3& Player::GetDashStepEnd() const
{
	return m_dashStepEnd;
}

WallManager* Player::GetWallManager() const
{
	return m_pWallManager;
}


void Player::TakeDamage(int damage)
{
	m_pCombo->ResetCombo();
	m_pEnergy->OnEnemyKilled();
	if (damage <= 0 || m_Life <= 0)
		return;

	m_Life = (std::max)(0, m_Life - damage);
	
}

float Player::GetAddDishSpeed(float Addspeed)
{
	return m_dashSpeed += Addspeed;
}

int Player::GetLife() const 
{
	return m_Life;
}

