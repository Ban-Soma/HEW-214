#pragma once
#include <DirectXMath.h>
#include <cstddef>

// Constant buffer layout: b2 (FloorRenderer) / future model shaders.
// All positions and directions are WORLD space. 16-byte alignment is intentional.
struct alignas(16) SceneLightGPU
{
    DirectX::XMFLOAT4 positionRadius; // xyz: world pos, w: effective radius
    DirectX::XMFLOAT4 colorIntensity; // rgb: linear light color, w: intensity
    DirectX::XMFLOAT4 directionInner; // xyz: direction light shines (unit), w: cos(inner angle)
    DirectX::XMFLOAT4 outerType;      // x: cos(outer angle), y: 0=point, 1=spot
};

struct alignas(16) SceneLightBuffer
{
    DirectX::XMFLOAT4 count;
    SceneLightGPU lights[8];
};

static_assert(sizeof(SceneLightGPU) == 64, "SceneLightGPU layout must match HLSL");
static_assert(sizeof(SceneLightBuffer) == 16 + 8 * 64, "SceneLightBuffer layout must match HLSL");

// Single source of truth for WORLD-PLACED lights. Does not create Direct3D resources.
// Add/Clear are normally called at scene initialization, not every frame.
class SceneLightManager
{
public:
    static constexpr size_t MaxLights = 8;

    bool AddPointLight(const DirectX::XMFLOAT3& worldPosition,
        float radius, float intensity,
        const DirectX::XMFLOAT3& color = { 1.0f, 1.0f, 1.0f });

    // Direction points FROM the light INTO the scene, e.g. {0,-1,0} for ceiling.
    // Angles are degrees. Require 0 < innerAngle < outerAngle < 89.
    bool AddSpotLight(const DirectX::XMFLOAT3& worldPosition,
        const DirectX::XMFLOAT3& direction,
        float radius, float intensity,
        float innerAngleDegrees, float outerAngleDegrees,
        const DirectX::XMFLOAT3& color = { 1.0f, 1.0f, 1.0f });

    void Clear();
    size_t GetCount() const;
    const SceneLightBuffer& GetBuffer() const;

private:
    bool Add(const SceneLightGPU& light);
    SceneLightBuffer m_buffer = {};
};
