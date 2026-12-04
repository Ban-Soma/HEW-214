#include "SceneLightManager.h"
#include <algorithm>
#include <cmath>

using DirectX::XMFLOAT3;
using DirectX::XMFLOAT4;

namespace
{
    bool Finite3(const XMFLOAT3& v)
    {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    }
    bool Valid(const XMFLOAT3& pos, float radius, float intensity, const XMFLOAT3& color)
    {
        return Finite3(pos) && Finite3(color) && std::isfinite(radius) &&
            std::isfinite(intensity) && radius > 0.0f && intensity > 0.0f;
    }
    XMFLOAT4 ColorIntensity(const XMFLOAT3& c, float intensity)
    {
        return { (std::max)(0.0f,c.x), (std::max)(0.0f,c.y),
                 (std::max)(0.0f,c.z), intensity };
    }
}

bool SceneLightManager::Add(const SceneLightGPU& light)
{
    const size_t n = GetCount();
    if (n >= MaxLights) return false;
    m_buffer.lights[n] = light;
    m_buffer.count.x = static_cast<float>(n + 1);
    return true;
}

bool SceneLightManager::AddPointLight(const XMFLOAT3& pos, float radius,
    float intensity, const XMFLOAT3& color)
{
    if (!Valid(pos, radius, intensity, color)) return false;
    SceneLightGPU g = {};
    g.positionRadius = { pos.x,pos.y,pos.z,radius };
    g.colorIntensity = ColorIntensity(color, intensity);
    g.directionInner = { 0.0f,-1.0f,0.0f,1.0f };
    g.outerType = { -1.0f,0.0f,0.0f,0.0f };
    return Add(g);
}

bool SceneLightManager::AddSpotLight(const XMFLOAT3& pos, const XMFLOAT3& dir,
    float radius, float intensity,
    float innerDeg, float outerDeg, const XMFLOAT3& color)
{
    if (!Valid(pos, radius, intensity, color) || !Finite3(dir) ||
        !std::isfinite(innerDeg) || !std::isfinite(outerDeg) ||
        innerDeg <= 0.0f || innerDeg >= outerDeg || outerDeg >= 89.0f) return false;
    const float len2 = dir.x * dir.x + dir.y * dir.y + dir.z * dir.z;
    if (!(len2 > 1e-8f) || !std::isfinite(len2)) return false;
    const float invLen = 1.0f / std::sqrt(len2);
    const float kRad = 3.14159265358979323846f / 180.0f;
    SceneLightGPU g = {};
    g.positionRadius = { pos.x,pos.y,pos.z,radius };
    g.colorIntensity = ColorIntensity(color, intensity);
    g.directionInner = { dir.x * invLen,dir.y * invLen,dir.z * invLen,std::cos(innerDeg * kRad) };
    g.outerType = { std::cos(outerDeg * kRad),1.0f,0.0f,0.0f };
    return Add(g);
}

void SceneLightManager::Clear() { m_buffer = {}; }
size_t SceneLightManager::GetCount() const { return static_cast<size_t>(m_buffer.count.x); }
const SceneLightBuffer& SceneLightManager::GetBuffer() const { return m_buffer; }
