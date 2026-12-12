#include "Main.h"
#include <memory>
#include "DirectX.h"
#include "Geometory.h"
#include "Sprite.h"
#include "Input.h"
#include "SceneGame.h"
#include "Defines.h"
#include "ShaderList.h"
#include "GameTime.h"
#include "Fade.h"
#include "FadeBlack.h"
#include "SceneTitle.h"
#include "SceneResult.h"
// test

//CRI関連のインクルード
#include <cri_le_xpt.h>
#include <cri_le_atom_ex.h>
#include <cri_le_atom_wasapi.h>

#include "SoundManager.h"

//--- グローバル変数
Scene* g_pScene;
Fade* g_pFade;//フェード

HRESULT Init(HWND hWnd, UINT width, UINT height)
{
	HRESULT hr;
	// DirectX初期化
	hr = InitDirectX(hWnd, width, height, false);
	if (FAILED(hr)) { return hr; }

	//CRIの初期化
	hr = g_sound.Initialize();
	if (FAILED(hr)) { return hr; }

	// 他機能初期化
	Geometory::Init();
	Sprite::Init();
	InitInput();
	ShaderList::Init();
	//時間計測の初期化
	GameTime::Init();

	//フェード作成
	g_pFade = new FadeBlack();
	g_pFade->SetFade(1.0f, true);

	//シーン作成
	g_pScene = new SceneTitle();
	g_pScene->SetFade(g_pFade);//シーンに使用するフェードを設定

	return hr;
}

void Uninit()
{

	ReportD3D11Objects("[Before cleanup]");

	if (g_pFade)
	{
		delete g_pFade;
		g_pFade = nullptr;
	}

	if (g_pScene)
	{
		delete g_pScene;
		g_pScene = nullptr;
	}

	ReportD3D11Objects("[After Scene]");

	g_sound.Finalize();
	ShaderList::Uninit();

	ReportD3D11Objects("[After ShaderList]");

	UninitInput();
	ReportD3D11Objects("[After Input]");

	Sprite::Uninit();
	ReportD3D11Objects("[After Sprite]");

	Geometory::Uninit();
	ReportD3D11Objects("[After Geometory]");

	UninitDirectX();
}

void Update()
{
	GameTime::Update();
	UpdateInput();
	g_pScene->RootUpdate();
	// シーン切り替えが発生していなければ以降の処理は行わない 
	if (!g_pScene->ChangeScene()) return;

	// 次のシーンの情報を取得 
	int scene = g_pScene->NextScene();
	// 現在のシーンを削除 
	delete g_pScene;
	// シーンの切り替え 
	switch (scene) {
	case 0: g_pScene = new SceneTitle(); break; // TITLE 
	case 1: g_pScene = new SceneGame(); break; // GAME 
	case 2: g_pScene = new SceneResult(); break;//RESULT
	}
	// 次シーンに向けて初期設定 
	g_pFade->Start(true);
	// フェード開始 
	g_pScene->SetFade(g_pFade); // フェードクラスをシーンに設定
}

void Draw()
{
	BeginDrawDirectX();

	// 軸線の表示
#ifdef _DEBUG
	// グリッド
	DirectX::XMFLOAT4 lineColor(0.5f, 0.5f, 0.5f, 1.0f);
	float size = DEBUG_GRID_NUM * DEBUG_GRID_MARGIN;
	for (int i = 1; i <= DEBUG_GRID_NUM; ++i)
	{
		float grid = i * DEBUG_GRID_MARGIN;
		DirectX::XMFLOAT3 pos[2] = {
			DirectX::XMFLOAT3(grid, 0.0f, size),
			DirectX::XMFLOAT3(grid, 0.0f,-size),
		};
		Geometory::AddLine(pos[0], pos[1], lineColor);
		pos[0].x = pos[1].x = -grid;
		Geometory::AddLine(pos[0], pos[1], lineColor);
		pos[0].x = size;
		pos[1].x = -size;
		pos[0].z = pos[1].z = grid;
		Geometory::AddLine(pos[0], pos[1], lineColor);
		pos[0].z = pos[1].z = -grid;
		Geometory::AddLine(pos[0], pos[1], lineColor);
	}
	// 軸
	Geometory::AddLine(DirectX::XMFLOAT3(0,0,0), DirectX::XMFLOAT3(size,0,0), DirectX::XMFLOAT4(1,0,0,1));
	Geometory::AddLine(DirectX::XMFLOAT3(0,0,0), DirectX::XMFLOAT3(0,size,0), DirectX::XMFLOAT4(0,1,0,1));
	Geometory::AddLine(DirectX::XMFLOAT3(0,0,0), DirectX::XMFLOAT3(0,0,size), DirectX::XMFLOAT4(0,0,1,1));
	Geometory::AddLine(DirectX::XMFLOAT3(0,0,0), DirectX::XMFLOAT3(-size,0,0),  DirectX::XMFLOAT4(0,0,0,1));
	Geometory::AddLine(DirectX::XMFLOAT3(0,0,0), DirectX::XMFLOAT3(0,0,-size),  DirectX::XMFLOAT4(0,0,0,1));

	Geometory::DrawLines();

	// カメラの値
	static bool camAutoSwitch = false;
	static bool camUpDownSwitch = true;
	static float camAutoRotate = DirectX::XMConvertToRadians(-40.0f);
	if (IsKeyTrigger(VK_RETURN)) {
		camAutoSwitch ^= true;
	}
	if (IsKeyTrigger(VK_SPACE)) {
		camUpDownSwitch ^= true;
	}

	DirectX::XMVECTOR camPos;
	if (camAutoSwitch) {
		camAutoRotate -= 0.01f;
	}
	camPos = DirectX::XMVectorSet(
		-sinf(camAutoRotate) * 5.0f,
		3.5f * (camUpDownSwitch ? 1.0f : -1.0f),
		-cosf(camAutoRotate) * 5.0f,
		0.0f);

	// ジオメトリ用カメラ初期化
	DirectX::XMFLOAT4X4 mat[2];
	DirectX::XMStoreFloat4x4(&mat[0], DirectX::XMMatrixTranspose(
		DirectX::XMMatrixLookAtLH(
			camPos,
			DirectX::XMVectorSet(0.0f, 0.0f, 0.0f, 0.0f),
			DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f)
		)));
	DirectX::XMStoreFloat4x4(&mat[1], DirectX::XMMatrixTranspose(
		DirectX::XMMatrixPerspectiveFovLH(
			DirectX::XMConvertToRadians(60.0f), (float)SCREEN_WIDTH / SCREEN_HEIGHT, 0.1f, 1000.0f)
	));
	Geometory::SetView(mat[0]);
	Geometory::SetProjection(mat[1]);
#endif

	g_pScene->RootDraw();
	EndDrawDirectX();
}

// EOF