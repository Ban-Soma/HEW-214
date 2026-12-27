#include "Enemy.h"
#include "Player.h"
#include "Geometory.h"
#include "ShaderList.h"
#include "Defines.h"
#include <DirectXMath.h>
#include<cmath>
#include "BulletPool.h"
#include "GameTime.h"
/// <summary>
/// XMVECTORSET() 　x,y,z,wの値をセット
/// XMVector3Length() 3次元ベクトルの長さを計算
/// XMVector3Normalize() 正規化
/// 
/// direction  ：　方向
/// distance   :  距離 
/// </summary>
/// 
/// 
/// 

Enemy::Enemy()
	: m_moveSpeed(0.0f)
	, m_EnemyCount(0)
	, m_EnemyLife(3)
	, m_pEnemy(nullptr)
	, m_pPlayer(nullptr)
	, m_pModel(nullptr)
	, m_pCamera(nullptr)
	, m_State(IDLE)
	, m_DeadTimer(0.0f)
	,m_hasHealDrop(false)
	,m_Active(false)
{
	
}

Enemy::~Enemy()
{
	SAFE_DELETE(m_pModel);
}

void Enemy::Update()
{
	
}
void Enemy::UpdateIdle()
{
	// プレイヤーが設定されていなければ処理を終了
	if (m_pPlayer == nullptr)	return;

	//プレイヤーの位置を取得
	DirectX::XMFLOAT3 playerPos = m_pPlayer->GetPos();

	//プレイヤーへの方向計算
	DirectX::XMVECTOR g_direction = DirectX::XMVectorSet(
		m_pPlayer->GetPos().x - m_pos.x,
		0.0f,
		m_pPlayer->GetPos().z - m_pos.z,
		0.0f
	);

	//プレイヤーとの距離を計算
	float g_distance = DirectX::XMVectorGetX(DirectX::XMVector3Length(g_direction));

	//移動前の位置を候補位置にコピー

	//距離が一定以下ならプレイヤーに近づく
	if (g_distance <= MAX_DISTANCE && g_distance > 0)
	{
		SetState(MOVE);
	}
	else if (g_distance < MIN_DISTANCE)
	{
		SetState(ATACK);
	}
}
void Enemy::UpdateMove()
{
	ChangeAnimation(m_moveAnime, true);
	FollowingEnemy();
}
void Enemy::UpdateAtack()
{
}
void Enemy::UpdateDamage()
{

}
void Enemy::UpdateStun()
{

}
void Enemy::UpdateDead()
{
	const float dt = GameTime::DeltaTime();
	m_DeadTimer+=dt;
	
	const float rotate = DirectX::XM_2PI * 5.0f;
	m_rotation.y +=rotate*dt;
	
	m_pos.y -= 30.0f * m_DeadTimer * dt;

	if (m_DeadTimer >= 0.5f)
	{
		SetState(DEADEND);
	}
}
void Enemy::UpdateDeadEnd()
{

}

void Enemy::ChangeAnimation(Model::AnimeNo anime, bool loop)
{
	if (m_pModel == nullptr)return ;
	if (anime == Model::ANIME_NONE)return;
	if (m_currentAnime == anime)return;
	if (m_pModel->GetPlayNo() == Model::ANIME_NONE)
	{
		m_pModel->Play(anime,loop);
	}
	else
	m_pModel->PlayBlend(anime, 0.15f, loop);
	m_currentAnime = anime;
}

bool Enemy::DownNotSpeedFollowing() const
{
	return true;
}


/*------------------------------*/
	//倒したら回復する処理
/*------------------------------*/
void Enemy::AddPlayerHeal(Player* player)
{
	if (player == nullptr)
		return;

	player->Heal(1);
}

void Enemy::SetHealDrop(bool enabled)
{
	m_hasHealDrop = enabled;
}

bool Enemy::HasHealDrop() const
{
	return m_hasHealDrop;;
}

//敵を倒したらフィーバーゲージの加算
void Enemy::AddFeverGauge(Fever* fever)
{
	if (fever == nullptr)
		return;

	fever->AddFever(5.0f);
}

