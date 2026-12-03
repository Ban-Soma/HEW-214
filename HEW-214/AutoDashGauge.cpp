#include "AutoDashGauge.h"
#include "Player.h"
#include "Camera.h"
#include <algorithm>

bool AutoDashGauge::Initialize(ID3D11Device* device)
{
	return m_rect.Initialize(device);
}
void AutoDashGauge::Draw(
	ID3D11DeviceContext* context,
	Player& player,
	Camera& camera
)
{
    if (!context)return;
    // ダッシュ中は非表示
    if (player.IsDashing())return;

    D3D11_VIEWPORT viewport = {};
    UINT count = 1;

    context->RSGetViewports(&count, &viewport);
    if (count == 0 ||viewport.Width <= 0.0f ||viewport.Height <= 0.0f)return;

    using namespace DirectX;
    // プレイヤーの足元の3D座標
    const XMFLOAT3 playerPos = player.GetPos();
    const XMFLOAT3 playerScale = player.GetScale();

    XMVECTOR footPos = XMVectorSet(playerPos.x,playerPos.y - playerScale.y * 0.5f,playerPos.z,1.0f);
	// 一度変数に保存する
	const XMFLOAT4X4 viewMatrix = camera.GetViewMatrix(false);
	const XMFLOAT4X4 projectionMatrix = camera.GetProjectionMatrix(false);

	// 保存した変数のアドレスを渡す
	const XMMATRIX view = XMLoadFloat4x4(&viewMatrix);
	const XMMATRIX projection = XMLoadFloat4x4(&projectionMatrix);

	XMVECTOR clipPos = XMVector4Transform(footPos, view*projection);
	const XMVECTOR viewPos =
		XMVector3TransformCoord(footPos, view);

	const float viewZ = XMVectorGetZ(viewPos);

	char buffer[128];
	sprintf_s(
		buffer,
		"View Z = %.4f / Clip W = %.4f\n",
		viewZ,
		XMVectorGetW(clipPos)
	);
	OutputDebugStringA(buffer);
	if (XMVectorGetW(clipPos) <= 0.0f)return;	
	XMVECTOR screen = XMVector3Project(footPos, viewport.TopLeftX, viewport.TopLeftY, viewport.Width, viewport.Height, viewport.MinDepth, viewport.MaxDepth, projection, view, XMMatrixIdentity());

	const float x = XMVectorGetX(screen);
	const float y = XMVectorGetY(screen);

	if (x<viewport.TopLeftX || x>viewport.TopLeftX + viewport.Width||y<viewport.TopLeftY||y>viewport.TopLeftY+viewport.Height)return;

	constexpr float BAR_WIDTH = 100.0f;
	constexpr float BAR_HEIGHT = 8.0f;
	constexpr float BAR_OFFSET_Y = 30.0f;

	const float drawX = x - BAR_WIDTH * 0.5f;
	const float drawY = y + BAR_OFFSET_Y;
	const float ratio = (std::max)(0.0f, (std::min)(1.0f, player.GetAutoDashRatio()));
	// ゲージを描画
	m_rect.Draw(context, drawX - 2.0f, drawY - 2.0f, BAR_WIDTH + 4.0f, BAR_HEIGHT + 4.0f, 0.7f, 0.8f, 0.9f, 1.0f);
	m_rect.Draw(context, drawX, drawY, BAR_WIDTH * ratio, BAR_HEIGHT, 0.05f, 0.08f, 0.12f, 0.9f);

	const bool warning = ratio <= 0.25f;
	const float r = warning ? 1.0f : 0.15f;
	const float g = warning ? 0.2f : 0.8f;
	const float b = warning ? 0.2f : 1.0f;

	m_rect.Draw(context, drawX, drawY, BAR_WIDTH * ratio, BAR_HEIGHT, r, g, b, 0.9f);
}
void AutoDashGauge::Finalize()
{
	m_rect.Finalize();
}