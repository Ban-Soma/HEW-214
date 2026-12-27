#pragma once
#include "Shader.h"
#include <DirectXMath.h>
#include "ElectricLightManager.h"
#include "SceneLightManager.h"
#include "RoomReflectionProbe.h"
#include "SpotShadowMap.h"
#include "SceneShadowManager.h"

// Floor renderer, phase 2: material textures + simplified GGX direct lighting.
// Does not own the game's camera or scene render targets.
class FloorRenderer
{
public:
    FloorRenderer() = default;
    ~FloorRenderer();
    FloorRenderer(const FloorRenderer&) = delete;
    FloorRenderer& operator=(const FloorRenderer&) = delete;

    bool Init(float width = 100.0f, float depth = 100.0f, float floorY = 0.5f);
    void Uninit();
    void Draw(const DirectX::XMFLOAT4X4& view,
        const DirectX::XMFLOAT4X4& projection,
        const DirectX::XMFLOAT3& cameraWorldPos);
    // ワールド座標に固定する点光源。Init後に登録し、必要時のみ更新する。
    // 9個目以降は登録できず false を返す。
    static constexpr size_t MaxStaticLights = 8;
    bool AddStaticLight(const DirectX::XMFLOAT3& worldPosition,
        float radius, float intensity,
        const DirectX::XMFLOAT3& color = DirectX::XMFLOAT3(1.0f, 1.0f, 1.0f));
    void ClearStaticLights();
    // Preferred: scene-wide shared lights (points + spots), same manager can drive model shaders.
    void SetSceneLights(const SceneLightManager& lights);
    // 光源データは描画直前に渡す。Drawごとに最大8個だけ使用。
    void SetElectricLights(const ElectricLightGPU* lights, size_t count);
    void SetTileSize(float size);
    void SetMaterial(float roughnessMultiplier, float metallicMultiplier);
    // fixed directional and base ambient strengths; defaults: 0, 0.22
    void SetBaseLighting(float directionalStrength, float ambientStrength);
    // 簡易環境反射。実際の風景の映り込みではない。
    void SetReflection(float ambientSpecular, float stripIntensity);
    // Cheap ambient-only contact darkening for this square arena.
    void SetWallContact(float innerHalfExtent, float width);
    // IBL: reflection probe is owned by SceneGame, not by FloorRenderer.
    void SetReflectionProbe(const RoomReflectionProbe* probe);
    void SetIBLStrength(float diffuseStrength, float specularStrength);
    // Preferred: supports shadows for every registered spotlight.
    void SetSceneShadows(const SceneShadowManager* shadows);
    // Legacy single-map API (only first light); do not combine with SetSceneShadows.
    void SetSpotShadowMap(const SpotShadowMap* shadow, float strength = 1.0f);
    void SetProbeBox(const DirectX::XMFLOAT3& center,
        const DirectX::XMFLOAT3& halfExtents);

private:
    struct Vertex
    {
        DirectX::XMFLOAT3 position;
        DirectX::XMFLOAT2 uv;
    };
    struct FloorParams
    {
        DirectX::XMFLOAT4 baseColor;
        DirectX::XMFLOAT4 settings; // tile size, seam width, tile variation, normal strength
        DirectX::XMFLOAT4 material; // roughness multiplier, metallic multiplier, light strength, ambient
        DirectX::XMFLOAT4 cameraPos;
        DirectX::XMFLOAT4 lightDirection; // xyz points FROM surface TO light
        DirectX::XMFLOAT4 lightColor;
        DirectX::XMFLOAT4 reflection; // x: ambient specular, y: strip intensity, z: inner extent, w: contact width
        DirectX::XMFLOAT4 ibl; // x diffuse strength, y spec strength, z max mip, w enabled
        DirectX::XMFLOAT4 probeCenter;
        DirectX::XMFLOAT4 probeMin;
        DirectX::XMFLOAT4 probeMax;
    };
    struct alignas(16) ShadowParams
    {
        DirectX::XMFLOAT4X4 lightViewProj[8];
        DirectX::XMFLOAT4 settings[8]; // enabled, strength, texelSize, normalBias
    };
    ShadowParams m_shadowParams = {};
    const SpotShadowMap* m_shadowMap = nullptr;
    const SceneShadowManager* m_sceneShadows = nullptr;
    ID3D11SamplerState* m_shadowSampler = nullptr;
    struct alignas(16) ElectricLightBuffer
    {
        DirectX::XMFLOAT4 count;
        ElectricLightGPU lights[ElectricLightManager::MaxShaderLights];
    };
    ElectricLightBuffer m_electric = {};
    SceneLightBuffer m_sceneLights = {};
    SceneLightManager m_legacyLights; // compatibility with AddStaticLight()
    VertexShader* m_vs = nullptr;
    PixelShader* m_ps = nullptr;
    ID3D11Buffer* m_vb = nullptr;
    ID3D11DepthStencilState* m_depthState = nullptr;
    ID3D11RasterizerState* m_rasterState = nullptr;
    ID3D11BlendState* m_opaqueBlend = nullptr;
    ID3D11ShaderResourceView* m_maps[4] = {};
    ID3D11SamplerState* m_sampler = nullptr;
    FloorParams m_params = {};
    const RoomReflectionProbe* m_probe = nullptr;
    ID3D11SamplerState* m_cubeSampler = nullptr;
};
