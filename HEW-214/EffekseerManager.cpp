
#include "EffekseerManager.h"
#include "DirectX.h"
#include "Camera.h"
#include <cstring>
#include <algorithm>
#include <map>
#include <string>
#include "Profiler.h"
#include <wrl/client.h>
#include <d3d11.h>

// Background refraction for the active DirectX11 render target.
// Effekseer owns the callback after SetDistortingCallback().
namespace
{
constexpr bool ENABLE_EFFEKSEER_DISTORTION = false;

class SceneDistortionCallback final : public EffekseerRenderer::DistortingCallback
{
public:
    void BeginFrame()
    {
        m_attempted = false;
        m_captured = false;
    }

    bool OnDistorting(EffekseerRenderer::Renderer* renderer) override
    {
        if (!ENABLE_EFFEKSEER_DISTORTION || !renderer)
            return false;

        // Multiple distortion batches share one capture per manager Draw().
        if (m_attempted)
            return m_captured;
        m_attempted = true;
        PROFILE_SCOPE("Effekseer.DistortionCapture");

        auto* dx = static_cast<EffekseerRendererDX11::Renderer*>(renderer);
        auto* context = dx->GetContext();
        auto* device = dx->GetDevice();
        if (!context || !device)
            return Fail();

        // Read whichever target is active (HDR scene, or the fallback backbuffer).
        // Never feed the currently writable RTV directly to a pixel shader.
        Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv;
        context->OMGetRenderTargets(1, rtv.GetAddressOf(), nullptr);
        if (!rtv)
            return Fail();

        D3D11_RENDER_TARGET_VIEW_DESC viewDesc = {};
        rtv->GetDesc(&viewDesc);
        if (viewDesc.ViewDimension != D3D11_RTV_DIMENSION_TEXTURE2D &&
            viewDesc.ViewDimension != D3D11_RTV_DIMENSION_TEXTURE2DMS)
            return Fail();

        Microsoft::WRL::ComPtr<ID3D11Resource> resource;
        rtv->GetResource(resource.GetAddressOf());
        Microsoft::WRL::ComPtr<ID3D11Texture2D> source;
        if (!resource || FAILED(resource.As(&source)))
            return Fail();

        D3D11_TEXTURE2D_DESC src = {};
        source->GetDesc(&src);
        // The project's HDR target and backbuffer are single-mip 2D textures.
        if (src.Width == 0 || src.Height == 0 || src.ArraySize != 1 ||
            src.MipLevels != 1 || viewDesc.Format == DXGI_FORMAT_UNKNOWN)
            return Fail();

        if (!EnsureBackground(renderer, device, src.Width, src.Height, viewDesc.Format))
            return Fail();

        if (src.SampleDesc.Count > 1)
        {
            UINT support = 0;
            if (FAILED(device->CheckFormatSupport(viewDesc.Format, &support)) ||
                !(support & D3D11_FORMAT_SUPPORT_MULTISAMPLE_RESOLVE))
                return Fail();
            context->ResolveSubresource(m_copy.Get(), 0, source.Get(), 0, viewDesc.Format);
        }
        else
        {
            // GPU-to-GPU copy; no staging resource, Map(), or CPU readback.
            context->CopyResource(m_copy.Get(), source.Get());
        }

        // This is a separate SRV, not the active scene RTV.
        renderer->SetBackground(m_background);
        m_captured = true;
        if (!m_reportedSuccess)
        {
            OutputDebugStringA("[Effekseer] Distortion background capture OK.\n");
            m_reportedSuccess = true;
        }
        return true;
    }

private:
    bool EnsureBackground(EffekseerRenderer::Renderer* renderer,
        ID3D11Device* device, UINT width, UINT height, DXGI_FORMAT format)
    {
        if (m_copy && m_background.Get() &&
            width == m_width && height == m_height && format == m_format)
            return true;

        D3D11_TEXTURE2D_DESC desc = {};
        desc.Width = width;
        desc.Height = height;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = format;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        Microsoft::WRL::ComPtr<ID3D11Texture2D> copy;
        if (FAILED(device->CreateTexture2D(&desc, nullptr, copy.GetAddressOf())))
            return false;

        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
        if (FAILED(device->CreateShaderResourceView(copy.Get(), nullptr, srv.GetAddressOf())))
            return false;

        // Use the non-deprecated backend API declared in the project's SDK.
        auto background = EffekseerRendererDX11::CreateTexture(
            renderer->GetGraphicsDevice(), srv.Get(), nullptr, nullptr);
        if (!background.Get())
            return false;

        m_copy = copy;
        m_srv = srv;
        m_background = background;
        m_width = width;
        m_height = height;
        m_format = format;
        return true;
    }

