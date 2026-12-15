#pragma once
#include <d3d11.h>

class Fever;
class Rect2DRenderer;

class FeverUI
{
public:
	void Update(const Fever& fever);

	void Draw(ID3D11DeviceContext* context, Rect2DRenderer& renderer);

private:

	float m_ratio = 0.0f;
	bool m_isActive = false;
	bool m_canActive = false;
};