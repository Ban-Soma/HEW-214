#pragma once
#include "Shockwave.h"
#include "ShockwaveRenderer.h"
#include <array>
#include "ImpactParticleManager.h"
#include "Camera.h"
#include "GroundDistortionEffect.h"
#include "BloomEffect.h"
class ShockwaveManager
{
public:
    static constexpr int MAX_SHOCKWAVES = 32;

    void Spawn(const DirectX::XMFLOAT3& pos);
    void Update();
    void Draw(Camera* camera,BloomEffect* bloom);
    bool Init();
    void Uninit();

private:
    std::array<Shockwave, MAX_SHOCKWAVES> m_Shockwaves;
    ShockwaveRenderer m_Renderer;
    ImpactParticleManager m_particles;
    GroundDistortionEffect m_distortion;
};
