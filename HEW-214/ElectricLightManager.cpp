#include "ElectricLightManager.h"
#include <algorithm>
#include <cmath>

void ElectricLightManager::SpawnFlash(const DirectX::XMFLOAT3& pos,
    float radius, float intensity, float lifetime, const DirectX::XMFLOAT3& color)
{
    if (radius <= 0.0f || intensity <= 0.0f || lifetime <= 0.0f) return;

    Light* target = nullptr;
    for (auto& light : m_lights)
    {
        if (!light.active) { target = &light; break; }
    }
    // 満杯なら最も残存光量の少ないものを置き換える。
    if (!target)
    {
        target = &m_lights[0];
        float smallest = 1e30f;
        for (auto& light : m_lights)
        {
            float remain = (std::max)(0.0f, 1.0f - light.elapsed / light.lifetime);
            float score = light.initialIntensity * remain * remain;
            if (score < smallest) { smallest = score; target = &light; }
        }
    }
    target->pos = pos;
    target->color = color;
    target->radius = radius;
    target->initialIntensity = intensity;
    target->lifetime = lifetime;
    target->elapsed = 0.0f;
    target->active = true;
}

void ElectricLightManager::Update(float dt)
{
    dt = (std::max)(0.0f, dt);
    for (auto& light : m_lights)
    {
        if (!light.active) continue;
        light.elapsed += dt;
        if (light.elapsed >= light.lifetime) light.active = false;
    }
}

void ElectricLightManager::Clear()
{
    for (auto& light : m_lights) light.active = false;
}

size_t ElectricLightManager::GetLights(ElectricLightGPU* output, size_t capacity) const
{
    if (!output || capacity == 0) return 0;
    capacity = (std::min)(capacity, MaxShaderLights);

    struct Candidate { size_t index; float brightness; };
    std::array<Candidate, MaxShaderLights> best = {};
    size_t found = 0;

    for (size_t i = 0; i < m_lights.size(); ++i)
    {
        const Light& light = m_lights[i];
        if (!light.active || light.lifetime <= 0.0f) continue;
        const float remain = (std::max)(0.0f, 1.0f - light.elapsed / light.lifetime);
        const float brightness = light.initialIntensity * remain * remain;
        if (brightness < 0.001f) continue;

        // 8個以内の上位候補を降順で保つ（毎フレームの動的確保なし）。
        size_t slot = 0;
        while (slot < found && best[slot].brightness >= brightness) ++slot;
        if (slot >= capacity) continue;
        if (found < capacity) ++found;
        for (size_t j = found - 1; j > slot; --j) best[j] = best[j - 1];
        best[slot] = { i, brightness };
    }

    for (size_t i = 0; i < found; ++i)
    {
        const Light& light = m_lights[best[i].index];
        output[i].positionRadius = { light.pos.x, light.pos.y, light.pos.z, light.radius };
        output[i].colorIntensity = { light.color.x, light.color.y, light.color.z, best[i].brightness };
    }
    return found;
}
