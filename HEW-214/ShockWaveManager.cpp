#include "ShockWaveManager.h"
#include "GameTime.h"
#include "Camera.h"
#include "BloomEffect.h"
bool ShockwaveManager::Init()
{
    if (!m_particles.Init())
    {
        DebugBreak();
    }
	if (!m_distortion.Initialize(
		GetDefaultRTV()->GetWidth(),
		GetDefaultRTV()->GetHeight()))
	{
		DebugBreak();
	}
	return m_Renderer.Init();
}

void ShockwaveManager::Uninit()
{
	m_Renderer.Uninit();
    m_particles.Uninit();
}

void ShockwaveManager::Spawn(const DirectX::XMFLOAT3& pos)
{
    m_particles.SpawnImpact(pos, 0.5f);
	for (auto& wave : m_Shockwaves)
	{
		if (wave.IsActive())continue;
		wave.Start(pos);
		return;
	}
}

void ShockwaveManager::Update()
{
    float uDt = GameTime::UnScaleDeltaTime();
	for (auto& wave : m_Shockwaves)
	{
		wave.Update();
	}
    // Particle manager is shared, not one per wave. Update exactly once.
    m_particles.Update(uDt);
}

void ShockwaveManager::Draw(Camera* camera,BloomEffect* bloom)
{
    DirectX::XMFLOAT3 cpos=camera->GetPos();
    DirectX::XMFLOAT4X4 projection =camera->GetProjectionMatrix();
    DirectX::XMFLOAT4X4 view =camera->GetViewMatrix();
    m_particles.Draw(cpos, view, projection);

	//for (auto& wave : m_Shockwaves)
	//{
	//	if (!wave.IsActive())continue;
 //       const auto pos = wave.GetPos();
 //       const float radius = wave.GetMaxRadius();
 //       const float progress = wave.GetProgress();
 //       const float ElapsedTime = wave.GetElapsedTime();

 //       // 1. °‚ÉL‚ª‚éÂ”’‚¢Œõ
 //       m_Renderer.Draw(
 //           pos,
 //           radius,
 //           progress,
 //           ElapsedTime,
 //           view,
 //           projection,
 //           true
 //       );

 //       // 2. —‹‚ÌƒŠƒ“ƒO
 //       m_Renderer.Draw(
 //           pos,
 //           radius,
 //           progress,
 //           ElapsedTime,
 //           view,
 //           projection,
 //           false
 //       );
	//}
    // Avoid copying the full HDR scene if no shockwave will sample it.
    bool active = false;
    for (auto& wave : m_Shockwaves)
        if (wave.IsActive()) { active = true; break; }
    if (!active || !bloom) return;
    if (!m_distortion.Begin(bloom->GetSceneTexture(),bloom->GetSceneRTV(),
        GetDefaultDSV()->GetView(), view, projection)) return;
    for (auto& wave : m_Shockwaves)
    {
        if (!wave.IsActive())continue;
        const auto pos = wave.GetPos();
        const float radius = wave.GetMaxRadius();
        const float progress = wave.GetProgress();
        m_distortion.DrawWave(pos, radius, progress, 0.25f, 1.0f);
    }
    m_distortion.End();

}
