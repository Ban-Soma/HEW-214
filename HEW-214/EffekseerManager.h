
#pragma once

#include <Effekseer.h>
#include <EffekseerRendererDX11.h>
#include <DirectXMath.h>
#include <unordered_map>
#include <vector>
#include <cstddef>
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
    bool LoadTrailEffect(const char16_t* path);
    bool LoadDashEndEffect(const char16_t* path);
    bool LoadEnemyDeathEffect(const char16_t* path);
    bool LoadTrajectoryExplosionEffect(const char16_t* path);
    bool LoadHealEffect(const char16_t* path);
    bool LoadOverHeatEffect(const char16_t* path);
    bool LoadDashEffect(const char16_t* path);
    bool LoadExploEffect(const char16_t* path);
    bool LoadForceEffect(const char16_t* path);
    bool LoadDeadEffect(const char16_t* path);
   

    

    // プレイヤー被弾時
    bool LoadDamageEffect(const char16_t* path);

    
    // エフェクトの再生
    Effekseer::Handle Play(float x,float y,float z);
    Effekseer::Handle PlayTrailEffect(const DirectX::XMFLOAT3& position,float scale = 0.15f,float speed = 1.0f,float rotationY = 0.0f);
    Effekseer::Handle PlayDashEndEffect(const DirectX::XMFLOAT3& pos,float scale = 0.3f,float speed = 1.0f);
    Effekseer::Handle PlayEnemyDeathEffect(const DirectX::XMFLOAT3& pos,float scale = 0.25f,float speed = 1.5f);
    Effekseer::Handle PlayTrajectoryExplosionEffect(const DirectX::XMFLOAT3& pos, float scale = 0.5f, float speed = 1.0f);
    Effekseer::Handle PlayDamageEffect(const DirectX::XMFLOAT3& pos, float scale = 0.25f, float speed = 1.0f);
    Effekseer::Handle PlayHealEffect(const DirectX::XMFLOAT3& pos, float scale = 0.25f, float speed = 1.0f);
    Effekseer::Handle PlayOverHeatEffect(const DirectX::XMFLOAT3& pos, float scale = 0.25f, float speed = 1.0f);
    Effekseer::Handle PlayDashEffect(const DirectX::XMFLOAT3& pos, float scale = 0.25f, float speed = 1.0f);
    Effekseer::Handle PlayExploEffect(const DirectX::XMFLOAT3& pos, float scale = 0.25f, float speed = 1.0f);
    Effekseer::Handle PlayForceEffect(const DirectX::XMFLOAT3& pos, float scale = 0.25f, float speed = 1.0f);
    Effekseer::Handle PlayDeadEffect(const DirectX::XMFLOAT3& pos, float scale = 0.25f, float speed = 1.0f);


    // エフェクトの停止
    void Stop(Effekseer::Handle handle);
    bool IsPlaying(Effekseer::Handle handle) const
    { return handle >= 0 && m_manager.Get() != nullptr && m_manager->Exists(handle); }

    // エフェクトの更新
    void Update(float deltaTime);
    void SetPosition(Effekseer::Handle handle,const DirectX::XMFLOAT3& position);
    void SetScale(Effekseer::Handle handle, float scale);
    void SetSpeed(Effekseer::Handle handle,float speed);
    void SetRotation(Effekseer::Handle handle,float x,float y,float z);
    void SetLocation(  Effekseer::Handle handle,const DirectX::XMFLOAT3& pos);
    // エフェクトの描画
    void Draw(Camera* camera);

    void SetEnemyDeathLimits(std::size_t maxConcurrent, std::size_t maxPerUpdate)
    {
        m_maxEnemyDeathHandles = maxConcurrent;
        m_maxEnemyDeathsPerUpdate = maxPerUpdate;
    }
    void SetDebugOutputEnabled(bool enabled) { m_debugOutputEnabled = enabled; }
    bool IsDebugOutputEnabled() const { return m_debugOutputEnabled; }
private:
    // Effekseer本体
    Effekseer::ManagerRef m_manager;
    // 軌跡の放電用エフェクト
    Effekseer::EffectRef m_trailEffect;
    Effekseer::EffectRef m_dashEndEffect;
    // 軌跡の爆発用エフェクト
    Effekseer::EffectRef m_trajectoryExplosionEffect;
    //敵撃破エフェクト
    Effekseer::EffectRef m_enemyDeathEffect;
    //プレイヤー被弾エフェクト
    Effekseer::EffectRef m_damageEffect;
    //敵回復エフェクト
    Effekseer::EffectRef m_HealEffect;
    //オーバーヒートエフェクト
    Effekseer::EffectRef m_OverHeatEffect;
    //ダッシュ中
    Effekseer::EffectRef m_DashEffect;
    //軌跡爆破
    Effekseer::EffectRef m_ExploEffect;
    //強制ダッシュ
    Effekseer::EffectRef m_ForceEffect;
    //死亡時
    Effekseer::EffectRef m_DeadEffect;

    // DirectX11用Renderer
    EffekseerRendererDX11::RendererRef m_renderer;

    // 読み込んだエフェクト
    Effekseer::EffectRef m_effect;
    float m_elapsedTime = 0.0f;
    float m_debugTimer = 0.0f;
    bool m_debugOutputEnabled = false;

    std::vector<Effekseer::Handle> m_enemyDeathHandles;
    std::size_t m_enemyDeathsThisUpdate = 0;
    std::size_t m_maxEnemyDeathHandles = 0;
    std::size_t m_maxEnemyDeathsPerUpdate = 0;
private:
    std::unordered_map<Effekseer::Handle, const char*>
        m_debugEffects;

    Effekseer::Handle RegisterDebugEffect(
        Effekseer::Handle handle,
        const char* name);

    void DrawDebugEffectCount();
};
