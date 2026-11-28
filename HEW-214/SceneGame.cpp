#include "SceneGame.h"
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


SceneGame::SceneGame()
	:m_pGround(nullptr)
	, m_pGoal(nullptr)
	, m_pCamera(nullptr)
	, m_pModel(nullptr)
	, m_pPlayer(nullptr)
	, m_pEnemyManager(nullptr)
	, m_combatSystem(nullptr)
{
	// 乱数の初期化
	srand((unsigned int)time(NULL));
	if (!m_bloom.Initialize(GetDefaultRTV()->GetWidth(), GetDefaultRTV()->GetHeight()))
	{
		DebugBreak();
	}

	
	m_pGround = new Ground();
	m_pGround->SetPos(0.0f, 0.0f, 0.0f);
	m_pGround->SetScale(3.0f, 0.2f, 3.0f);
	if (!m_floorRenderer.Init(100.0f, 100.0f, 0.1f))
	{
		DebugBreak();
	}
	// 環境反射用キューブマップを生成
	if (!m_roomProbe.Init(128)) {
		DebugBreak();
	};

	// 反射プローブを床に登録
	m_floorRenderer.SetReflectionProbe(&m_roomProbe);

	// 反射を計算する部屋の範囲
	m_floorRenderer.SetProbeBox(
		{ 0.0f, 3.0f, 0.0f },
		{ 25.0f, 6.0f, 25.0f }
	);

	// IBLの強さ
	m_floorRenderer.SetIBLStrength(
		1.0f, // 環境光
		0.00f  // 鏡面反射
	);

	// 古い疑似反射は使用しない
	m_floorRenderer.SetReflection(0.0f, 0.0f);
	m_floorRenderer.SetMaterial(1.0f, 1.0f);
	
	m_sceneLights.Clear();
	//for (int y = 0;y < 1;++y)
	//{
	//	for (int x = 0;x < 1;++x)
	//	{
	//		m_sceneLights.AddSpotLight(
	//			{ -10.0f+x*10.0f, 5.0f, -10.0f + y * 10.0f },   // 光源のワールド座標
	//			{ 0.0f, -1.0f, 0.0f },  // 照射方向（真下）
	//			15.0f,                 // 光の届く半径
	//			80.0f,                 // 光の強さ
	//			18.0f,                 // 内側の角度
	//			60.0f,                 // 外側の角度
	//			{ 1.0f, 0.96f, 0.88f } // 光の色
	//		);
	//	}
	//}
			m_sceneLights.AddSpotLight(
				{ 0.0f, 5.0f, 0.0f },   // 光源のワールド座標
				{ 0.0f, -1.0f, 0.0f },  // 照射方向（真下）
				15.0f,                 // 光の届く半径
				80.0f,                 // 光の強さ
				18.0f,                 // 内側の角度
				60.0f,                 // 外側の角度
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

	m_bloom.SetThreshold(1.3f);

	m_bloom.SetStrength(0.65f);
	m_bloom.SetExposure(1.00f);
	m_bloom.SetToneMapping(true);

	m_floorRenderer.SetTileSize(1.5f);
	m_pGoal = new Goal();
	m_pGoal->SetPos(0.0f, 1.0f, 0.0f);
	m_pGoal->SetScale(0.2f,0.2f,0.2f);

	m_pCamera = new CameraDebug();

	m_pPlayer = new Player();
	m_pPlayer->LoadFbx("Assets/Model/hero 2.fbx");
	m_pPlayer->SetPos(0.0f, 0.2f, 0.0f);
	m_pPlayer->SetScale(0.2f, 0.2f, 0.2f);
	m_pPlayer->SetCamera(m_pCamera);

	m_pEnemyManager = new EnemyManager();
	m_pEnemyManager->SetEnemyCamera(m_pCamera);
	m_pEnemyManager->InitEnemyManager(m_pPlayer);

	m_combatSystem = new CombatSystem;
	m_combatSystem->SetElectricLightManager(&m_electricLights);
	ID3D11Device* device = GetDevice();
	ID3D11DeviceContext* context = GetContext();

	m_debugInfo.Initialize(device, context, "Assets/Fonts/APJapanesefont.ttf");
	m_debugInfo.RegisterPlayer(m_pPlayer);
	m_debugInfo.RegisterEnemyManager(m_pEnemyManager);
	m_debugInfo.RegisterEnergy(m_pPlayer->GetEnergy());
}

SceneGame::~SceneGame()
{
	SAFE_DELETE(m_pEnemyManager);
	SAFE_DELETE(m_pPlayer);
	SAFE_DELETE(m_pModel);
	SAFE_DELETE(m_pCamera);
	SAFE_DELETE(m_pGoal);
	SAFE_DELETE(m_pGround);
	m_debugInfo.Finalize();
	m_floorRenderer.SetReflectionProbe(nullptr);
	m_roomProbe.Uninit();
	m_floorRenderer.Uninit();

}

void SceneGame::Update()
{	
	PROFILE_SCOPE("SceGame.Update");
	m_pGoal->Update();
	m_pGround->Update();

	//プレイヤーを先に動かす
	m_pPlayer->Update();



	m_pEnemyManager->UpdateEnemyManager();
	//当たり判定,コンボなどの更新
	m_combatSystem->Update(*m_pPlayer, *m_pEnemyManager);
	m_electricLights.Update(GameTime::UnScaleDeltaTime());
	m_pEnemyManager->DeadEnemy();
	
	
	//動いた後のプレイヤーの位置をカメラの注視点に設定
	m_pCamera->SetLook(m_pPlayer->GetPos());
	//新しい注視点を使ってカメラの位置を計算
	m_pCamera->Update();

	if (GetAsyncKeyState(VK_F3) & 1)//F3で表示切替
	{
		m_debugInfo.ToggleVisible();
	}
	//デバッグ用数値の更新
	m_debugInfo.Update();
	
}

void SceneGame::Draw()
{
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

			if (m_pEnemyManager)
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
	m_pGoal->Draw();
	m_pPlayer->Draw();	
	m_pEnemyManager->DrawEnemyManager();
	m_combatSystem->Draw(m_pCamera,&m_bloom);
	m_bloom.EndScene(GetDefaultRTV()->GetView());

	
	
	//デバッグ用数値の描画
	m_debugInfo.Draw();

	
	
}