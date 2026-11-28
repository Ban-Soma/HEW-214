#pragma once
#include "ImpactParticleRenderer.h"
#include <array>
#include <cstddef>
#include <random>

class ImpactParticleManager
{
public:
    bool Init();
    void Uninit();
    void SpawnImpact(const DirectX::XMFLOAT3& pos, float floorY);
    void Update(float dt);
    void Draw(const DirectX::XMFLOAT3& cameraPos,
        const DirectX::XMFLOAT4X4& view,
        const DirectX::XMFLOAT4X4& projection);

private:
    std::array<DustParticle, ImpactParticleRenderer::MaxDust> m_dust;
    std::array<SparkParticle, ImpactParticleRenderer::MaxSparks> m_sparks;
    ImpactParticleRenderer m_renderer;
    std::mt19937 m_rng{ 24681357u };
    size_t m_nextDust = 0;
    size_t m_nextSpark = 0;
    bool m_initialized = false;

    float Random(float minValue, float maxValue);
    DustParticle& AcquireDust();
    SparkParticle& AcquireSpark();
};