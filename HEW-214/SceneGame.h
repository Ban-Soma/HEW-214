#ifndef __SCENE_GAME_H__
#define __SCENE_GAME_H__

#include "Scene.h"
#include "Ground.h"
#include "Goal.h"
#include "Camera.h"
#include "Model.h"
#include "Player.h"
#include "EnemyManager.h"
#include "WaveManager.h"
#include "CombatSystem.h"
#include "Defines.h"
#include "DebugInfo.h"
#include "Energy.h"
#include "Combo.h"
#include "BulletPool.h"
#include "BloomEffect.h"
#include "FloorRenderer.h"
#include "WallManager.h"
#include "ElectricLightManager.h"
#include "SceneLightManager.h"
#include "RoomReflectionProbe.h"
#include "SceneShadowManager.h"
#include "WaveUI.h"
#include "AutoDashGauge.h"
#include "UIManager.h"
#include "Font/FontSystem.h"
#include "Explosion.h"
#include "EffekseerManager.h"
#include "Font/TextObject.h"

class SceneGame : public Scene
{
public:
	SceneGame();
	~SceneGame();
	void Update() final;
	void Draw() final;


private:
	Ground* m_pGround;//地面オブジェクト
	Goal* m_pGoal;//ゴールオブジェクト
	Camera* m_pCamera; //ゲーム中に動かすカメラ
	Model* m_pModel;
	Player* m_pPlayer;
	EnemyManager* m_pEnemyManager;
	WaveManager* m_pWaveManager;
	Combo* m_combo;
	CombatSystem* m_combatSystem;
	BulletPool m_BulletPool;
	BloomEffect m_bloom;
	FloorRenderer m_floorRenderer;
	WallManager m_wallManager;
	ElectricLightManager m_electricLights;
	SceneLightManager m_sceneLights;
	RoomReflectionProbe m_roomProbe;
	SceneShadowManager m_sceneShadows;
	DebugInfo m_debugInfo; // デバッグ情報表示用
	DebugValues m_debugValues; // デバッグ情報の値
	WaveUI m_waveUI; // Wave UI表示用
	AutoDashGauge m_autoDashGauge; // 自動ダッシュゲージ表示用
	UIManager m_uiManager;
	FontSystem m_fontsystem;
	TextObject m_countdownText;//カウントダウン用テキスト
	Explosion m_explosion; //爆発
	EffekseerManager m_effekseer;

private:
	enum StartCountdownState//スタート時のカウントダウン用sテート
	{
		WaitFadeIn,//フェードイン待ち
		Countdown,//カウントダウン中
		Playing//プレイ画面に移行
	};

	StartCountdownState m_startCountdownState;
	float m_countdownNum;//カウントダウン用タイマー

	enum GameOverState//ゲームオーバー時のステート管理
	{
		NowPlay,//プレイ時
		CameraMove,//演出用カメラ移動
		DeadAnime,//死亡時のアニメーション
		DeadWait,//倒れた状態で待機
		ClearAnime,//クリアアニメーション
		ClearWait,//クリア後の待機
		FadeIn,//フェードイン開始
	};

	GameOverState m_GameOverState;
	float m_DeadAnimeTimer;//ゲームオーバー時のアニメーション時間
	float m_DeadWaitTimer; //アニメーション後の待機時間

	// ゲームクリア演出
	bool m_isClearResult = false;
	float m_ClearAnimeTimer = 0.0f;
	float m_ClearWaitTimer = 0.0f;
};

#endif // __SCENE_GAME_H__