void Enemy::SetFeverDrop(bool enabled)
{
	m_hasFeverDrop = enabled;
}

bool Enemy::HasFeverDrop() const
{
	return m_hasFeverDrop;
}


void Enemy::Draw()
{

	if (m_pModel == nullptr || m_pCamera == nullptr) return;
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
	m_pModel->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

	//深度テストの有効化

	SetDepthTest(DEPTH_ENABLE);
	
	if(m_pModel->UsesGlobalBones())
	m_pModel->SetGlobalBones();
	//メッシュ別にモデルを表示
	for (int i = 0; i < m_pModel->GetMeshNum();i ++)
	{
		//モデルのメッシュを取得
		const Model::Mesh* mesh = m_pModel->GetMesh(i);
		//メッシュに割り当てられるマテリアルを取得
		Model::Material material = *m_pModel->GetMaterial(mesh->materialID);
		material.ambient = { 0.7f,0.7f,0.7f,1.0f };

		//シェーダーにマテリアルを設定
		ShaderList::SetMaterial(material);
		//m_pModel->SetMeshBones(i);
		//モデルの描画(内部的に一括で行っていた描画処理を、メッシュごとの描画処理に変更)
		m_pModel->Draw(i);
	}

}


void Enemy::DrawShadow(
	const DirectX::XMFLOAT4X4& lightView,
	const DirectX::XMFLOAT4X4& lightProjection)
{
	if (m_pModel == nullptr || !IsActive())
		return;

	using namespace DirectX;

	XMMATRIX T = XMMatrixTranslation(
		m_pos.x, m_pos.y, m_pos.z);

	XMMATRIX Rx = XMMatrixRotationX(m_rotation.x);
	XMMATRIX Ry = XMMatrixRotationY(m_rotation.y);
	XMMATRIX Rz = XMMatrixRotationZ(m_rotation.z);

	XMMATRIX S = XMMatrixScaling(
		m_scale.x, m_scale.y, m_scale.z);

	XMMATRIX world = S * (Rx * Ry * Rz) * T;

	XMFLOAT4X4 fWorld;
	XMFLOAT4X4 fView;
	XMFLOAT4X4 fProjection;

	XMStoreFloat4x4(
		&fWorld,
		XMMatrixTranspose(world));

	XMStoreFloat4x4(
		&fView,
		XMMatrixTranspose(
			XMLoadFloat4x4(&lightView)));

	XMStoreFloat4x4(
		&fProjection,
		XMMatrixTranspose(
			XMLoadFloat4x4(&lightProjection)));

	ShaderList::SetWorld(fWorld);
	ShaderList::SetView(fView);
	ShaderList::SetProjection(fProjection);

	m_pModel->SetVertexShader(
		ShaderList::GetVS(ShaderList::VS_WORLD));

	m_pModel->DrawShadow();
}


void Enemy::SetPlayerPos(Player* pPlayer)
{
	m_pPlayer = pPlayer;
}

//敵の情報をもつ
void Enemy::SetEnemyList(Enemy** enemy, int count)
{
	m_pEnemy = enemy;
	m_EnemyCount = count;
}

