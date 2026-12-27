#include "SceneGame.h"
#include "ResultData.h"
#include "Defines.h"
#include "Geometory.h"
#include "CameraDebug.h"
#include "EnemyManager.h"
#include "CombatSystem.h"
#include "time.h"
#include "DirectXMath.h"
#include "CollisionManager.h"
#include "GameTime.h"
#include "Profiler.h"
#include "SoundManager.h"

SceneGame::SceneGame()
	:m_pGround(nullptr)
	,m_pGoal(nullptr)
	,m_combo(nullptr)
	,m_pCamera(nullptr)
	,m_pModel(nullptr)
	,m_pPlayer(nullptr)
	,m_pEnemyManager(nullptr)
	,m_pWaveManager(nullptr)
	,m_combatSystem(nullptr)
	,m_startCountdownState(StartCountdownState::WaitFadeIn)
	,m_countdownNum(3.0f)
	,m_countdownText(m_fontsystem)
	,m_GameOverState(GameOverState::NowPlay)
	,m_DeadAnimeTimer(0.7f)
	, m_DeadWaitTimer(0.8f)
{
	// 乱数の初期化
	ResultStorage::Reset();

	srand((unsigned int)time(NULL));

	m_fontsystem.Initialize(GetDevice(), GetContext(), ASSETFONT,128);
	if (!m_bloom.Initialize(GetDefaultRTV()->GetWidth(), GetDefaultRTV()->GetHeight()))
	{
		DebugBreak();
	}

	//カウントダウンテキストの描画用
	m_countdownText.SetText("3");
	m_countdownText.SetMaxWidth(static_cast<float>(SCREEN_WIDTH));
	m_countdownText.SetAlignment(TextAlignment::Center);
	m_countdownText.SetPosition(0.0f, SCREEN_HEIGHT / 2.0f - 100.0f);
	m_countdownText.SetScale(1.0f);

	
	m_pGround = new Ground();
	m_pGround->SetPos(0.0f, 0.0f, 0.0f);
	m_pGround->SetScale(3.0f, 0.2f, 3.0f);
	if (!m_floorRenderer.Init(GROUND_SCALE, GROUND_SCALE, 0.1f))
	{
		DebugBreak();
	}
	
	if (!m_roomProbe.Init(128)) {
		DebugBreak();
	};

	
	m_floorRenderer.SetReflectionProbe(&m_roomProbe);

	
	m_floorRenderer.SetProbeBox(
		{ 0.0f, 3.0f, 0.0f },
		{ 25.0f, 6.0f, 25.0f }
	);

	
	m_floorRenderer.SetIBLStrength(
		1.0f, 
		0.00f 
	);

	
	m_floorRenderer.SetReflection(0.0f, 0.0f);
	m_floorRenderer.SetMaterial(1.0f, 1.0f);
	
	m_sceneLights.Clear();
			m_sceneLights.AddSpotLight(
				{ 0.0f, 8.0f, 0.0f },   // 光源のワールド座標
				{ 0.0f, -1.0f, 0.0f },  // 照射方向（真下）
				120.0f,                 // 光の届く半径
				100.0f,                 // 光の強さ
				18.0f,                 // 内側の角度
				80.0f,                 // 外側の角度
				{ 1.0f, 0.96f, 0.88f } // 光の色
			);
	if (!m_sceneShadows.Init(1024))
	{
		DebugBreak();
	}

	if (!m_sceneShadows.SyncFromLights(m_sceneLights))
	{
		DebugBreak();
	}

	m_floorRenderer.SetSceneShadows(&m_sceneShadows);

	m_wallManager.Init("Assets/Texture/Shadow1.png");
	m_bloom.SetThreshold(BLOOM_THRESHOLD);
	m_bloom.SetStrength(BLOOM_STRENGTH);
	m_bloom.SetExposure(BLOOM_EXPOSURE);
	m_bloom.SetToneMapping(true);

	m_floorRenderer.SetTileSize(TITLE_SIZE);
	m_pGoal = new Goal();
	m_pGoal->SetPos(0.0f, 1.0f, 0.0f);
	m_pGoal->SetScale(0.2f,0.2f,0.2f);

	m_pCamera = new CameraDebug();

	m_pPlayer = new Player();;
	m_pPlayer->SetPos(0.0f, 0.2f, 0.0f);
	m_pPlayer->SetScale(0.1f, 0.1f, 0.1f);
	m_pPlayer->LoadFbx("Assets/Model/hero.fbx");
	m_pPlayer->GetPlayerAfterimage()->Initialize();
	m_pPlayer->SetCamera(m_pCamera);
	m_pPlayer->SetWallManager(&m_wallManager);
	m_pPlayer->Update();
	m_pCamera->FollowPlayer(m_pPlayer->GetPos(), false);
	m_pCamera->Update();
	m_pCamera->StartIntroCamera(m_pPlayer->GetPos(), m_pPlayer->GetRotationY());

	
	m_pWaveManager = new WaveManager();
	m_pEnemyManager = new EnemyManager();
	m_pEnemyManager->SetEnemyCamera(m_pCamera);
	m_pEnemyManager->SetWaveManager(m_pWaveManager);
	
	m_pEnemyManager->InitEnemyManager(m_pPlayer);


	m_combatSystem = new CombatSystem;
	m_combatSystem->Register(m_pPlayer, m_pEnemyManager);
	m_combatSystem->SetElectricLightManager(&m_electricLights);
	m_combatSystem->SetCamera(m_pCamera);
	m_combatSystem->SetWaveManager(m_pWaveManager);

	if (!m_effekseer.Init())
	{
		OutputDebugStringA("Effekseer initialization failed/n");
	}
	if (!m_effekseer.LoadEffect(u"Assets/Effekseer/SonicBoomLightningblue.efk"))
	{
		OutputDebugStringA("Effekseer Load Failed\n");
	}
	if (!m_effekseer.LoadTrailEffect(u"Assets/Effekseer/trajectory.efk"))
	{
		OutputDebugStringA("Trail effect load failed\n");
	}
	if (!m_effekseer.LoadDashEndEffect(u"Assets/Effekseer/DashEnd.efk"))
	{
		OutputDebugStringA("DashEnd effect load failed\n");
	}
	if (!m_effekseer.LoadEnemyDeathEffect(u"Assets/Effekseer/Impact.efk"))
	{
		OutputDebugStringA("EnemyDeath effect load failed\n");
	}
	if (!m_effekseer.LoadTrajectoryExplosionEffect(u"Assets/Effekseer/LightningStrike.efk"))
	{
		OutputDebugStringA("TrajectoryExplosion effect load failed\n");
	}
	if (!m_effekseer.LoadDamageEffect(u"Assets/Effekseer/MonsterRoar.efk"))
	{
		OutputDebugStringA("Damage effect load failed\n");
	}
	if (!m_effekseer.LoadHealEffect(u"Assets/Effekseer/recovery.efk"))
	{
		OutputDebugStringA("Damage effect load failed\n");
	}
	if (!m_effekseer.LoadOverHeatEffect(u"Assets/Effekseer/MissileBoost.efk"))
	{
		OutputDebugStringA("Damage effect load failed\n");
	}
	if (!m_effekseer.LoadDashEffect(u"Assets/Effekseer/Lightning.efk"))
	{
		OutputDebugStringA("Damage effect load failed\n");
	}
	if (!m_effekseer.LoadExploEffect(u"Assets/Effekseer/LightningStrike.efk"))
	{
		OutputDebugStringA("Damage effect load failed\n");
	}
	if (!m_effekseer.LoadForceEffect(u"Assets/Effekseer/SonicBoomLightningred.efk"))
	{
		OutputDebugStringA("Damage effect load failed\n");
	}
	if (!m_effekseer.LoadDeadEffect(u"Assets/Effekseer/Flame.efk"))
	{
		OutputDebugStringA("Damage effect load failed\n");
	}

	m_pPlayer->SetEffekseerManager(&m_effekseer);
	m_combatSystem->SetEffekseerManager(&m_effekseer);
	m_pEnemyManager->SetEffekseerManager(&m_effekseer);

	ID3D11Device* device = GetDevice();
	ID3D11DeviceContext* context = GetContext();

	m_debugInfo.Initialize(device, context, ASSETFONT);
	m_debugInfo.RegisterPlayer(m_pPlayer);
	m_debugInfo.RegisterEnemyManager(m_pEnemyManager);
	m_debugInfo.RegisterEnergy(m_pPlayer->GetEnergy());
	
	m_waveUI.Initialize(device, context,m_fontsystem);
	if (!m_autoDashGauge.Initialize(device))
	{
		OutputDebugStringA("AutoDashGauge initialization failed!\n");
		DebugBreak();
	}
	m_uiManager.Initialize(GetDevice(), *m_pPlayer,m_fontsystem);
	g_sound.PlayBgm(BgmCue::Game);
}

