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
	if (player.IsDashing()||player.IsOverHeated())return;
	
	D3D11_VIEWPORT viewport = {};
	UINT count = 1;
	context->RSGetViewports(&count, &viewport);
	if (count == 0 || viewport.Width <= 0.0f || viewport.Height <= 0.0f)return;
	using namespace DirectX;

	const XMFLOAT3 playerPos = player.GetPos();
	const XMFLOAT3 playerscale = player.GetScale();

	const XMVECTOR footPos = XMVectorSet(playerPos.x, playerPos.y - playerscale.y * 0.5f, playerPos.z, 1.0f);

	const XMFLOAT4X4 viewMatrix =camera.GetViewMatrix(false);
	const XMFLOAT4X4 projectionMatrix =camera.GetProjectionMatrix(false);

	const XMMATRIX view =
		XMLoadFloat4x4(&viewMatrix);

	const XMMATRIX projection =
		XMLoadFloat4x4(&projectionMatrix);
	XMVECTOR clipPos = XMVector4Transform(footPos, view*projection);
	if (XMVectorGetW(clipPos) <= 0.0f)return;	
	XMVECTOR screen = XMVector3Project(footPos, viewport.TopLeftX, viewport.TopLeftY, viewport.Width, viewport.Height, viewport.MinDepth, viewport.MaxDepth, projection, view, XMMatrixIdentity());

	const float x = XMVectorGetX(screen);
	const float y = XMVectorGetY(screen);

	if (x<viewport.TopLeftX || x>viewport.TopLeftX + viewport.Width||y<viewport.TopLeftY||y>viewport.TopLeftY+viewport.Height)return;

	constexpr float BAR_WIDTH = 100.0f;
	constexpr float BAR_HEIGHT = 8.0f;
	constexpr float BAR_OFFSET_Y = 16.0f;

	const float drawX = x - BAR_WIDTH * 0.5f;
	const float drawY = y + BAR_OFFSET_Y;
	const float ratio = (std::max)(0.0f, (std::min)(1.0f, player.GetAutoDashRatio()));
	// ÉQÅ[ÉWÇï`âÊ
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