//追従処理
void Enemy::FollowingEnemy()
{
	// プレイヤーが設定されていなければ処理しない
	if (m_pPlayer == nullptr)
		return;

	// このフレームの経過時間を取得する
	const float dt = GameTime::DeltaTime();

	// 経過時間がないフレームでは、移動・回転しない
	if (dt <= 0.0f)
		return;

	// プレイヤーの現在位置を取得する
	const DirectX::XMFLOAT3 playerPos = m_pPlayer->GetPos();

	// 敵からプレイヤーまでのX・Z方向の距離を計算する
	const float dx = playerPos.x - m_pos.x;
	const float dz = playerPos.z - m_pos.z;
	const float distance = std::sqrt(dx * dx + dz * dz);

	// =========================================
	// プレイヤーの方向へゆっくり向く
	// =========================================
	if (distance > 0.0001f)
	{
		// プレイヤーの方向を目標角度にする
		const float targetAngle = std::atan2(dx, dz);

		// 現在の向きから目標の向きまでの角度差を求める
		// sin/cosを通すことで、回転方向が遠回りにならないようにする
		const float angleDifference = std::atan2(
			std::sin(targetAngle - m_rotation.y),
			std::cos(targetAngle - m_rotation.y)
		);

		// 1秒間に回転できる角度（ラジアン）
		// 小さくすると、さらにゆっくり振り向く
		constexpr float TURN_SPEED = 2.0f;

		// このフレームで回転できる角度の上限
		const float maxTurn = TURN_SPEED * dt;

		// 角度差を、このフレームで回せる範囲に制限する
		const float turn = (std::max)(
			-maxTurn,
			(std::min)(angleDifference, maxTurn)
			);

		// 制限した角度だけ敵の向きを変える
		m_rotation.y += turn;
	}

	// =========================================
	// 追跡範囲の判定
	// =========================================

	// プレイヤーが追跡範囲より遠ければ待機状態にする
	if (distance > MAX_DISTANCE)
	{
		SetState(IDLE);
		return;
	}

	// 元の停止位置より近くなるよう、停止距離を設定する
	// MIN_DISTANCEより近づかないようにする
	const float STOP_DISTANCE =
		(std::max)(MIN_DISTANCE, MAX_DISTANCE * 0.4f);

	// 停止位置の少し手前から減速を始める距離
	const float SLOW_START_DISTANCE = STOP_DISTANCE + 2.0f;

	// 停止位置まで近づいたら攻撃状態に切り替える
	// 0.05fは距離のわずかな誤差に備えるための余裕
	constexpr float STOP_TOLERANCE = 0.05f;

	if (distance <= STOP_DISTANCE + STOP_TOLERANCE)
	{
		SetState(ATACK);
		return;
	}

	// =========================================
	// 距離に応じて移動速度を徐々に落とす
	// =========================================

	// 初期値は通常速度。ChargeEnemyは減速しないため1.0のまま使う
	float speedRatio = 1.0f;

	// 減速する敵だけ、停止位置に近づくほど速度の割合を下げる
	if (DownNotSpeedFollowing())
	{
		// 減速開始距離から停止位置までの間で速度の割合を計算する
		speedRatio =
			(distance - STOP_DISTANCE) /
			(SLOW_START_DISTANCE - STOP_DISTANCE);

		// 速度の割合が0～1の範囲を超えないようにする
		speedRatio = (std::max)(
			0.0f,
			(std::min)(speedRatio, 1.0f)
			);

		// 減速の開始と終了を滑らかにする
		speedRatio =
			speedRatio * speedRatio * (3.0f - 2.0f * speedRatio);
	}

	// 最高速度m_moveSpeedに速度の割合を掛けて、移動距離を計算する
	const float moveDistance = m_moveSpeed * dt * speedRatio;

	// 停止位置を通り越さないように、残り距離で移動量を制限する
	const float distanceToStop =
		(std::max)(0.0f, distance - STOP_DISTANCE);

	const float limitedMoveDistance =
		(std::min)(moveDistance, distanceToStop);

	// プレイヤーへ向かう方向を正規化する
	const float directionX = dx / distance;
	const float directionZ = dz / distance;

	// 移動後の候補位置を計算する
	DirectX::XMFLOAT3 nextPos = m_pos;
	nextPos.x += directionX * limitedMoveDistance;
	nextPos.z += directionZ * limitedMoveDistance;

	// =========================================
	// ほかの敵との重なりを確認する
	// =========================================

	bool bOverlap = false;

	// 敵同士で保つ距離
	constexpr float MIN_ENEMY_DISTANCE = 0.75f;

	if (m_pEnemy != nullptr)
	{
		for (int i = 0; i < m_EnemyCount; ++i)
		{
			Enemy* otherEnemy = m_pEnemy[i];

			// 存在しない敵、自分自身、非アクティブな敵は判定しない
			if (otherEnemy == nullptr ||
				otherEnemy == this ||
				!otherEnemy->IsActive())
			{
				continue;
			}

			// ほかの敵の位置を取得する
			const DirectX::XMFLOAT3 otherPos = otherEnemy->GetPos();

			// 移動後の位置とほかの敵とのX・Z距離を計算する
			const float enemyDx = nextPos.x - otherPos.x;
			const float enemyDz = nextPos.z - otherPos.z;

			// 最低距離より近ければ、重なるものとして移動を止める
			if (enemyDx * enemyDx + enemyDz * enemyDz <
				MIN_ENEMY_DISTANCE * MIN_ENEMY_DISTANCE)
			{
				bOverlap = true;
				break;
			}
		}
	}

	// ほかの敵と重ならない場合だけ、移動後の位置を反映する
	if (!bOverlap)
	{
		m_pos = nextPos;
	}
}
void Enemy::SetBulletPool(BulletPool* pool)
{
	m_pBulletPool = pool;
}