SceneGame::~SceneGame()
{
	SAFE_DELETE(m_combatSystem);
	SAFE_DELETE(m_pWaveManager);
	SAFE_DELETE(m_pEnemyManager);
	SAFE_DELETE(m_pPlayer);
	SAFE_DELETE(m_pModel);
	SAFE_DELETE(m_pCamera);
	SAFE_DELETE(m_pGoal);
	SAFE_DELETE(m_pGround);
	m_uiManager.Finalize();
	m_effekseer.Uninit();
	m_debugInfo.Finalize();
	m_waveUI.Finalize();
	m_autoDashGauge.Finalize();
	m_floorRenderer.SetReflectionProbe(nullptr);
	m_roomProbe.Uninit();
	m_floorRenderer.Uninit();

}

void SceneGame::Update()
{	
	PROFILE_SCOPE("SceneGame.Update");

	//スタートカウントダウンステートがフェード待機状態の処理
	if (m_startCountdownState == StartCountdownState::WaitFadeIn)
	{
		m_wallManager.UpdateOcclusion(m_pCamera->GetPos(), m_pPlayer->GetPos());

		//フェートが終わっていたらステートをカウントダウンに切り替える
		if (!m_pFade || (m_pFade->IsFadeIn() && m_pFade->IsFinish()))
		{
			m_startCountdownState = StartCountdownState::Countdown;
		}
		return;
	}

	//スタートカウントダウンステートがカウントダウン状態の処理
	if (m_startCountdownState == StartCountdownState::Countdown)
	{
		const float dt = GameTime::UnScaleDeltaTime();
		m_countdownNum -= dt;//一秒ずつカウントダウン

		m_pCamera->UpdateIntroCamera(dt);

		m_wallManager.UpdateOcclusion(m_pCamera->GetPos(), m_pPlayer->GetPos());

		if (m_countdownNum <= 0.0f)
		{
			m_countdownNum = 0.0f;
			m_startCountdownState = StartCountdownState::Playing;
		}

		const int number =
			static_cast<int>(std::ceil(m_countdownNum));
		m_countdownText.SetText(std::to_string(number));

		return;
	}

	if (m_GameOverState != GameOverState::NowPlay &&
		m_GameOverState != GameOverState::FadeIn)
	{
		const float dt = GameTime::UnScaleDeltaTime();

		switch (m_GameOverState)
		{
		case GameOverState::CameraMove:
		{
			// カメラだけ移動
			m_pCamera->UpdateResultCamera(dt);

			if (m_pCamera->IsResultCameraFinished())
			{
				// クリア
				if (m_isClearResult)
				{
					m_pPlayer->StartClearAction();
					m_GameOverState = GameOverState::ClearAnime;
				}
				// ゲームオーバー
				else
				{
					m_GameOverState = GameOverState::DeadAnime;
				}
			}
			break;
		}
		case GameOverState::DeadAnime:
		{
			m_pPlayer->Update(); // プレイヤーが倒れる
			m_DeadAnimeTimer -= dt; // 死亡演出時間を減らす

			// 倒れる演出が終了したら待機状態
			if (m_DeadAnimeTimer <= 0.0f)
			{
				m_DeadAnimeTimer = 0.0f;
				m_GameOverState = GameOverState::DeadWait;
			}
			break;
		}
		case GameOverState::DeadWait:
		{
			m_DeadWaitTimer -= dt; // 倒れた状態を一定時間映す

			if (m_DeadWaitTimer <= 0.0f)
			{
				m_DeadWaitTimer = 0.0f;
				m_GameOverState = GameOverState::FadeIn;
			}
			break;
		}
		case GameOverState::ClearAnime:
		{
			// 勝利アクション更新
			m_pPlayer->UpdateClearAction(dt);
			// アクション終了後待機状態
			if (m_pPlayer->IsClearActionFinished())
			{
				m_GameOverState = GameOverState::ClearWait;
			}
			break;
		}
		case GameOverState::ClearWait:
		{
			// クリア演出後の待機時間
			m_ClearWaitTimer -= dt;

			if (m_ClearWaitTimer <= 0.0f)
			{
				m_ClearWaitTimer = 0.0f;
				m_GameOverState = GameOverState::FadeIn;
			}
			break;
		}

		default:
			break;
		}

		// 壁の遮蔽判定
		m_wallManager.UpdateOcclusion(m_pCamera->GetPos(), m_pPlayer->GetPos());
		// 演出中もエフェクト更新
		m_effekseer.Update(dt);

		return;
	}

	// プレイヤー死亡判定
	if (m_GameOverState == GameOverState::NowPlay &&
		m_pPlayer->GetLife() <= 0)
	{
		m_isClearResult = false;

		// カメラ演出
		m_GameOverState = GameOverState::CameraMove;

		// 演出の初期化
		m_DeadAnimeTimer = 0.7f;
		m_DeadWaitTimer = 0.8f;
		
		// 敵エフェクトの停止
		m_pEnemyManager->StopAllEnemyEffects();

		// 終了演出用のカメラの開始
		m_pCamera->StartResultCamera(m_pPlayer->GetPos(), m_pPlayer->GetRotationY());

		return;
	}
	// ゲームクリア判定
	if (m_GameOverState == GameOverState::NowPlay &&
		m_pWaveManager->IsGameClear() &&
		m_pPlayer->GetLife() > 0)
	{
		// ゲームクリア演出であることを記録
		m_isClearResult = true;
		// カメラ演出から開始
		m_GameOverState = GameOverState::CameraMove;
		// クリア演出後の待機時間
		m_ClearWaitTimer = 0.8f;
		// 敵エフェクトを停止
		m_pEnemyManager->StopAllEnemyEffects();
		// 終了演出用カメラの開始
		m_pCamera->StartResultCamera(m_pPlayer->GetPos(), m_pPlayer->GetRotationY());

		return;
	}

	// ゲーム終了判定
	if (m_pWaveManager->IsGameOver() ||
		m_GameOverState == GameOverState::FadeIn)
	{
		// フェード中もエフェクト更新
		m_effekseer.Update(GameTime::UnScaleDeltaTime());
		
		if (NextScene() == -1)
		{
			ResultData& result = ResultStorage::Get();

			// ゲームクリア判定
			result.isClear =
				m_pWaveManager->IsGameClear() &&
				m_pPlayer->GetLife() > 0;

			result.finished = true;

			SetNext(2);
		}
		return;
	}

	ResultStorage::Get().playTime += GameTime::UnScaleDeltaTime();
	//m_pGoal->Update();
	m_pGround->Update();

	//プレイヤーを先に動かす
	m_pPlayer->Update();

	m_pEnemyManager->UpdateEnemyManager();

	// 軌跡爆破の開始確認
	m_explosion.CheckStart(m_pPlayer);

	// 爆発の更新
	m_explosion.Update(m_pPlayer, m_combatSystem, &m_effekseer);

	//当たり判定,コンボなどの更新
	m_combatSystem->Update();
	// 実際のプレイヤー位置にエフェクトを追従
	m_pPlayer->UpdateDashEffectPosition();
	m_electricLights.Update(GameTime::UnScaleDeltaTime());
	m_pEnemyManager->DeadEnemy();
	
	//waveの更新
	m_pWaveManager->UpdateWaveManager();
	m_waveUI.Update(*m_pWaveManager);
	////動いた後のプレイヤーの位置をカメラの注視点に設定
	//m_pCamera->SetLook(m_pPlayer->GetPos());
	////新しい注視点を使ってカメラの位置を計算
	//m_pCamera->Update();
	m_pCamera->FollowPlayer(m_pPlayer->GetPos(),m_pPlayer->IsDashing());
	m_pCamera->Update();
	// カメラ遮蔽判定
	m_wallManager.UpdateOcclusion(m_pCamera->GetPos(),m_pPlayer->GetPos());

	if (GetAsyncKeyState(VK_F3) & 1)//F3で表示切替
	{
		
		m_debugInfo.ToggleVisible();
	}
	//デバッグ用数値の更新
	m_debugInfo.Update();
	m_uiManager.Update(*m_pPlayer, GameTime::UnScaleDeltaTime());

	m_effekseer.Update(GameTime::UnScaleDeltaTime());
}

