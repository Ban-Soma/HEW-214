#include "FeverUI.h"
#include "Fever.h"
#include "Rect2DRenderer.h"

void FeverUI::Update(const Fever& fever)
{
	m_ratio = fever.GetFeverRatio();
	m_isActive = fever.IsActive();
	m_canActive = fever.CanActivate();
}

void FeverUI::Draw(ID3D11DeviceContext* context, Rect2DRenderer& renderer)
{
	// ビューポート取得
	D3D11_VIEWPORT vp{};
	UINT count = 1;

	context->RSGetViewports(&count, &vp);

	if (count == 0)
		return;

	// ゲージサイズ
	const float width = 300.0f;
	const float height = 18.0f;

	// 画面下部中央
	const float x = vp.TopLeftX + (vp.Width - width) * 0.5f;
	const float y = vp.TopLeftY + vp.Height - 40.0f;

	// 外枠
	renderer.Draw(
		context,
		x - 2.0f,y - 2.0f,
		width + 4.0f,height + 4.0f,
		0.7f,0.7f,0.7f,1.0f
	);

	// 背景
	renderer.Draw(
		context,
		x, y,width,height,
		0.05f, 0.05f, 0.05f, 1.0f
	);

	if (m_ratio <= 0.0f)
		return;

	// 通常時：青色
	float r = 0.1f;
	float g = 0.6f;
	float b = 1.0f;

	// 発動可能：黄色
	if (m_canActive)
	{
		r = 1.0f;
		g = 0.9f;
		b = 0.1f;
	}

	// フィーバー中：オレンジ色
	if (m_isActive)
	{
		r = 1.0f;
		g = 0.4f;
		b = 0.0f;
	}

	// ゲージ本体
	renderer.Draw(
		context,
		x, y,
		width * m_ratio, height,
		r, g, b, 1.0f
	);
}
