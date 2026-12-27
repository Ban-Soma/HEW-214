#pragma once
#include <d3d11.h>
#include "Font/TextObject.h"
#include <memory>
class Fontsystem;
class Rect2DRenderer;

class ComboUI
{
public:
	void Init(FontSystem& fontsystem);
	void Update(int comboCount,float timeRatio, float deltaTime);

	void Draw(ID3D11DeviceContext* context, Rect2DRenderer& renderer);
private:
	enum class Rank
	{
		NORMAL = 0,
		RUSH,
		FRENZY,
		BERSERK
	};
	Rank CalculateRank(int comboCount) const;
	const char* GetRankName() const;
private:
	std::unique_ptr<TextObject> m_comboText;
	std::unique_ptr<TextObject> m_rankText;
	std::unique_ptr<TextObject> m_labelText;
	int m_comboCount = 0;
	Rank m_rank = Rank::NORMAL;

	float m_popTimer = 0.0f;
	float m_rankPopTimer = 0.0f;
	float m_timeRatio = 0.0f;
	static constexpr float POP_DURATION = 0.26f;
	static constexpr float COMBO_DURATION = 3.0f;
};