void SceneGame::Draw()
{
	PROFILE_SCOPE("SceneGame:Draw");
#if 0
	Geometory::DrawBox();
	Geometory::DrawCylinder();
	
#endif

	Geometory::SetView(m_pCamera->GetViewMatrix());
	Geometory::SetProjection(m_pCamera->GetProjectionMatrix());

	// BloomのBeginSceneより前に実行
	m_sceneShadows.Render(
		[this](
			const DirectX::XMFLOAT4X4& lightView,
			const DirectX::XMFLOAT4X4& lightProjection)
		{
			if (m_pPlayer)
			{
				m_pPlayer->DrawShadow(
					lightView, lightProjection);
			}

			if (m_pEnemyManager && m_GameOverState == GameOverState::NowPlay)
			{
				m_pEnemyManager->DrawShadow(
					lightView, lightProjection);
			}
		}
	);


	m_bloom.BeginScene(GetDefaultDSV()->GetView());

	//m_pGround->Draw();
	ElectricLightGPU lights[ElectricLightManager::MaxShaderLights] = {};

	size_t count = m_electricLights.GetLights(
		lights,
		ElectricLightManager::MaxShaderLights
	);
	
	// 床に光源データを渡す
	m_floorRenderer.SetElectricLights(lights, count);
	m_floorRenderer.SetSceneLights(m_sceneLights);
	m_floorRenderer.Draw(m_pCamera->GetViewMatrix(), m_pCamera->GetProjectionMatrix(),m_pCamera->GetPos());
	SetDepthTest(DEPTH_ENABLE);
	m_wallManager.DrawOpaque();
	//m_pGoal->Draw();
	m_pPlayer->Draw();	
	m_wallManager.DrawOccluded();
	if (m_GameOverState == GameOverState::NowPlay) // 通常プレイ中のみ描画
	{
		m_pEnemyManager->DrawEnemyManager();
		m_combatSystem->Draw(m_pCamera, &m_bloom);
	}
	// Effekseer
	m_effekseer.Draw(m_pCamera);

	m_bloom.SetDesaturation(
		GameTime::GetReflectionDesaturation()
	);

	m_autoDashGauge.Draw(GetContext(), *m_pPlayer, *m_pCamera);
	m_bloom.EndScene(GetDefaultRTV()->GetView());

	
	m_waveUI.Draw();
	
	//デバッグ用数値の描画
	m_debugInfo.Draw();

	m_uiManager.Draw(GetContext());
	
	//カウントダウン用数字の描画
	if (m_startCountdownState == StartCountdownState::Countdown)
	{
		m_countdownText.Draw();
	}
}