#pragma once
#include <DirectXMath.h>

enum class SparkColorType
{
    ElectricBlue,
    MetalWarm
};

class SparkParticle
{
public:
    void Start(const DirectX::XMFLOAT3& position,
        const DirectX::XMFLOAT3& velocity,
        float lifetime, float width, SparkColorType colorType);
    void Update(float dt);

    bool IsActive() const { return m_active; }
    const DirectX::XMFLOAT3& GetPosition() const { return m_pos; }
    const DirectX::XMFLOAT3& GetVelocity() const { return m_velocity; }
    float GetWidth() const { return m_width; }
    float GetAlpha() const { return m_alpha; }
    SparkColorType GetColorType() const { return m_colorType; }
    DirectX::XMFLOAT4 GetColor() const;

private:
    DirectX::XMFLOAT3 m_pos = { 0, 0, 0 };
    DirectX::XMFLOAT3 m_velocity = { 0, 0, 0 };
    float m_age = 0.0f;
    float m_lifetime = 0.1f;
    float m_width = 0.007f;
    float m_alpha = 0.0f;
    SparkColorType m_colorType = SparkColorType::ElectricBlue;
    bool m_active = false;
};