    bool Fail()
    {
        // A false callback result skips the distortion batch instead of using
        // a missing or stale scene texture.
        if (!m_reportedFailure)
        {
            OutputDebugStringA("[Effekseer] Distortion background capture unavailable.\n");
            m_reportedFailure = true;
        }
        return false;
    }

    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_copy;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
    Effekseer::Backend::TextureRef m_background;
    UINT m_width = 0;
    UINT m_height = 0;
    DXGI_FORMAT m_format = DXGI_FORMAT_UNKNOWN;
    bool m_attempted = false;
    bool m_captured = false;
    bool m_reportedSuccess = false;
    bool m_reportedFailure = false;
};
} // namespace
EffekseerManager::~EffekseerManager()
{
    Uninit();
}

bool EffekseerManager::Init()
{
    Uninit();

    ID3D11Device* device = GetDevice();
    ID3D11DeviceContext* context = GetContext();

    if (!device || !context)
        return false;

    // ==================================
    // Effekseer本体
    // ==================================

    m_manager = Effekseer::Manager::Create(8000);

    if (m_manager.Get() == nullptr)
        return false;


    // ==================================
    // DirectX11 Renderer
    // ==================================

    m_renderer =
        EffekseerRendererDX11::Renderer::Create(
            device,
            context,
            8000
        );

    if (m_renderer.Get() == nullptr)
    {
        Uninit();
        return false;
    }
    m_renderer->SetRestorationOfStatesFlag(true);
    m_renderer->SetDistortingCallback(new SceneDistortionCallback());

    // ==================================
    // 描画モジュール
    // ==================================

    m_manager->SetSpriteRenderer(
        m_renderer->CreateSpriteRenderer()
    );

    m_manager->SetRibbonRenderer(
        m_renderer->CreateRibbonRenderer()
    );

    m_manager->SetRingRenderer(
        m_renderer->CreateRingRenderer()
    );

    m_manager->SetTrackRenderer(
        m_renderer->CreateTrackRenderer()
    );

    m_manager->SetModelRenderer(
        m_renderer->CreateModelRenderer()
    );

    // ==================================
    // リソースローダー
    // ==================================

    m_manager->SetTextureLoader(
        m_renderer->CreateTextureLoader()
    );

    m_manager->SetModelLoader(
        m_renderer->CreateModelLoader()
    );

    m_manager->SetMaterialLoader(
        m_renderer->CreateMaterialLoader()
    );

    // ==================================
    // 座標系
    // ==================================

    m_manager->SetCoordinateSystem(
        Effekseer::CoordinateSystem::LH
    );

    m_enemyDeathHandles.reserve(32);
#ifdef _DEBUG
    m_debugEffects.reserve(256);
#endif

    return true;
}

void EffekseerManager::Uninit()
{
    m_debugEffects.clear();
    m_debugTimer = 0.0f;
    m_enemyDeathHandles.clear();
    m_enemyDeathsThisUpdate = 0;
    m_effect.Reset();
    m_trailEffect.Reset();
    m_dashEndEffect.Reset();
    m_enemyDeathEffect.Reset();
    m_trajectoryExplosionEffect.Reset();
    m_damageEffect.Reset();
    m_HealEffect.Reset();
    m_OverHeatEffect.Reset();
    m_DashEffect.Reset();
    m_ExploEffect.Reset();
    m_ForceEffect.Reset();
    m_DeadEffect.Reset();
    m_manager.Reset();
    m_renderer.Reset();

    m_elapsedTime = 0.0f;
}

