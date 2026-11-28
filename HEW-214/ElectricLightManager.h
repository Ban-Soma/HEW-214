#pragma once
#include <DirectXMath.h>
#include <array>
#include <cstddef>

struct ElectricLightGPU
{
    DirectX::XMFLOAT4 positionRadius;
    DirectX::XMFLOAT4 colorIntensity;
};

class ElectricLightManager
{
public:
    static const size_t MaxLights = 32;
    static const size_t MaxShaderLights = 8;

    void SpawnFlash(const DirectX::XMFLOAT3& pos,
        float radius = 4.0f,
        float intensity = 3.0f,
        float lifetime = 0.20f,
        const DirectX::XMFLOAT3& color = DirectX::XMFLOAT3(0.25f, 0.75f, 1.0f));

    void Update(float dt);
    void Clear();

    
    size_t GetLights(ElectricLightGPU* output, size_t capacity) const;

private:
    struct Light
    {
        DirectX::XMFLOAT3 pos = {};
        DirectX::XMFLOAT3 color = {};
        float radius = 0.0f;
        float initialIntensity = 0.0f;
        float lifetime = 0.0f;
        float elapsed = 0.0f;
        bool active = false;
    };
    std::array<Light, MaxLights> m_lights = {};
};
