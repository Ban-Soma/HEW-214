#pragma once
#include "Enemy.h"
#include "Camera.h"
#include "WaveManager.h"
#include "Fever.h"
#include "Defines.h"
#include "BulletPool.h"
#include <memory>
#include <vector>
#include <DirectXMath.h>
using namespace std;

class Player;
class EffekseerManager;


//敵の生成位置を保持する
//struct   EnemySpawnPoint
//{
//	float x;
//	float z;
//};

class EnemyManager{
private:
	//直近のスポーン履歴
	struct SpawnHistory
	{
		float x;
		float z;
		float remainingTime;
	};
	std::vector <SpawnHistory> m_spawnHistory;

	float m_spawnTimer = 0.0f;

	static constexpr float SPAWN_INTERVAL = 0.08f;//スポーン間隔
	static constexpr float SPAWN_MIN_DISTANCE = 8.0f;//プレイヤーからの最小距離
	static constexpr float SPAWN_MAX_DISTANCE = 18.0f;//プレイヤーからの最大距離

	static constexpr float MIN_ENEMY_DISTANCE = 2.0f;//敵同士の最小距離
	static constexpr float SPAWN_HISTORY_DISTANCE = 4.0f;//直近のスポーン位置との最小距離
	static constexpr float SPAWN_HISTORY_TIME = 5.0f;//直近のスポーン位置の履歴を保持する時間

	static constexpr int SPAWN_RETRY = 30;//スポーン位置の再試行回数
	static constexpr int SPAWN_COUNT_PER_TICK = 5;//スポーン間隔ごとの最大スポーン数
	static constexpr int INITIAL_ENEMY_COUNT = 10;//初期の敵の数
	static constexpr float INITIAL_SPAWN_MIN_RADIUS = 4.0f;//初期のスポーン半径
	static constexpr float INITIAL_SPAWN_MAX_RADIUS = 12.0f;//初期のスポーン半径

private:
	Enemy* m_pEnemy[MAX_ENEMY];
	Camera* m_pCamera;
	WaveManager* m_pWaveManager;
	Fever* m_pFever;
	Player* m_pPlayer;
	//enemyManagerに球のオブジェクトプールを持たせ
	//Enemyがそのポインタから球を発射する設計に変更
	BulletPool m_BulletPool;
	//スポーン位置の保持
	
	std::array<Bullet, BulletPool::MAX_BULLETS>* m_bullet;
	//現在使用している位置 -1の場合は未使用
	EffekseerManager* m_pEffekseer;
	
    

private:
	int m_DeadEnemyCount;  //死亡した敵の数をカウントする変数

private:
	//プレイヤーを中心とした範囲判定
	//Inside...(～の中に、中へなど)
	bool IsInsideSpawnArea(float x, float z);

	//敵の生成位置が有効か確認
	//Valid...有効
	bool IsValidSpawnPosition(float x, float z,bool isInitial);
	// スポーン位置の生成
	bool FindSpawnPosition(float& x, float& z,bool isInitial=false);

	bool IsVisibleFromCamera(float x, float z);

	void UpdateSpawnHistory(float dt);

	// 敵の生成
	void CreateEnemy(int slot, float x, float z);
	void SpawnInitialEnemies();
	//エフェクト
	void StopHealEffect(Enemy* enemy);
	void StopFeverEffect(Enemy* enemy);
public:
	//コンストラクタ
	EnemyManager();
	//デストラクタ
	~EnemyManager();

	//初期化
	void InitEnemyManager(Player* player);

	//更新
	void UpdateEnemyManager();

	//描画
	void DrawEnemyManager();
	void DrawShadow(
		const DirectX::XMFLOAT4X4& lightView,
		const DirectX::XMFLOAT4X4& lightProjection
	);

	//終了
	void UnInitEnemyManager();

	//敵の数と配置の管理
	//Population...個体数、個体群など文脈によってことなる
	void UpdateEnemyPopulation();
	//敵配列の取得
	Enemy* const* GetEnemies() const;
	void SetEnemyCamera(Camera* camera);
	//死亡した敵の処理
	void DeadEnemy();
	//死亡した敵の数を取得
	int GetDeadEnemyCount() const;

	//WAVEごとに出す敵の種類を替える
	bool WaveCreateEnemy(int slot) const;

	void SetWaveManager(WaveManager* waveManager);

	//フィーバーを設定
	void SetFever(Fever* fever);

	BulletPool* GetBulletPool();
	std::array<Bullet, BulletPool::MAX_BULLETS>* Getbullets();
	void SetEffekseerManager(EffekseerManager* manager);


	// 終了演出時に敵のエフェクトを停止
	void StopAllEnemyEffects();
	
};