bool EffekseerManager::LoadEffect(
    const char16_t* path)
{
    if (m_manager.Get() == nullptr || path == nullptr)
        return false;

    m_effect = Effekseer::Effect::Create(
        m_manager,
        path
    );

    return m_effect.Get() != nullptr;
}

bool EffekseerManager::LoadTrailEffect(
    const char16_t* path)
{
    if (m_manager.Get() == nullptr || path == nullptr)
        return false;

    m_trailEffect = Effekseer::Effect::Create(
        m_manager,
        path
    );

    return m_trailEffect.Get() != nullptr;
}


bool EffekseerManager::LoadDashEndEffect(
    const char16_t* path)
{
    if (m_manager.Get() == nullptr || path == nullptr)
        return false;

    m_dashEndEffect = Effekseer::Effect::Create(
        m_manager,
        path
    );

    return m_dashEndEffect.Get() != nullptr;
}

bool EffekseerManager::LoadEnemyDeathEffect(
    const char16_t* path)
{
    if (m_manager.Get() == nullptr || path == nullptr)
        return false;

    m_enemyDeathEffect = Effekseer::Effect::Create(
        m_manager,
        path
    );

    return m_enemyDeathEffect.Get() != nullptr;
}

bool EffekseerManager::LoadTrajectoryExplosionEffect(const char16_t* path)
{
    if (m_manager.Get() == nullptr || path == nullptr)
        return false;

    m_trajectoryExplosionEffect = Effekseer::Effect::Create(
        m_manager,
        path
    );

    return m_trajectoryExplosionEffect.Get() != nullptr;
}



bool EffekseerManager::LoadDamageEffect(const char16_t* path)
{
    if (m_manager.Get() == nullptr || path == nullptr)
        return false;

    m_damageEffect = Effekseer::Effect::Create(
        m_manager,
        path
    );

    return m_damageEffect.Get() != nullptr;
}

bool EffekseerManager::LoadHealEffect(const char16_t* path)
{
    if (m_manager.Get() == nullptr || path == nullptr)
        return false;

    m_HealEffect = Effekseer::Effect::Create(m_manager,path);

    return m_HealEffect.Get() != nullptr;
}

bool EffekseerManager::LoadOverHeatEffect(const char16_t* path)
{
    if (m_manager.Get() == nullptr || path == nullptr)
        return false;

    m_OverHeatEffect = Effekseer::Effect::Create(m_manager, path);

    return m_OverHeatEffect.Get() != nullptr;
}

bool EffekseerManager::LoadDashEffect(const char16_t* path)
{
    if (m_manager.Get() == nullptr || path == nullptr)
        return false;

    m_DashEffect = Effekseer::Effect::Create(m_manager, path);

    return m_DashEffect.Get() != nullptr;
}

bool EffekseerManager::LoadExploEffect(const char16_t* path)
{
    if (m_manager.Get() == nullptr || path == nullptr)
        return false;

    m_ExploEffect = Effekseer::Effect::Create(m_manager, path);

    return m_ExploEffect.Get() != nullptr;
}

bool EffekseerManager::LoadForceEffect(const char16_t* path)
{
    if (m_manager.Get() == nullptr || path == nullptr)
        return false;

    m_ForceEffect = Effekseer::Effect::Create(m_manager, path);

    return m_ForceEffect.Get() != nullptr;
}

bool EffekseerManager::LoadDeadEffect(const char16_t* path)
{
    if (m_manager.Get() == nullptr || path == nullptr)
        return false;

    m_DeadEffect = Effekseer::Effect::Create(m_manager, path);

    return m_DeadEffect.Get() != nullptr;
}

Effekseer::Handle EffekseerManager::Play(float x,float y,float z)
{
    if (m_manager.Get() == nullptr ||m_effect.Get() == nullptr)
    {
        return -1;
    }
    return RegisterDebugEffect(m_manager->Play(m_effect,x, y, z),__FUNCTION__);
}

