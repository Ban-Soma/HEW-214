#pragma once
#include <DirectXMath.h>

class DustParticle
{
public:
    void Start(const DirectX::XMFLOAT3& position,
        const DirectX::XMFLOAT3& velocity,
        float lifetime, float initialSize, float finalSize,
        float floorY);
    void Update(float dt);

    bool IsActive() const { return m_active; }
    const DirectX::XMFLOAT3& GetPosition() const { return m_pos; }
    float GetSize() const { return m_size; }
    float GetAlpha() const { return m_alpha; }
    float GetProgress() const;

private:
    DirectX::XMFLOAT3 m_pos = { 0, 0, 0 };
    DirectX::XMFLOAT3 m_velocity = { 0, 0, 0 };
    float m_age = 0.0f;
    float m_lifetime = 1.0f;
    float m_initialSize = 0.15f;
    float m_finalSize = 0.5f;
    float m_size = 0.15f;
    float m_alpha = 0.0f;
    float m_floorY = 0.0f;
    bool m_active = false;
};
