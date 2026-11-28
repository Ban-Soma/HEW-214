#include "ImpactParticleManager.h"
#include <cmath>

using namespace DirectX;

bool ImpactParticleManager::Init()
{
    m_initialized = m_renderer.Init();
    return m_initialized;
}

void ImpactParticleManager::Uninit()
{
    m_renderer.Uninit();
    m_initialized = false;
}

float ImpactParticleManager::Random(float lo, float hi)
{
    std::uniform_real_distribution<float> dist(lo, hi);
    return dist(m_rng);
}

DustParticle& ImpactParticleManager::AcquireDust()
{
    for (size_t i = 0;i < m_dust.size();++i)
    {
        const size_t idx = (m_nextDust + i) % m_dust.size();
        if (!m_dust[idx].IsActive())
        {
            m_nextDust = (idx + 1) % m_dust.size();
            return m_dust[idx];
        }
    }
    DustParticle& result = m_dust[m_nextDust];
    m_nextDust = (m_nextDust + 1) % m_dust.size();
    return result;
}

SparkParticle& ImpactParticleManager::AcquireSpark()
{
    for (size_t i = 0;i < m_sparks.size();++i)
    {
        const size_t idx = (m_nextSpark + i) % m_sparks.size();
        if (!m_sparks[idx].IsActive())
        {
            m_nextSpark = (idx + 1) % m_sparks.size();
            return m_sparks[idx];
        }
    }
    SparkParticle& result = m_sparks[m_nextSpark];
    m_nextSpark = (m_nextSpark + 1) % m_sparks.size();
    return result;
}

void ImpactParticleManager::SpawnImpact(const XMFLOAT3& pos, float floorY)
{
    if (!m_initialized) return;
    const XMFLOAT3 origin(pos.x, floorY + 0.05f, pos.z);
    constexpr float pi = 3.14159265358979323846f;

    for (int i = 0;i < 18;++i)
    {
        const float angle = Random(0, 2 * pi);
        const float speed = Random(0.5f, 2.4f);
        const XMFLOAT3 vel(std::cos(angle) * speed, Random(0.25f, 1.15f), std::sin(angle) * speed);
        const XMFLOAT3 at(origin.x + Random(-0.12f, 0.12f), origin.y, origin.z + Random(-0.12f, 0.12f));
        AcquireDust().Start(at, vel, Random(8.5f, 16.5f), Random(0.5f, 1.3f), Random(0.4f, 0.7f), floorY + 0.02f);
    }
    for (int i = 0;i < 30;++i)
    {
        const float angle = Random(0, 2 * pi);
        const float speed = Random(2.0f, 7.0f);
        const XMFLOAT3 vel(std::cos(angle) * speed, Random(1.5f, 5.0f), std::sin(angle) * speed);
        const SparkColorType type = (i % 3 == 0) ? SparkColorType::MetalWarm : SparkColorType::ElectricBlue;
        AcquireSpark().Start(origin, vel, Random(50.0f, 130.0f), Random(0.01f, 0.024f), type);
    }
}

void ImpactParticleManager::Update(float dt)
{
    if (!m_initialized) return;
    for (DustParticle& p : m_dust) p.Update(dt);
    for (SparkParticle& p : m_sparks) p.Update(dt);
}

void ImpactParticleManager::Draw(const XMFLOAT3& cameraPos,
    const XMFLOAT4X4& view,
    const XMFLOAT4X4& projection)
{
    if (m_initialized) m_renderer.Draw(m_dust, m_sparks, cameraPos, view, projection);
}