Effekseer::Handle EffekseerManager::PlayTrailEffect(
    const DirectX::XMFLOAT3& position,
    float scale,
    float speed,
    float rotationY)
{
    if (m_manager.Get() == nullptr ||
        m_trailEffect.Get() == nullptr)
    {
        return -1;
    }

    const Effekseer::Handle handle =
        m_manager->Play(
            m_trailEffect,
            position.x,
            position.y,
            position.z
        );

    if (handle < 0)
        return -1;

    SetScale(handle, scale);

    SetSpeed(handle, speed);

    SetRotation(
        handle,
        0.0f,
        rotationY,
        0.0f
    );

    return RegisterDebugEffect(handle, __FUNCTION__);
}
Effekseer::Handle EffekseerManager::PlayDashEndEffect(
    const DirectX::XMFLOAT3& pos,
    float scale,
    float speed)
{
    if (m_manager.Get() == nullptr ||
        m_dashEndEffect.Get() == nullptr)
    {
        return -1;
    }

    const Effekseer::Handle handle = m_manager->Play(m_dashEndEffect,pos.x,pos.y,pos.z);

    if (handle < 0)
        return -1;

    SetScale(handle, scale);
    SetSpeed(handle, speed);

    return RegisterDebugEffect(handle, __FUNCTION__);
}

Effekseer::Handle EffekseerManager::PlayEnemyDeathEffect(
    const DirectX::XMFLOAT3& pos,
    float scale,
    float speed)
{
    if (m_manager.Get() == nullptr ||
        m_enemyDeathEffect.Get() == nullptr)
    {
        return -1;
    }

    if ((m_maxEnemyDeathHandles > 0 &&
         m_enemyDeathHandles.size() >= m_maxEnemyDeathHandles) ||
        (m_maxEnemyDeathsPerUpdate > 0 &&
         m_enemyDeathsThisUpdate >= m_maxEnemyDeathsPerUpdate))
    {
        return -1;
    }

    const Effekseer::Handle handle = m_manager->Play(
        m_enemyDeathEffect,
        pos.x,
        pos.y,
        pos.z
    );

    if (handle < 0)
        return -1;

    SetScale(handle, scale);
    SetSpeed(handle, speed);

    m_enemyDeathHandles.push_back(handle);
    ++m_enemyDeathsThisUpdate;
    return RegisterDebugEffect(handle, __FUNCTION__);
}

Effekseer::Handle EffekseerManager::PlayTrajectoryExplosionEffect(
    const DirectX::XMFLOAT3& pos, 
    float scale, 
    float speed)
{
    if (m_manager.Get() == nullptr ||
        m_trajectoryExplosionEffect.Get() == nullptr)
    {
        return -1;
    }

    const Effekseer::Handle handle = m_manager->Play(
        m_trajectoryExplosionEffect,
        pos.x,
        pos.y,
        pos.z
    );

    if (handle < 0)
        return -1;

    SetScale(handle, scale);
    SetSpeed(handle, speed);

    return RegisterDebugEffect(handle, __FUNCTION__);
}

