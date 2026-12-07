#include "SceneResult.h"
#include "Input.h"
#include <DirectXMath.h>
#include "Sprite.h"
#include "Defines.h"
#include "SoundManager.h"
#include <Xinput.h>
#include <Windows.h>

#pragma comment(lib, "Xinput.lib")

// Xboxコントローラー
// コントローラーの入力情報を格納する構造体
static XINPUT_STATE state{};

SceneResult::SceneResult()
    :m_pLogo(nullptr)//リザルト画面に表示する画像
{
   // g_sound.PlayBgm(BgmCue::Title);

    m_pLogo = new Texture();
    if (FAILED(m_pLogo->Create("Assets/Texture/GameOverScene.png")))
    {
        MessageBox(NULL, "GameOver", "Load Error", MB_OK);
    }
}

SceneResult::~SceneResult()
{
    if (m_pLogo) {
        delete m_pLogo;
        m_pLogo = nullptr;
    }
}

//更新処理
void SceneResult::Update()
{
    // 入力状態を初期化
    if (XInputGetState(0, &state) == ERROR_SUCCESS)
    {
        // キー入力でシーンを切り替え 
        if (state.Gamepad.wButtons & XINPUT_GAMEPAD_A) {
            g_sound.PlaySe(SeCue::Button);
            SetNext(0); // 0はタイトルシーンを想定 
        }
    }

    // キー入力でシーンを切り替え 
    if (IsKeyTrigger(VK_RETURN)) {
        g_sound.PlaySe(SeCue::Button);
        SetNext(0); // １はゲームシーンを想定 
    }

}

void SceneResult::Draw()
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
    Sprite::SetSize({ SCREEN_WIDTH,SCREEN_HEIGHT });
    Sprite::SetTexture(m_pLogo);
    Sprite::Draw();
}