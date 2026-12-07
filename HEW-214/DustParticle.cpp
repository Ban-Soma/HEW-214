#include "DustParticle.h"
#include <algorithm>
#include <cmath>

using DirectX::XMFLOAT3;

void DustParticle::Start(const XMFLOAT3& position,
    const XMFLOAT3& velocity,
    float lifetime, float initialSize,
    float finalSize, float floorY)
{
    m_pos = position;
    m_velocity = velocity;
    m_lifetime = (std::max)(0.001f, lifetime);
    m_age = 0.0f;
    m_initialSize = (std::max)(0.0f, initialSize);
    m_finalSize = (std::max)(0.0f, finalSize);
    m_size = m_initialSize;
    m_alpha = 0.0f;
    m_floorY = floorY;
    m_active = true;
}

float DustParticle::GetProgress() const
{
    return (std::min)(m_age / m_lifetime, 1.0f);
}
float DustParticle::GetSize()const
{
    return m_size;
}
void DustParticle::Update(float dt)
{
    if (!m_active || dt <= 0.0f) return;
    dt = (std::min)(dt, 0.05f);
    m_age += dt;
    if (m_age >= m_lifetime)
    {
        m_age = m_lifetime;
        m_alpha = 0.0f;
        m_active = false;
        return;
    }

    const float drag = std::exp(-3.5f * dt);
    m_velocity.x *= drag;
    m_velocity.z *= drag;
    m_velocity.y -= 1.5f * dt;

    m_pos.x += m_velocity.x * dt;
    m_pos.y += m_velocity.y * dt;
    m_pos.z += m_velocity.z * dt;
    if (m_pos.y < m_floorY)
    {
        m_pos.y = m_floorY;
        if (m_velocity.y < 0.0f) m_velocity.y = 0.0f;
    }

    const float t = GetProgress();
    m_size = m_initialSize + (m_finalSize - m_initialSize) * t;


    const float fadeIn = (std::min)(1.0f, t / 0.10f);
    const float fadeOut = (std::min)(1.0f, (1.0f - t) / 0.60f);
    m_alpha = 0.55f * fadeIn * fadeOut;
}
