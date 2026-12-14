#include "SceneTitle.h"
#include "Input.h"
#include "DirectX.h"
#include <DirectXMath.h>
#include "Sprite.h"
#include "Defines.h"
#include "SoundManager.h"
#include <Xinput.h>
#include <Windows.h>

#pragma comment(lib, "Xinput.lib")

// Xboxコントローラー
// Xboxコントローラー
// コントローラーの入力情報を格納する構造体
static XINPUT_STATE state{};
static WORD previousButtons = 0;
static void RequestGameExit()
{
    IDXGISwapChain* swapChain = GetSwapChain();
    if (!swapChain) return;

    DXGI_SWAP_CHAIN_DESC desc = {};
    if (SUCCEEDED(swapChain->GetDesc(&desc)) && desc.OutputWindow)
        PostMessage(desc.OutputWindow, WM_CLOSE, 0, 0);
}


SceneTitle::SceneTitle()
	:m_pLogo(nullptr)//タイトル画面に表示する画像
    ,m_IsKeyPut(false)
{
    g_sound.PlayBgm(BgmCue::Title);

	m_pLogo = new Texture();
	if (FAILED(m_pLogo->Create("Assets/Texture/Title.png")))
	{
		MessageBox(NULL, "Title", "Load Error", MB_OK);
	}
}

SceneTitle::~SceneTitle()
{
	if (m_pLogo) {
		delete m_pLogo;
		m_pLogo = nullptr;
	}
}

//更新処理
void SceneTitle::Update()
{
     // 入力状態を初期化
    if (XInputGetState(0, &state) == ERROR_SUCCESS)
    {
        // キー入力でシーンを切り替え 
        if (state.Gamepad.wButtons & XINPUT_GAMEPAD_A && m_IsKeyPut == false) {
            g_sound.PlaySe(SeCue::Button);
            SetNext(1); // １はゲームシーンを想定 
            m_IsKeyPut = true; //押された
        }
        else if (state.Gamepad.wButtons & XINPUT_GAMEPAD_X && m_IsKeyPut == false)
        {
            m_IsKeyPut = true;
            RequestGameExit();
            return;
        }
        else if (m_IsKeyPut == true) {
            //処理は何もしない 
            return; 
        }
    }

    // キー入力でシーンを切り替え 
    if (IsKeyTrigger(VK_ESCAPE) && m_IsKeyPut == false)
    {
        m_IsKeyPut = true;
        RequestGameExit();
        return;
    }
    if (IsKeyTrigger(VK_RETURN) && m_IsKeyPut == false) {
        g_sound.PlaySe(SeCue::Button);
        SetNext(1); // １はゲームシーンを想定 
        m_IsKeyPut = true; //押された
    }
    else if (m_IsKeyPut == true) {
        //処理は何もしない
        return;
    }

    
}

void SceneTitle::Draw()
{
    // ワールド行列
    DirectX::XMMATRIX matWorld = DirectX::XMMatrixIdentity();

    // ビュー行列
    DirectX::XMMATRIX matView = DirectX::XMMatrixIdentity();

    // プロジェクション行列
    DirectX::XMMATRIX matProjection =
        DirectX::XMMatrixOrthographicLH(
            static_cast<float>(SCREEN_WIDTH),
            static_cast<float>(SCREEN_HEIGHT),
            0.0f, 1.0f
        );

    // XMMATRIX → XMFLOAT4X4
    DirectX::XMFLOAT4X4 world;
    DirectX::XMFLOAT4X4 view;
    DirectX::XMFLOAT4X4 projection;

    DirectX::XMStoreFloat4x4(&world, matWorld);
    DirectX::XMStoreFloat4x4(&view, matView);
    DirectX::XMStoreFloat4x4(&projection, matProjection);

    // ロゴの表示設定
    Sprite::SetWorld(world);
    Sprite::SetView(view);
    Sprite::SetProjection(projection);
    Sprite::SetSize({SCREEN_WIDTH,SCREEN_HEIGHT});
    Sprite::SetTexture(m_pLogo);
    Sprite::Draw();
}