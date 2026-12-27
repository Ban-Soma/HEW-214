#include "SceneGame.h"
#include "ResultData.h"
#include "Defines.h"
#include "Geometory.h"
#include "ShaderList.h"
#include "ChargeVisualProfile.h"
#include "CameraDebug.h"
#include "EnemyManager.h"
#include "CombatSystem.h"
#include "time.h"
#include "DirectXMath.h"
#include "CollisionManager.h"
#include "GameTime.h"
#include "Profiler.h"
#include "SoundManager.h"
#include <wrl/client.h>
#include <algorithm>

namespace
{
    // Change to false to compare with Integrated V3 + HUD Revision.
    constexpr bool CINEMATIC_LIGHTING = true;
    constexpr bool SHARED_MODEL_LIGHTING = true;
    constexpr bool PLAYER_CHARGE_LIGHT = true;
    constexpr bool LINEAR_HDR = true;
    constexpr float HDR_EXPOSURE = 0.60f;
    constexpr float HDR_BLOOM_THRESHOLD = 1.10f;
    constexpr float HDR_BLOOM_STRENGTH = 0.38f;
    // Stage-only material/ambient controls. Character and postprocess stay unchanged.
    constexpr float FLOOR_AMBIENT = 0.95f;
    constexpr float FLOOR_DIRECT = 0.22f;
    constexpr float FLOOR_IBL_DIFFUSE = 0.40f;
    constexpr float FLOOR_IBL_SPECULAR = 0.35f;
    constexpr float WALL_ALBEDO_TINT = 0.50f;
    constexpr float WALL_AMBIENT = 0.40f;
    constexpr float WALL_CONTACT_WIDTH = 2.5f;
    // Shadow quality controls. Keep the original shadow map resolution by default.
    constexpr unsigned SHADOW_MAP_RESOLUTION = 1024;
    constexpr bool ACTOR_CONTACT_SHADOWS = true;
    constexpr float CONTACT_SHADOW_OPACITY = 0.58f;
    constexpr float CONTACT_SHADOW_SIZE = 1.05f;
    constexpr float CONTACT_SHADOW_Y = 0.115f; // floor is 0.10
    constexpr bool PLAYER_ACCENT_LIGHT = true;
    constexpr float PLAYER_FILL = 0.22f;
    constexpr float PLAYER_RIM = 0.30f;
    constexpr float PLAYER_RIM_COMBO = 0.15f;
    constexpr bool COLOR_GRADING = true;
    constexpr float COLOR_GRADE_STRENGTH = 0.65f;
    constexpr float COLOR_GRADE_VIGNETTE = 0.12f;
}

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
	,m_DeadAnimeTimer(2.0f)
{
	// 乱数の初期化
	ResultStorage::Reset();

	srand((unsigned int)time(NULL));

	// Use the existing, game-specific angular font for HUD/countdown only.
    if (!m_fontsystem.Initialize(GetDevice(), GetContext(), "Assets/Fonts/DejaVuSansCondensed-Bold.ttf",128))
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

	
    m_floorRenderer.SetReflection(0.0f, 0.0f);
    m_floorRenderer.SetMaterial(1.10f, 0.68f);
    // Walls are centered at +/-40 with thickness 1: inside face is +/-39.5.
    m_floorRenderer.SetWallContact(39.5f, WALL_CONTACT_WIDTH);
    m_sceneLights.Clear();
    if (CINEMATIC_LIGHTING)
    {
        // Start with one cold rear/side key light. Same shadow pass count.
        // Camera initially looks from -Z, so positive Z is the rear.
        m_floorRenderer.SetIBLStrength(FLOOR_IBL_DIFFUSE, FLOOR_IBL_SPECULAR);
        m_floorRenderer.SetBaseLighting(FLOOR_DIRECT, FLOOR_AMBIENT);
        m_sceneLights.AddSpotLight(
            {-8.0f, 13.0f, 12.0f},
            { 8.0f,-13.0f,-12.0f},
            120.0f,
            380.0f,
            35.0f,
            65.0f,
            {0.68f,0.83f,1.0f}
        );
        // Model shaders currently use a separate directional light.
        // Align its direction approximately with the same rear key light.
        ShaderList::SetLight({0.78f,0.94f,1.18f,1.0f},{8.0f,-13.0f,-12.0f});
    }
    else
    {
        m_floorRenderer.SetIBLStrength(1.0f, 0.0f);
        m_floorRenderer.SetBaseLighting(1.0f, 1.0f);
        m_sceneLights.AddSpotLight(
            {0.0f,8.0f,0.0f},{0.0f,-1.0f,0.0f},
            120.0f,100.0f,18.0f,80.0f,{1.0f,0.96f,0.88f});
        ShaderList::SetLight({1.0f,1.0f,1.0f,1.0f},{-1.0f,-1.0f,1.0f});
    }
	if (!m_sceneShadows.Init(SHADOW_MAP_RESOLUTION))
	{
		DebugBreak();
	}

	if (!m_sceneShadows.SyncFromLights(m_sceneLights))
	{
		DebugBreak();
	}

	m_floorRenderer.SetSceneShadows(&m_sceneShadows);

	m_wallManager.Init("Assets/Texture/Shadow1.png");
    m_bloom.SetLinearHDR(LINEAR_HDR);
    m_bloom.SetThreshold(LINEAR_HDR ? HDR_BLOOM_THRESHOLD : BLOOM_THRESHOLD);
    m_bloom.SetStrength(LINEAR_HDR ? HDR_BLOOM_STRENGTH : BLOOM_STRENGTH);
    m_bloom.SetExposure(LINEAR_HDR ? HDR_EXPOSURE : BLOOM_EXPOSURE);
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
	m_pCamera->FollowPlayer(m_pPlayer->GetPos(), false);
	m_pCamera->Update();
	m_pPlayer->SetWallManager(&m_wallManager);
	m_pPlayer->Update();

	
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
	m_effekseer.SetEnemyDeathLimits(12, 4);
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
	if (!m_effekseer.LoadDashEffect(u"Assets/Effekseer/lightning.efk"))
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
    m_pPlayer->SyncEnergyVisual();
	g_sound.PlayBgm(BgmCue::Game);
}

