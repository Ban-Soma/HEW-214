#pragma once
#include "LightningArc.h"
#include "LightningRenderer.h"
#include <array>
#include <DirectXMath.h>
#include <random>
#include <cstddef>

class ElectricEffectManager
{
public:
	static constexpr std::size_t MAX_ARCS = 128;

	ElectricEffectManager();
	~ElectricEffectManager();
	ElectricEffectManager(const ElectricEffectManager&)= delete;
	ElectricEffectManager& operator =(const ElectricEffectManager&) = delete;

	bool Init();
	void Uninit();
	void Clear();
	void Update(float unscaledDt);
	bool SpawnArc(const DirectX::XMFLOAT3& start, const DirectX::XMFLOAT3& end, const LightningSettings& settigns = LightningSettings());

	int SpawnRadial(const DirectX::XMFLOAT3& center, int count, float minLength, float maxLength, const LightningSettings& seettings = LightningSettings(), float heightOffset = 0.035f);
	void Draw(const DirectX::XMFLOAT3& cameraPos, const DirectX::XMFLOAT4X4& view, const DirectX::XMFLOAT4X4& projection);
	std::size_t ActiveCount()const;
private:
	std::array<LightningArc, MAX_ARCS>m_arcs;
	LightningRenderer m_renderer;
	std::mt19937 m_random;
	bool m_initialized = false;
};