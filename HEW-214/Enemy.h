#pragma once
#include <DirectXMath.h>
#include <GameObject.h>
#include <Camera.h>
#include <Model.h>
#include <vector>
#include <memory>
#include "Bullet.h"
#include "EffekseerManager.h"

//クラスの前方宣言　不要なヘッダのインクルードを減らせる。
class Player;
class Fever;
class BulletPool;


class Enemy : public GameObject {
public:
	// プレイヤーの状態
	enum State {
		IDLE,   // 待機
		MOVE,   // 移動
		ATACK,  // 攻撃
		DAMAGE, // 被弾
		STUN,   // 行動不能(エネルギー切れなど？)
		DEAD,   // 死亡
		DEADEND,//完全死亡
	};

private:
	Enemy** m_pEnemy;
	Camera* m_pCamera;
	Fever* m_pFiver;

	Model::AnimeNo m_idleAnime = Model::ANIME_NONE;
	Model::AnimeNo m_moveAnime = Model::ANIME_NONE;

	Model::AnimeNo m_currentAnime = Model::ANIME_NONE;
	BulletPool* m_pBulletPool;
	bool m_Active;
	

protected:
	float m_moveSpeed; //的の移動スピード
	int m_EnemyCount; //フィールドに生成されてる敵の数
	int m_EnemyLife; //敵のHP
	float m_DeadTimer;
	float m_colision;

	Player* m_pPlayer;
	State m_State;
	Model* m_pModel;
	Effekseer::Handle m_healEffectHandle = -1;


public:
	//コンストラクタ
	Enemy();
	//デストラクタ
	virtual ~Enemy();
	//更新処理
	virtual void Update() = 0; //派生クラスで必ず実装
	//描画処理
	void Draw();
	void DrawShadow(const DirectX::XMFLOAT4X4& lightView, const DirectX::XMFLOAT4X4& lightProjection);
	//敵の情報を居ってる配列
	void SetEnemyList(Enemy** enmey, int count);
	//敵の更新
	void FollowingEnemy();

	// 弾丸
	void SetBulletPool(BulletPool* pool);
	//敵の体力消費処理
	//virtual void HitDamage(Player* player,int m_EnemyLife) = 0;

	//追従するプレイヤーの座標を取得
	void SetPlayerPos(Player* pPlayer);
	void TakeDamage(int damage);
	bool IsAlive() const;


	//カメラの処理
	void SetEnemyCamera(Camera* camera);
	bool LoadEnemyFbx(const char* file);
	bool LoadSharedEnemyModel(const std::shared_ptr<Model>& source,
		Model::AnimeNo idleAnime, Model::AnimeNo moveAnime);

	void SetActive(bool active);
	bool IsActive()const;
	void Reset();
	// 状態の設定
	void SetState(State state);
	void SetEnemyBulletPool(BulletPool* pool);
	// 状態の取得
	State GetState();
	float GetColision();
	Effekseer::Handle GetHandle();
	void SetHandle(Effekseer::Handle handle);

protected:
	// 状態別の更新処理
	void UpdateIdle();
	void UpdateMove();
	void UpdateAtack();
	void UpdateDamage();
	void UpdateStun();
	void UpdateDead();
	void UpdateDeadEnd();
	void ChangeAnimation(Model::AnimeNo anime, bool loop = true);

	//還俗するかどうか
	virtual bool DownNotSpeedFollowing() const;
public:
	//倒したら体力を回復する
	void SetHealDrop(bool enabled);
	bool HasHealDrop() const;
	void AddPlayerHeal(Player* player);

	//倒したらフィーバーゲージを増やす
	// public に追加
	void AddFeverGauge(Fever* fever);
	void SetFeverDrop(bool enabled);
	bool HasFeverDrop() const;

	

private:
	bool m_hasHealDrop = false;
	bool m_hasFeverDrop = false;
};
