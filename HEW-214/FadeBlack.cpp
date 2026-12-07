#include "FadeBlack.h"
#include <DirectXMath.h>
#include "Defines.h"
#include "Sprite.h"

void FadeBlack::DrawFadeIn(float alpha)
{
	DrawFade(alpha);
}

void FadeBlack::DrawFadeOut(float alpha)
{
	DrawFade(alpha);
}

void FadeBlack::DrawFade(float alpha)
{
    // 2Dの表示設定
    DirectX::XMMATRIX matWorld =
        DirectX::XMMatrixIdentity();

    DirectX::XMMATRIX matView =
        DirectX::XMMatrixIdentity();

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


    // フェードの表示設定
    Sprite::SetWorld(world);
    Sprite::SetView(view);
    Sprite::SetProjection(projection);
    Sprite::SetSize({ SCREEN_WIDTH, SCREEN_HEIGHT });
    Sprite::SetTexture(nullptr);
    Sprite::SetColor({ 0.0f, 0.0f, 0.0f, alpha });
    Sprite::Draw();
    Sprite::SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });
}