SceneGame::~SceneGame()
{
    ShaderList::SetSceneModelLighting({0.0f,0.0f,0.0f},nullptr,nullptr,0,false);
    Geometory::SetWallLighting(m_sceneLights, nullptr, 0, false, 1.0f, 1.0f);
    ShaderList::SetLight({1.0f,1.0f,1.0f,1.0f},{-1.0f,-1.0f,1.0f});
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
    if (m_combatSystem) m_combatSystem->BeginFrameVisuals();

	if (GetAsyncKeyState(VK_F6) & 1)
		m_bloom.SetFXAAEnabled(!m_bloom.IsFXAAEnabled());

#ifdef _DEBUG
	if (GetAsyncKeyState(VK_F4) & 1)
		m_effekseer.SetDebugOutputEnabled(
			!m_effekseer.IsDebugOutputEnabled());
#endif

	//スタートカウントダウンステートがフェード待機状態の処理
	if (m_startCountdownState == StartCountdownState::WaitFadeIn)
	{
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
		m_countdownNum -= GameTime::UnScaleDeltaTime();//一秒ずつカウントダウン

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

	if (m_GameOverState == GameOverState::DeadAnime)
	{
		m_DeadAnimeTimer -= GameTime::UnScaleDeltaTime();//一秒ずつカウントダウン
		m_pPlayer->Update();//プレイヤーのアニメーションのため更新する
        m_uiManager.Update(*m_pPlayer,GameTime::UnScaleDeltaTime());
		m_pCamera->UpdateResultCamera(GameTime::UnScaleDeltaTime()); // 演出用カメラ更新
		m_wallManager.UpdateOcclusion(m_pCamera->GetPos(), m_pPlayer->GetPos());
		m_effekseer.Update(GameTime::UnScaleDeltaTime());
		//アニメーションタイマーが０ならステートを切り替える
		if (m_DeadAnimeTimer <= 0.0f)
		{
			m_DeadAnimeTimer = 0.0f;
			m_GameOverState = GameOverState::FadeIn;
		}
		return;
	}

	// ゲーム終了判定
	if (m_pWaveManager->IsGameOver() ||
		m_pWaveManager->IsGameClear() ||
		m_GameOverState == GameOverState::FadeIn)
	{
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

	// プレイヤー死亡判定
	if (m_pPlayer->GetLife() <= 0)
	{
		m_GameOverState = GameOverState::DeadAnime;
        m_explosion.Cancel(&m_effekseer);
        m_pPlayer->SetBurningTrail({},0,m_pPlayer->GetPos());
		// 敵のエフェクトを停止
		m_pEnemyManager->StopAllEnemyEffects();
		// 終了演出用カメラの開始
		m_pCamera->StartResultCamera(m_pPlayer->GetPos(), m_pPlayer->GetRotationY());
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
	m_pPlayer->SyncEnergyVisual();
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


    const bool hdrSceneReady = m_bloom.BeginScene(GetDefaultDSV()->GetView());

	//m_pGround->Draw();
    // One reserved, body-following charge light. No new shadow map or
    // temporary light/emitter allocation; stops immediately during overheat.
    ElectricLightGPU lights[ElectricLightManager::MaxShaderLights] = {};
    std::size_t count=0;
    if(PLAYER_CHARGE_LIGHT && m_pPlayer && m_pPlayer->GetLife()>0 &&
        !m_pPlayer->IsOverHeated())
    {
        const int combo=m_pPlayer->GetCombo()?m_pPlayer->GetCombo()->GetCombo():0;
        const auto charge=ChargeVisual::GetProfile(combo,false,
            m_pPlayer->IsDashing(),m_pPlayer->IsFever(),false);
        const auto pos=m_pPlayer->GetPos();
        lights[0].positionRadius={pos.x,pos.y+1.55f,pos.z,charge.lightRadius};
        lights[0].colorIntensity={0.24f,0.65f,1.0f,charge.lightPower};
        count=1;
    }
    // Fill the remaining slots with the strongest existing impact flashes.
    count+=m_electricLights.GetLights(lights+count,
        ElectricLightManager::MaxShaderLights-count);
    // Models share the same key and first four electric light slots.
    ShaderList::SetSceneModelLighting(m_pCamera->GetPos(),&m_sceneLights,
        lights,count,SHARED_MODEL_LIGHTING,LINEAR_HDR && hdrSceneReady);
	m_floorRenderer.SetElectricLights(lights, count);
	m_floorRenderer.SetSceneLights(m_sceneLights);
    m_floorRenderer.Draw(m_pCamera->GetViewMatrix(), m_pCamera->GetProjectionMatrix(),m_pCamera->GetPos());
    if (ACTOR_CONTACT_SHADOWS)
    {
        PROFILE_SCOPE("ContactShadows");
        if (m_pPlayer && m_pPlayer->GetLife() > 0)
        {
            auto p = m_pPlayer->GetPos();
            p.y = CONTACT_SHADOW_Y;
            Geometory::AddContactShadow(p, 0.65f * CONTACT_SHADOW_SIZE,
                0.85f * CONTACT_SHADOW_SIZE, m_pPlayer->GetRotationY(), CONTACT_SHADOW_OPACITY);
        }
        if (m_pEnemyManager && m_GameOverState == GameOverState::NowPlay)
        {
            auto enemies = m_pEnemyManager->GetEnemies();
            const auto eye = m_pCamera->GetPos();
            for (int i = 0; i < MAX_ENEMY; ++i)
            {
                Enemy* enemy = enemies[i];
                if (!enemy || !enemy->IsActive() || !enemy->IsAlive()) continue;
                auto p = enemy->GetPos();
                const float dx = p.x - eye.x, dz = p.z - eye.z;
                if (dx*dx + dz*dz > 50.0f*50.0f) continue;
                p.y = CONTACT_SHADOW_Y;
                const float r = enemy->GetColision() * CONTACT_SHADOW_SIZE;
                Geometory::AddContactShadow(p, r, r*1.10f,
                    enemy->GetRotation().y, CONTACT_SHADOW_OPACITY);
            }
        }
        Geometory::DrawContactShadows(m_pCamera->GetViewMatrix(), m_pCamera->GetProjectionMatrix());
    }
	SetDepthTest(DEPTH_ENABLE);
    Geometory::SetWallLighting(m_sceneLights, lights, count, LINEAR_HDR && hdrSceneReady,
        WALL_ALBEDO_TINT, WALL_AMBIENT);
    m_wallManager.DrawOpaque();
	//m_pGoal->Draw();
	SetSamplerState(SAMPLER_ANISOTROPIC);
    // Only Player::Draw uses the additional PBR accent; enemies retain their lighting.
    const int visualCombo = m_pPlayer->GetCombo() ? m_pPlayer->GetCombo()->GetCombo() : 0;
    const float comboEnergy = (std::max)(0.0f,(std::min)(1.0f,visualCombo/20.0f));
    const bool charged = m_pPlayer->GetLife() > 0 && !m_pPlayer->IsOverHeated();
    const float chargeEnergy = charged ? (m_pPlayer->IsFever() ? 1.0f : comboEnergy) : 0.0f;
    if (PLAYER_ACCENT_LIGHT && m_pPlayer->GetLife() > 0)
        ShaderList::SetPlayerAccent(PLAYER_FILL,
            charged ? PLAYER_RIM + PLAYER_RIM_COMBO*chargeEnergy : 0.0f);
    else ShaderList::SetPlayerAccent(0.0f,0.0f);
    m_pPlayer->Draw();
    ShaderList::SetPlayerAccent(0.0f,0.0f);
	m_wallManager.DrawOccluded();
	if (m_GameOverState == GameOverState::NowPlay) // 通常プレイ中のみ描画
	{
		SetSamplerState(SAMPLER_ANISOTROPIC);
		m_pEnemyManager->DrawEnemyManager();
	}
    SetSamplerState(SAMPLER_LINEAR);
    m_explosion.Draw();
    Geometory::DrawEffectTriangles(m_pCamera->GetViewMatrix(), m_pCamera->GetProjectionMatrix());
	m_combatSystem->Draw(m_pCamera,&m_bloom);
	// Effekseer
	m_effekseer.Draw(m_pCamera);

	m_bloom.SetDesaturation(
		GameTime::GetReflectionDesaturation()
	);

	m_autoDashGauge.Draw(GetContext(), *m_pPlayer, *m_pCamera);
    m_bloom.SetColorGrade(COLOR_GRADING ? COLOR_GRADE_STRENGTH : 0.0f,
        chargeEnergy, COLOR_GRADING ? COLOR_GRADE_VIGNETTE : 0.0f);
    m_bloom.EndScene(GetDefaultRTV()->GetView());
    // Restore legacy model output before drawing any display-space HUD.
    ShaderList::SetSceneModelLighting({0.0f,0.0f,0.0f},nullptr,nullptr,0,false);

	auto* ctx = GetContext();
	Microsoft::WRL::ComPtr<ID3D11BlendState> oldBlend;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> oldDepth;
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> oldRaster;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> oldSampler;
	FLOAT oldBlendFactor[4] = {};
	UINT oldSampleMask = 0, oldStencilRef = 0;
	ctx->OMGetBlendState(oldBlend.GetAddressOf(), oldBlendFactor, &oldSampleMask);
	ctx->OMGetDepthStencilState(oldDepth.GetAddressOf(), &oldStencilRef);
	ctx->RSGetState(oldRaster.GetAddressOf());
	ctx->PSGetSamplers(0, 1, oldSampler.GetAddressOf());

	SetDepthTest(DEPTH_DISABLE);
	SetBlendMode(BLEND_ALPHA);
	SetCullingMode(D3D11_CULL_NONE);
	SetSamplerState(SAMPLER_LINEAR);


	{
		PROFILE_SCOPE("HUD.Wave");
		m_waveUI.Draw();
	}
	
	//デバッグ用数値の描画
	m_debugInfo.Draw();

	m_uiManager.Draw(GetContext());
	
	//カウントダウン用数字の描画
	if (m_startCountdownState == StartCountdownState::Countdown)
	{
		m_countdownText.Draw();
	}
	ctx->OMSetBlendState(oldBlend.Get(), oldBlendFactor, oldSampleMask);
	ctx->OMSetDepthStencilState(oldDepth.Get(), oldStencilRef);
	ctx->RSSetState(oldRaster.Get());
	ID3D11SamplerState* sampler = oldSampler.Get();
	ctx->PSSetSamplers(0, 1, &sampler);
}