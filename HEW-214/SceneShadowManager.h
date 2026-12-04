#pragma once
#include "SceneLightManager.h"
#include "SpotShadowMap.h"
#include <array>
#include <memory>
#include <functional>

// One shadow map per shadow-casting scene spotlight (up to 8).
// A slot uses the same index as SceneLightManager's GPU buffer.
class SceneShadowManager
{
public:
    static constexpr size_t MaxLights = SceneLightManager::MaxLights;
    using DrawCasters = std::function<void(const DirectX::XMFLOAT4X4&,
        const DirectX::XMFLOAT4X4&)>;
    bool Init(unsigned shadowResolution = 1024);
    void Uninit();
    bool SyncFromLights(const SceneLightManager& lights);
    void Render(const DrawCasters& drawCasters);
    const SpotShadowMap* GetShadow(size_t lightIndex) const;
    float GetStrength(size_t lightIndex) const;
private:
    std::array<std::unique_ptr<SpotShadowMap>, MaxLights> m_shadows;
    std::array<float, MaxLights> m_strength = {};
    unsigned m_resolution = 0;
};
