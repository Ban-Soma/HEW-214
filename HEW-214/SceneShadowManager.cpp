#include "SceneShadowManager.h"
#include <DirectXMath.h>
#include <cmath>
#include "Profiler.h"

bool SceneShadowManager::Init(unsigned shadowResolution)
{
    Uninit();
    if (shadowResolution < 64 || shadowResolution > 4096 || !GetDevice()) return false;
    m_resolution = shadowResolution;
    return true;
}

void SceneShadowManager::Uninit()
{
    for (auto& shadow : m_shadows) shadow.reset();
    m_strength.fill(0.0f);
    m_resolution = 0;
}

bool SceneShadowManager::SyncFromLights(const SceneLightManager& lights)
{
    if (!m_resolution) return false;
    const SceneLightBuffer& buffer = lights.GetBuffer();
    const size_t count = lights.GetCount();
    for (size_t i = 0; i < MaxLights; ++i)
    {
        // Spot lights only. Point lights do not cast shadows in this version.
        const bool activeSpot = i < count && buffer.lights[i].outerType.y > 0.5f;
        if (!activeSpot)
        {
            m_shadows[i].reset();
            m_strength[i] = 0.0f;
            continue;
        }
        if (!m_shadows[i])
        {
            std::unique_ptr<SpotShadowMap> shadow(new SpotShadowMap());
            if (!shadow->Init(m_resolution)) return false;
            m_shadows[i] = std::move(shadow);
        }
        const auto& l = buffer.lights[i];
        const DirectX::XMFLOAT3 p(l.positionRadius.x, l.positionRadius.y, l.positionRadius.z);
        const DirectX::XMFLOAT3 d(l.directionInner.x, l.directionInner.y, l.directionInner.z);
        const float cosOuter = (std::max)(-1.0f, (std::min)(1.0f, l.outerType.x));
        const float outerDegrees = std::acos(cosOuter) * (180.0f / DirectX::XM_PI);
        // A wider near plane improves perspective depth precision at the floor.
        // For short-range lights, retain a suitably small near plane.
        const float nearZ = (std::max)(0.1f, (std::min)(1.0f, l.positionRadius.w * 0.05f));
        m_shadows[i]->Configure(p, d, outerDegrees, nearZ, l.positionRadius.w);
        m_strength[i] = 1.0f;
    }
    return true;
}

void SceneShadowManager::Render(const DrawCasters& drawCasters)
{
    
    if (!drawCasters) return;
    for (size_t i = 0; i < MaxLights; ++i)
    {
        SpotShadowMap* shadow = m_shadows[i].get();
        if (!shadow || !shadow->BeginDepthPass()) continue;
        drawCasters(shadow->GetLightView(), shadow->GetLightProjection());
        shadow->EndDepthPass();
    }
}

const SpotShadowMap* SceneShadowManager::GetShadow(size_t index) const
{
    return index < MaxLights ? m_shadows[index].get() : nullptr;
}
float SceneShadowManager::GetStrength(size_t index) const
{
    return index < MaxLights ? m_strength[index] : 0.0f;
}
