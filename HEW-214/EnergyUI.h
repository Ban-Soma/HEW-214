#pragma once
#include <d3d11.h>
#include <vector>
#include "Texture.h"
#include "Font/TextObject.h"
#include <memory>
class Energy;
class Rect2DRenderer;

class EnergyUI
{

public:
	bool Initialize(const Energy& energy,FontSystem* font = nullptr);
	void Update(const Energy& energy, float deltaTime);
	void Draw(ID3D11DeviceContext* context, Rect2DRenderer& renderer);
	float GetDisplayerRatio() const;
	bool IsOverheated() const;

private:
	Texture m_lampOn;
	Texture m_lampOff;
    std::unique_ptr<TextObject> m_blinkLabel;
	int m_capacity = 0;
	int m_lit = 0;
	bool m_isOverheated = false;
	float m_blink = 0.0f;
	float m_ratio = 1.0f;

	std::vector<unsigned int> m_spendSerial,m_gainSerial;
	std::vector<float> m_consumeFlash;
	std::vector<float> m_recoveryFlash;
	static constexpr float FLASH_TIME = 0.22f;
    static constexpr float RECOVERY_TIME = 0.36f;
};

	