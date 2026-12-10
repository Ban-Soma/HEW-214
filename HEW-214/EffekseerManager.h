
#pragma once

#include <Effekseer.h>
#include <EffekseerRendererDX11.h>
#include <DirectXMath.h>

class Camera;
class EffekseerManager
{
public:
    EffekseerManager() = default;
    ~EffekseerManager();

    EffekseerManager(const EffekseerManager&) = delete;
    EffekseerManager& operator=(const EffekseerManager&) = delete;

    bool Init();
    void Uninit();

    bool LoadEffect(const char16_t* path);
    // エフェクトの再生
    Effekseer::Handle Play(float x,float y,float z);

    // エフェクトの停止
    void Stop(Effekseer::Handle handle);

    // エフェクトの更新
    void Update(float deltaTime);

    // エフェクトの描画
    void Draw(Camera* camera);
private:
    // Effekseer本体
    Effekseer::ManagerRef m_manager;

    // DirectX11用Renderer
    EffekseerRendererDX11::RendererRef m_renderer;

    // 読み込んだエフェクト
    Effekseer::EffectRef m_effect;
    float m_elapsedTime = 0.0f;
};