void Enemy::TakeDamage(int damage)
{
		if (m_EnemyLife <= 0) return; // すでに死んでいる場合は処理しない

		m_EnemyLife -= damage;// ダメージを受ける
		if (m_EnemyLife < 0)// 敵の体力が0未満にならないようにする
			m_EnemyLife = 0;
}


bool Enemy::IsAlive() const
{
	return m_EnemyLife>0;
}

bool Enemy::LoadEnemyFbx(const char* file)
{

	if (m_pModel == nullptr)
	{
		m_pModel = new Model();
	}
	if (!m_pModel->Load(file))
	{
		return false;
	}
	m_idleAnime = m_pModel->AddAnimation("Assets/Animation/teki_gun_idle.fbx");
	m_moveAnime = m_pModel->AddAnimation("Assets/Animation/teki_gun_idle.fbx");
	

	if (m_idleAnime != Model::ANIME_NONE)
	{
		m_pModel->Play(m_moveAnime, true);
		m_currentAnime = m_moveAnime;
	}
	return true;
	
}
bool Enemy::LoadSharedEnemyModel(
	const std::shared_ptr<Model>& source,
	Model::AnimeNo idleAnime,
	Model::AnimeNo moveAnime)
{
	if (!source) return false;
	if (!m_pModel) m_pModel = new Model();
	if (!m_pModel->CreateSharedInstance(source)) return false;

	m_idleAnime = idleAnime;
	m_moveAnime = moveAnime;
	m_currentAnime = Model::ANIME_NONE;
	if (m_moveAnime != Model::ANIME_NONE)
	{
		m_pModel->Play(m_moveAnime, true);
		m_currentAnime = m_moveAnime;
	}
	return true;
}
void Enemy::SetActive(bool active)
{
	m_Active = active;
}
bool Enemy::IsActive() const
{
	return m_Active;
}

//リセット
void Enemy::Reset()
{
    
   // m_moveSpeed =0.0f;
    m_EnemyLife = 1;
	m_rotation = { 0,0,0 };
  

    m_State = IDLE;
    m_DeadTimer = 0.0f;
	m_currentAnime = Model::ANIME_NONE;
	if (m_pModel && m_moveAnime != Model::ANIME_NONE)
	{
		m_pModel->Play(m_moveAnime, true);
		m_currentAnime = m_moveAnime;
	}
	m_hasHealDrop = false;
    m_Active = true;
}

void Enemy :: SetEnemyBulletPool(BulletPool* pool) 
{
	m_pBulletPool = pool;
}

void Enemy::SetEnemyCamera(Camera* camera)
{
	m_pCamera = camera;
}

// 状態の設定
void Enemy::SetState(State state)
{
	m_State = state;
}
// 状態の取得
Enemy::State Enemy::GetState()
{
	return m_State;
}

float Enemy::GetColision()
{
	return m_colision;
}

Effekseer::Handle Enemy::GetHandle()
{
	return m_healEffectHandle;
}

void Enemy::SetHandle(Effekseer::Handle handle)
{
	m_healEffectHandle = handle;
}
