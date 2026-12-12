#include "EnergyUI.h"
#include "Energy.h"
#include "Rect2DRenderer.h"
#include <algorithm>
#include "DirectXMath.h"
#include "Sprite.h"
bool EnergyUI::Initialize(const Energy& energy)
{
	m_targetRatio = energy.GetEnergyRatio();
	m_displayRatio = m_targetRatio;
	m_isOverheated = energy.IsOverheated();
	m_recoveryFlashTimer = 0.0f;
	m_recoveryFlash = 0.0f;
	HRESULT hr = m_frameTexture.Create("Assets/UI/energy_frame.png");
	if (FAILED(hr))
	{
		OutputDebugStringA(
			"Energy frame texture load FAILED\n"
		);
		return false;
	}
	return SUCCEEDED(hr);
}

void EnergyUI::Update(
	const Energy& energy,
	float deltaTime)
{
	deltaTime = (std::max)(0.0f, deltaTime);

	// 前フレームのエネルギー量
	const float previousRatio = m_targetRatio;

	// 現在のエネルギー量
	m_targetRatio = (std::max)(
		0.0f,
		(std::min)(1.0f, energy.GetEnergyRatio())
		);

	m_isOverheated = energy.IsOverheated();

	// ========================================
	// 回復した瞬間を検知
	// ========================================
	if (m_targetRatio > previousRatio + 0.0001f)
	{
		// 回復時にフラッシュ開始
		m_recoveryFlashTimer =
			RECOVERY_FLASH_DURATION;
	}

	// ========================================
	// フラッシュ時間を更新
	// ========================================
	m_recoveryFlashTimer = (std::max)(
		0.0f,
		m_recoveryFlashTimer - deltaTime
		);

	// 残り時間からフラッシュの強さを計算
	const float t =
		m_recoveryFlashTimer /
		RECOVERY_FLASH_DURATION;

	// 最初が強く、急速に弱くなる
	m_recoveryFlash = t * t;

	// ========================================
	// 既存のエネルギーゲージ補間処理
	// ========================================
	const float speed =
		(m_targetRatio > m_displayRatio)
		? m_recoverySpeed
		: m_consumeSpeed;

	const float step = speed * deltaTime;

	if (m_displayRatio < m_targetRatio)
	{
		m_displayRatio = (std::min)(
			m_displayRatio + step,
			m_targetRatio
			);
	}
	else if (m_displayRatio > m_targetRatio)
	{
		m_displayRatio = (std::max)(
			m_displayRatio - step,
			m_targetRatio
			);
	}
}

