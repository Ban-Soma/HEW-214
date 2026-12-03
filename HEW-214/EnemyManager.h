#pragma once
#include "Enemy.h"
#include "Camera.h"
#include "WaveManager.h"
#include "Defines.h"
#include "BulletPool.h"
#include <vector>

using namespace std;

class Player;

extern Player* g_player;

//敵の生成位置を保持する

struct   EnemySpawnPoint
{
	float x;
	float z;
};

class EnemyManager{
private:
	Enemy* m_pEnemy[MAX_ENEMY];
	Camera* m_pCamera;
	WaveManager* m_pWaveManager;
	//enemyManagerに球のオブジェクトプールを持たせ
	//Enemyがそのポインタから球を発射する設計に変更
	BulletPool m_BulletPool;
	//スポーン位置の保持
	vector< EnemySpawnPoint> m_spawnPoint;
	std::array<Bullet, BulletPool::MAX_BULLETS>* m_bullet;
	//現在使用している位置 -1の場合は未使用
    int m_activeSpawnIndex[MAX_ENEMY];

	
private:
	int m_DeadEnemyCount;  //死亡した敵の数をカウントする変数

private:
	//プレイヤーを中心とした範囲判定
	//Inside...(～の中に、中へなど)
	bool IsInsideSpawnArea(float x, float z);

	//敵の生成位置が有効か確認
	//Valid...有効
	bool IsValidSpawnPosition(float x, float z);

	// 敵の生成
	void CreateEnemy(int slot, int spawnIndex);
	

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

	//カメラ
	void SetEnemyCamera(Camera* camera);

	//死亡した敵の処理
	void DeadEnemy();
	//死亡した敵の数を取得
	int GetDeadEnemyCount() const;

	void SetWaveManager(WaveManager* waveManager);

	std::array<Bullet, BulletPool::MAX_BULLETS>* Getbullets();

	std::array<Bullet, BulletPool::MAX_BULLETS>* Getbullets();


};
