#include "SparkParticle.h"
#include <algorithm>
#include <cmath>

using DirectX::XMFLOAT3;
using DirectX::XMFLOAT4;

void SparkParticle::Start(const XMFLOAT3& position,
    const XMFLOAT3& velocity,
    float lifetime, float width,
    SparkColorType colorType)
{
    m_pos = position;
    m_velocity = velocity;
    m_lifetime = (std::max)(0.001f, lifetime);
    m_age = 0.0f;
    m_width = (std::max)(0.0001f, width);
    m_alpha = 1.0f;
    m_colorType = colorType;
    m_active = true;
}

void SparkParticle::Update(float dt)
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

    m_velocity.y -= 9.8f * dt;
    const float drag = std::exp(-0.8f * dt);
    m_velocity.x *= drag;
    m_velocity.z *= drag;

    m_pos.x += m_velocity.x * dt;
    m_pos.y += m_velocity.y * dt;
    m_pos.z += m_velocity.z * dt;

    const float remaining = 1.0f - m_age / m_lifetime;
    m_alpha = remaining * remaining;
}

XMFLOAT4 SparkParticle::GetColor() const
{
    if (m_colorType == SparkColorType::ElectricBlue)
        return XMFLOAT4(0.55f, 0.88f, 1.0f, m_alpha);
    return XMFLOAT4(1.0f, 0.73f, 0.35f, m_alpha);
}
