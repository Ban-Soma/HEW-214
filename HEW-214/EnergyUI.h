#pragma once
#include <d3d11.h>
#include "Texture.h"
class Energy;
class Rect2DRenderer;

class EnergyUI
{

public:
	bool Initialize(const Energy& energy);
	void Update(const Energy& energy, float deltaTime);
	void Draw(ID3D11DeviceContext* context, Rect2DRenderer& renderer);
	float GetDisplayerRatio() const;
	bool IsOverheated()const;

private:
	Texture m_frameTexture;
	float m_displayRatio = 1.0f;//画面に表示するためのエネルギー割合
	float m_targetRatio = 1.0f;//実際のエネルギー割合
	bool m_isOverheated = false;

	float m_recoverySpeed = 1.0f;//一秒間に動くゲージ割合
	float m_consumeSpeed = 3.0f;
};

	