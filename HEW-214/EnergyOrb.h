#pragma once
#include <DirectXMath.h>
#include <memory>
#include "Shader.h"
#include "MeshBuffer.h"
class Energy;
class Camera;

// 3D world orbs: one sphere per energy charge, including gray inactive slots.
class EnergyOrb
{
public:
    bool Initialize();
    void Update(float dt);
    void Draw(const Energy& energy, Camera& camera, const DirectX::XMFLOAT3& playerPos);
    void Shutdown();
private:
    std::unique_ptr<VertexShader> m_vs;
    std::unique_ptr<PixelShader> m_ps;
    std::unique_ptr<MeshBuffer> m_sphere;
    float m_orbitTime = 0.0f;
};
