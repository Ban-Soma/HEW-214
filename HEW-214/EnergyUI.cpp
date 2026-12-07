#include "EnergyUI.h"
#include "Energy.h"
#include "Rect2DRenderer.h"
#include <algorithm>

void EnergyUI::Initialize(const Energy& energy)
{
	m_targetRatio = energy.GetEnergyRatio();
	m_displayRatio = m_targetRatio;
	m_isOverheated = energy.IsOverheated();
}
void EnergyUI::Update(const Energy& energy, float deltaTime)
{
	m_targetRatio = (std::max)(0.0f,(std::min)(1.0f, energy.GetEnergyRatio()));
	m_isOverheated = energy.IsOverheated();

	deltaTime = (std::max)(0.0f, deltaTime);

	float speed = (m_targetRatio > m_displayRatio) ? m_recoverySpeed : m_consumeSpeed;
	float step = speed * deltaTime;

	if (m_displayRatio < m_targetRatio)
	{
		m_displayRatio = (std::min)(m_displayRatio + step, m_targetRatio);
	}
	else if (m_displayRatio > m_targetRatio)
	{
		m_displayRatio = (std::max)(m_displayRatio - step, m_targetRatio);
	}
}
void EnergyUI::Draw(ID3D11DeviceContext* context, Rect2DRenderer& renderer)
{
	if (!context)return;
	D3D11_VIEWPORT viewport = {};
	UINT count = 1;
	context->RSGetViewports(&count, &viewport);
	if (count == 0 || viewport.Width <= 0.0f || viewport.Height <= 0.0f)return;
	const float margin = 30.0f;
	const float coreSize = 256.0f;
	const float spacing = 20.0f;

	const float x = viewport.TopLeftX + margin + coreSize + spacing;

	const float gaugeWidth = 90.0f;
	const float gaugeHeight = 20.0f;
	const float gaugeGap = 8.0f;

	const float y = viewport.TopLeftY + viewport.Height - margin - 42.0f;

	const float leftRatio = (std::max)(0.0f, (std::min)(1.0f, m_displayRatio * 2.0f));
	const float rightRatio = (std::max)(0.0f, (std::min)(1.0f, m_displayRatio * 2.0f - 1.0f));

	const float r = m_isOverheated ? 1.0f : 0.20f;
	const float g = m_isOverheated ? 0.22f:0.80f;
	const float b = m_isOverheated ? 0.18f : 1.00f;

	const float ratios[2] = {
		leftRatio,
		rightRatio
	};
	for (int i = 0;i < 2;++i)
	{
		const float gaugeX = x + i * (gaugeWidth + gaugeGap);

		renderer.Draw(context, gaugeX,y, gaugeWidth, gaugeHeight, 0.10f, 0.17f, 0.22f, 0.95f);

		const float fillWidth = gaugeWidth * ratios[i];
		if (fillWidth > 0.0f)
		{
			renderer.Draw(context, gaugeX, y, fillWidth, gaugeHeight, r, g, b, 1.0f);
		}
	}
}

float EnergyUI::GetDisplayerRatio() const
{
	return m_displayRatio;
}
bool EnergyUI::IsOverheated()const
{
	return m_isOverheated;
}