Effekseer::Handle EffekseerManager::PlayDamageEffect(
    const DirectX::XMFLOAT3& pos, 
    float scale, 
    float speed)
{
    if (m_manager.Get() == nullptr ||
        m_damageEffect.Get() == nullptr)
    {
        return -1;
    }

    const Effekseer::Handle handle = m_manager->Play(
        m_damageEffect,
        pos.x,
        pos.y,
        pos.z
    );

    if (handle < 0)
        return -1;

    SetScale(handle, scale);
    SetSpeed(handle, speed);

    return RegisterDebugEffect(handle, __FUNCTION__);
}
Effekseer::Handle EffekseerManager::PlayHealEffect(const DirectX::XMFLOAT3& pos, float scale, float speed)
{
    if (m_manager.Get() == nullptr ||m_HealEffect.Get() == nullptr)
    {
        return -1;
    }

    const Effekseer::Handle handle = m_manager->Play(m_HealEffect,pos.x,pos.y,pos.z);

    if (handle < 0)
        return -1;

    SetScale(handle, scale);
    SetSpeed(handle, speed);

    return RegisterDebugEffect(handle, __FUNCTION__);
}
Effekseer::Handle EffekseerManager::PlayOverHeatEffect(const DirectX::XMFLOAT3& pos, float scale, float speed)
{
    if (m_manager.Get() == nullptr || m_OverHeatEffect.Get() == nullptr)
    {
        return -1;
    }

    const Effekseer::Handle handle = m_manager->Play(m_OverHeatEffect, pos.x, pos.y, pos.z);

    if (handle < 0)
        return -1;

    SetScale(handle, scale);
    SetSpeed(handle, speed);

    return RegisterDebugEffect(handle, __FUNCTION__);
}
Effekseer::Handle EffekseerManager::PlayDashEffect(const DirectX::XMFLOAT3& pos, float scale, float speed)
{
    if (m_manager.Get() == nullptr || m_DashEffect.Get() == nullptr)
    {
        return -1;
    }

    const Effekseer::Handle handle = m_manager->Play(m_DashEffect, pos.x, pos.y, pos.z);

    if (handle < 0)
        return -1;

    SetScale(handle, scale);
    SetSpeed(handle, speed);

    return RegisterDebugEffect(handle, __FUNCTION__);
}
Effekseer::Handle EffekseerManager::PlayExploEffect(const DirectX::XMFLOAT3& pos, float scale, float speed)
{
    if (m_manager.Get() == nullptr || m_ExploEffect.Get() == nullptr)
    {
        return -1;
    }

    const Effekseer::Handle handle = m_manager->Play(m_ExploEffect, pos.x, pos.y, pos.z);

    if (handle < 0)
        return -1;

    SetScale(handle, scale);
    SetSpeed(handle, speed);

    return RegisterDebugEffect(handle, __FUNCTION__);
}
Effekseer::Handle EffekseerManager::PlayForceEffect(const DirectX::XMFLOAT3& pos, float scale, float speed)
{
    if (m_manager.Get() == nullptr || m_ForceEffect.Get() == nullptr)
    {
        return -1;
    }

    const Effekseer::Handle handle = m_manager->Play(m_ForceEffect, pos.x, pos.y, pos.z);

    if (handle < 0)
        return -1;

    SetScale(handle, scale);
    SetSpeed(handle, speed);

    return RegisterDebugEffect(handle, __FUNCTION__);
}
Effekseer::Handle EffekseerManager::PlayDeadEffect(const DirectX::XMFLOAT3& pos, float scale, float speed)
{
    if (m_manager.Get() == nullptr || m_DeadEffect.Get() == nullptr)
    {
        return -1;
    }

    const Effekseer::Handle handle = m_manager->Play(m_DeadEffect, pos.x, pos.y, pos.z);

    if (handle < 0)
        return -1;

    SetScale(handle, scale);
    SetSpeed(handle, speed);

    return RegisterDebugEffect(handle, __FUNCTION__);
}
void EffekseerManager::SetPosition(Effekseer::Handle handle,const DirectX::XMFLOAT3& position)
{
    if (m_manager.Get() == nullptr || handle < 0)
        return;

    m_manager->SetLocation(handle,position.x,position.y,position.z);
}

void EffekseerManager::Update(float deltaTime)
{
    PROFILE_SCOPE("Effekseer.Update");
    
    if (m_manager.Get() == nullptr)
        return;

    if (deltaTime < 0.0f)
        deltaTime = 0.0f;

    // 極端なフレーム遅延を制限
    if (deltaTime > 0.1f)
        deltaTime = 0.1f;

    m_elapsedTime += deltaTime;
    
    // 秒 → 60FPS基準のフレーム単位
    m_manager->Update(deltaTime * 60.0f);

    // Prune after Update, not during Play (several kills may occur in one frame).
    m_enemyDeathHandles.erase(
        std::remove_if(m_enemyDeathHandles.begin(), m_enemyDeathHandles.end(),
            [this](Effekseer::Handle handle)
            {
                return !m_manager->Exists(handle);
            }),
        m_enemyDeathHandles.end());
    m_enemyDeathsThisUpdate = 0;

#ifdef _DEBUG
    m_debugTimer += deltaTime;
    if (m_debugTimer >= 1.0f)
    {
        m_debugTimer = 0.0f;
        // Also removes completed handles when printing is disabled.
        DrawDebugEffectCount();
    }
#endif
}