void EnergyUI::Draw(ID3D11DeviceContext* context, Rect2DRenderer& renderer)
{
	if (!context)return;
	D3D11_VIEWPORT viewport = {};
	UINT count = 1;
	context->RSGetViewports(&count, &viewport);
	if (count == 0 || viewport.Width <= 0.0f || viewport.Height <= 0.0f)return;

	// 枠画像の表示サイズ
	const float frameWidth = 325.0f;
	const float frameHeight = 108.0f;

	// ライフコアの右隣
	const float margin = 40.0f;
	const float coreSize = 30.0f;
	const float spacing = 20.0f;

	// 枠画像の左上
	const float frameX =
		viewport.TopLeftX + margin + coreSize + spacing;

	const float frameY =
		viewport.TopLeftY + viewport.Height
		- margin - frameHeight;

	// 枠画像内のゲージ位置（調整用）


	const float gaugeWidth = 110.0f;
	const float gaugeHeight = 40.0f;
	const float gaugeOffsetX = 65.0f;
	const float gaugeOffsetY = (frameHeight - gaugeHeight) * 0.5f;
	const float gaugeGap = 1.0f;

	// 実際のゲージ描画位置
	const float gaugeX = frameX + gaugeOffsetX;
	const float gaugeY = frameY + gaugeOffsetY;

	const float leftRatio = (std::max)(
		0.0f,
		(std::min)(1.0f, m_displayRatio * 2.0f)
		);

	const float rightRatio = (std::max)(
		0.0f,
		(std::min)(1.0f, m_displayRatio * 2.0f - 1.0f)
		);

	const float ratios[2] = {
		leftRatio,
		rightRatio
	};

	const float r = m_isOverheated ? 1.0f : 0.20f;
	const float g = m_isOverheated ? 0.22f : 0.80f;
	const float b = m_isOverheated ? 0.18f : 1.00f;

	for (int i = 0; i < 2; ++i)
	{
		const float x =
			gaugeX + i * (gaugeWidth + gaugeGap);

		// 背景
		renderer.Draw(context, x, gaugeY, gaugeWidth, gaugeHeight, 0.10f, 0.17f, 0.22f, 0.95f);

		//現在のエネルギー
		const float fillWidth = gaugeWidth * ratios[i];

		if (fillWidth > 0.0f)
		{
			// ========================================
			// 1. 回復時の周囲の発光
			// ========================================
			if (m_recoveryFlash > 0.001f)
			{
				// 光がゲージより少しはみ出す
				const float glowSize = 5.0f * m_recoveryFlash;

				// 薄く広がる光
				renderer.Draw(context, x - glowSize, gaugeY - glowSize, fillWidth + glowSize * 2.0f, gaugeHeight + glowSize * 2.0f, 0.25f, 0.80f, 1.00f, 0.20f * m_recoveryFlash);
			}

			// ========================================
			// 2. 通常のエネルギーゲージ
			// ========================================
			renderer.Draw(context, x, gaugeY, fillWidth, gaugeHeight, r, g, b, 1.0f);

			// ========================================
			// 3. 回復時の青白いフラッシュ
			// ========================================
			if (m_recoveryFlash > 0.001f && !m_isOverheated)
			{
				// ゲージ全体を白く光らせる
				renderer.Draw(context, x, gaugeY, fillWidth, gaugeHeight, 0.75f, 0.95f, 1.00f, 0.65f * m_recoveryFlash);
				// 上部に細いハイライト
				renderer.Draw(context, x, gaugeY, fillWidth, 5.0f, 1.0f, 1.0f, 1.0f, 0.55f * m_recoveryFlash);
			}
		}

	}
	// =====================================
	// ゲージ枠をSpriteで描画
	// =====================================
	const float centerX =
		frameX + frameWidth * 0.5f;

	const float centerY =
		frameY + frameHeight * 0.5f;
	const float localX = centerX - viewport.TopLeftX;
	const float localY = centerY - viewport.TopLeftY;

	const float ndcX =
		localX / viewport.Width * 2.0f - 1.0f;

	const float ndcY =
		1.0f - localY / viewport.Height * 2.0f;

	const float ndcWidth =
		frameWidth / viewport.Width * 2.0f;

	const float ndcHeight =
		frameHeight / viewport.Height * 2.0f;

	// World：画面内での位置
	DirectX::XMMATRIX world =
		DirectX::XMMatrixTranslation(
			ndcX, ndcY, 0.0f
		);

	DirectX::XMFLOAT4X4 worldMat;
	DirectX::XMFLOAT4X4 identity;

	DirectX::XMStoreFloat4x4(
		&worldMat,
		DirectX::XMMatrixTranspose(world)
	);

	DirectX::XMStoreFloat4x4(
		&identity,
		DirectX::XMMatrixIdentity()
	);

	// ViewとProjectionは単位行列
	Sprite::SetWorld(worldMat);
	Sprite::SetView(identity);
	Sprite::SetProjection(identity);

	Sprite::SetOffset({ 0.0f, 0.0f });

	Sprite::SetSize({
		ndcWidth,
		ndcHeight
		});

	Sprite::SetUVPos({ 0.0f, 0.0f });
	Sprite::SetUVScale({ 1.0f, 1.0f });

	Sprite::SetColor({
		1.0f, 1.0f, 1.0f, 1.0f
		});

	Sprite::SetTexture(&m_frameTexture);

	Sprite::SetVertexShader(nullptr);
	Sprite::SetPixelShader(nullptr);

	Sprite::Draw();

}


float EnergyUI::GetDisplayerRatio() const
{
	return m_displayRatio;
}
bool EnergyUI::IsOverheated()const
{
	return m_isOverheated;
}