void EffekseerManager::Draw(Camera* camera)
{
    PROFILE_SCOPE("Effekseer.Draw");
    
    if (camera == nullptr ||
        m_manager.Get() == nullptr ||
        m_renderer.Get() == nullptr)
    {
        return;
    }

    // 転置していない行列を取得
    const DirectX::XMFLOAT4X4 view =
        camera->GetViewMatrix(false);

    const DirectX::XMFLOAT4X4 projection =
        camera->GetProjectionMatrix(false);

    Effekseer::Matrix44 efkView;
    Effekseer::Matrix44 efkProjection;

    static_assert(
        sizeof(view.m) == sizeof(efkView.Values),
        "View matrix size mismatch"
        );

    static_assert(
        sizeof(projection.m) ==
        sizeof(efkProjection.Values),
        "Projection matrix size mismatch"
        );

    // 行列をコピー
    std::memcpy(
        efkView.Values,
        view.m,
        sizeof(view.m)
    );

    std::memcpy(
        efkProjection.Values,
        projection.m,
        sizeof(projection.m)
    );

    // カメラ行列設定
    m_renderer->SetCameraMatrix(efkView);
    m_renderer->SetProjectionMatrix(efkProjection);

    // 描画開始
    if (auto* callback = m_renderer->GetDistortingCallback())
        static_cast<SceneDistortionCallback*>(callback)->BeginFrame();

    if (!m_renderer->BeginRendering())
        return;

    // Effekseerエフェクト描画
    m_manager->Draw();

    // 描画終了
    m_renderer->EndRendering();
}
void EffekseerManager::Stop(
    Effekseer::Handle handle)
{
    if (m_manager.Get() == nullptr ||
        handle < 0)
    {
        return;
    }

    m_manager->StopEffect(handle);
}

void EffekseerManager::SetScale(Effekseer::Handle handle, float scale)
{
    if (m_manager.Get() == nullptr || handle < 0)
        return;

    m_manager->SetScale(handle,scale,scale,scale);
}

void EffekseerManager::SetRotation(Effekseer::Handle handle,float x,float y,float z)
{
    if (m_manager.Get() == nullptr || handle < 0)
        return;

    m_manager->SetRotation(handle, x, y, z);
}
void EffekseerManager::SetSpeed(   Effekseer::Handle handle,float speed)
{
    if (m_manager.Get() == nullptr || handle < 0)
        return;

    m_manager->SetSpeed(handle, speed);
}
void EffekseerManager::SetLocation(
    Effekseer::Handle handle,
    const DirectX::XMFLOAT3& pos)
{
    if (handle < 0 || m_manager == nullptr)
        return;

    m_manager->SetLocation(
        handle,
        Effekseer::Vector3D(pos.x, pos.y, pos.z)
    );
}

Effekseer::Handle EffekseerManager::RegisterDebugEffect(
    Effekseer::Handle handle,
    const char* name)
{
#ifdef _DEBUG
    if (handle >= 0)
        m_debugEffects[handle] = name;
#else
    (void)name;
#endif

    return handle;
}
void EffekseerManager::DrawDebugEffectCount()
{
#ifdef _DEBUG
    PROFILE_SCOPE("Effekseer.DebugStats");

    if (m_manager.Get() == nullptr)
        return;

    struct EffectCount
    {
        int handles = 0;
        int instances = 0;
    };

    std::map<std::string, EffectCount> counts;

    for (auto it = m_debugEffects.begin();
         it != m_debugEffects.end();)
    {
        const auto handle = it->first;
        if (!m_manager->Exists(handle))
        {
            it = m_debugEffects.erase(it);
            continue;
        }

        if (m_debugOutputEnabled)
        {
            auto& count = counts[it->second];
            ++count.handles;
            count.instances += m_manager->GetInstanceCount(handle);
        }

        ++it;
    }

    if (!m_debugOutputEnabled)
        return;

    std::string report = "\n===== Effekseer Debug =====\n";

    for (const auto& pair : counts)
    {
        char buffer[256];
        sprintf_s(buffer,
            "%s : Handles %d / Instances %d\n",
            pair.first.c_str(),
            pair.second.handles,
            pair.second.instances);

        report += buffer;
    }

    OutputDebugStringA(report.c_str());
#endif
}
