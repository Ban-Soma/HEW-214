#include "FloorRenderer.h"
#include <DirectXTex/DirectXTex.h>
#include <algorithm>
#include <cmath>
#include "Profiler.h"
using namespace DirectX;

namespace
{
    enum { MapBase = 0, MapNormal = 1, MapRoughness = 2, MapMetallic = 3 };
    constexpr float SHADOW_RECEIVER_BIAS = 0.00012f;

    bool LoadPngSRV(const wchar_t* path, ID3D11ShaderResourceView** out, bool dataMap)
    {
        *out = nullptr;
        TexMetadata meta = {};
        ScratchImage scratch;
        // Base color is authored in display sRGB; normal/roughness/metal are data.
        HRESULT hr = LoadFromWICFile(path,
            dataMap ? WIC_FLAGS_IGNORE_SRGB : WIC_FLAGS_FORCE_SRGB, &meta, scratch);
        if (FAILED(hr)) return false;
        if (!dataMap && !scratch.OverrideFormat(MakeSRGB(scratch.GetMetadata().format)))
            return false;
        meta = scratch.GetMetadata();

        ScratchImage mipChain;
        if (meta.mipLevels == 1 && (meta.width > 1 || meta.height > 1) &&
            SUCCEEDED(GenerateMipMaps(scratch.GetImages(), scratch.GetImageCount(),
                meta, TEX_FILTER_DEFAULT, 0, mipChain)))
        {
            hr = CreateShaderResourceView(GetDevice(), mipChain.GetImages(),
                mipChain.GetImageCount(), mipChain.GetMetadata(), out);
            if (SUCCEEDED(hr)) return true;
            if (*out) { (*out)->Release(); *out = nullptr; }
        }

        hr = CreateShaderResourceView(GetDevice(), scratch.GetImages(),
            scratch.GetImageCount(), scratch.GetMetadata(), out);
        return SUCCEEDED(hr);
    }

    const char* kVS = R"HLSL(
        cbuffer Matrices : register(b0)
        {
            float4x4 world;
            float4x4 view;
            float4x4 projection;
        };
        struct VS_IN { float3 pos : POSITION0; float2 uv : TEXCOORD0; };
        struct VS_OUT
        {
            float4 pos : SV_POSITION;
            float3 worldPos : TEXCOORD1;
        };
        VS_OUT main(VS_IN input)
        {
            VS_OUT output;
            float4 p = mul(float4(input.pos, 1.0f), world);
            output.worldPos = p.xyz;
            output.pos = mul(mul(p, view), projection);
            return output;
        }
    )HLSL";

    const char* kPS = R"HLSL(
        Texture2D baseMap      : register(t0);
        Texture2D normalMap    : register(t1);
        Texture2D roughnessMap : register(t2);
        Texture2D metallicMap  : register(t3);
        SamplerState linearSampler : register(s0);
        TextureCube environmentMap : register(t4);
        SamplerState cubeSampler : register(s1);
        Texture2D<float> shadowDepth[8] : register(t5);
        SamplerComparisonState shadowSampler : register(s2);

        cbuffer FloorParams : register(b0)
        {
            float4 baseColor;
            float4 settings;       // x tileSize, y seamWidth, z tileVariation, w normalStrength
            float4 material;       // x roughness multiplier, y metallic multiplier, z light intensity, w ambient
            float4 cameraPos;
            float4 lightDirection; // direction from floor to light
            float4 lightColor;
            float4 reflection; // x ambient reflection, y strip reflection, z wall inner extent, w contact width
            float4 ibl; // x diffuse, y specular, z maxMip, w enabled
            float4 probeCenter;
            float4 probeMin;
            float4 probeMax;
        };
        struct ElectricLight
        {
            float4 positionRadius;
            float4 colorIntensity;
        };
        cbuffer ElectricLights : register(b1)
        {
            float4 electricCount; // x: 光源数
            ElectricLight electricLights[8];
        };
        struct SceneLight
        {
            float4 positionRadius;
            float4 colorIntensity;
            float4 directionInner; // xyz light direction, w cos(inner angle)
            float4 outerType;      // x cos(outer angle), y 0=point, 1=spot
        };
        cbuffer SceneLights : register(b2)
        {
            float4 sceneCount;
            SceneLight sceneLights[8];
        };
        cbuffer ShadowParams : register(b3)
        {
            float4x4 lightViewProj[8];
            float4 shadowSettings[8]; // enabled, strength, texelSize, normalBias
        };
        struct PS_IN { float4 pos : SV_POSITION; float3 worldPos : TEXCOORD1; };
        float ComputeSpotVisibility(float3 worldPos, int index)
        {
            if (shadowSettings[index].x < 0.5f) return 1.0f;
            float4 clip = mul(float4(worldPos, 1), lightViewProj[index]);
            if (clip.w <= 0.0001f) return 1.0f;
            float3 ndc = clip.xyz / clip.w;
            float2 uv = float2(ndc.x * 0.5f + 0.5f, 0.5f - ndc.y * 0.5f);
            if (any(uv < 0.0f) || any(uv > 1.0f) || ndc.z < 0.0f || ndc.z > 1.0f)
                return 1.0f;
            float visibility = 0.0f;
            [unroll] for (int y=-1; y<=1; ++y)
            [unroll] for (int x=-1; x<=1; ++x)
            {
                visibility += shadowDepth[index].SampleCmpLevelZero(
                    shadowSampler, uv + float2(x,y)*shadowSettings[index].z,
                    ndc.z - shadowSettings[index].w);
            }
            return lerp(1.0f, visibility / 9.0f, saturate(shadowSettings[index].y));
        }
        static const float PI = 3.14159265359f;

        float TileHash(float2 p)
        {
            return frac(sin(dot(p, float2(127.1f, 311.7f))) * 43758.5453f);
        }
        float D_GGX(float NoH, float rough)
        {
            float a = rough * rough;
            float a2 = a * a;
            float denom = NoH * NoH * (a2 - 1.0f) + 1.0f;
            return a2 / max(PI * denom * denom, 1e-5f);
        }
        float G_Schlick(float NoX, float rough)
        {
            float k = (rough + 1.0f);
            k = k * k / 8.0f;
            return NoX / max(NoX * (1.0f - k) + k, 1e-5f);
        }
        float3 F_Schlick(float VoH, float3 F0)
        {
            return F0 + (1.0f - F0) * pow(1.0f - VoH, 5.0f);
        }

        float3 EvaluatePointLight(ElectricLight lightData, float3 surfacePos,
                                  float3 N, float3 V, float3 albedo,
                                  float3 F0, float rough, float metal, float NoV)
        {
            float radius = lightData.positionRadius.w;
            if (radius <= 0.0f || lightData.colorIntensity.w <= 0.0f)
                return float3(0, 0, 0);

            float3 toLight = lightData.positionRadius.xyz - surfacePos;
            float distanceToLight = length(toLight);
            if (distanceToLight >= radius) return float3(0, 0, 0);

            float3 L = toLight / max(distanceToLight, 0.001f);
            float NoL = saturate(dot(N, L));
            if (NoL <= 0.0f) return float3(0, 0, 0);

            float x = distanceToLight / radius;
            float falloff = pow(saturate(1.0f - x * x), 2.0f);
            float attenuation = falloff / (1.0f + distanceToLight * distanceToLight);

            float3 H = normalize(V + L);
            float NoH = saturate(dot(N, H));
            float VoH = saturate(dot(V, H));
            float3 F = F_Schlick(VoH, F0);
            float D = D_GGX(NoH, rough);
            float G = G_Schlick(NoV, rough) * G_Schlick(NoL, rough);
            float3 specular = (D * G * F) / max(4.0f * NoV * NoL, 0.001f);
            float3 diffuse = (1.0f - F) * (1.0f - metal) * albedo / PI;
            float3 radiance = lightData.colorIntensity.rgb *
                              lightData.colorIntensity.w * attenuation;
            return (diffuse + specular) * radiance * NoL;
        }

        float3 EvaluateSceneLight(SceneLight lightData, float3 surfacePos,
                                  float3 N, float3 V, float3 albedo,
                                  float3 F0, float rough, float metal, float NoV)
        {
            float radius = lightData.positionRadius.w;
            if (radius <= 0.0f || lightData.colorIntensity.w <= 0.0f)
                return float3(0.0f,0.0f,0.0f);
            float3 toLight = lightData.positionRadius.xyz - surfacePos;
            float d = length(toLight);
            if (d >= radius) return float3(0.0f,0.0f,0.0f);
            float3 L = toLight / max(d, 0.001f);
            float NoL = saturate(dot(N,L));
            if (NoL <= 0.0f) return float3(0.0f,0.0f,0.0f);

            // Point light has angular factor 1. Spot light direction is light -> surface.
            float angular = 1.0f;
            if (lightData.outerType.y > 0.5f)
            {
                float3 lightToSurface = -L;
                float cosTheta = dot(lightToSurface, lightData.directionInner.xyz);
                float cosOuter = lightData.outerType.x;
                float cosInner = lightData.directionInner.w;
                float a = saturate((cosTheta - cosOuter) / max(cosInner - cosOuter, 1e-4f));
                angular = a * a * (3.0f - 2.0f * a);
            }
            if (angular <= 0.0f) return float3(0.0f,0.0f,0.0f);

            float x = d / radius;
            float fade = pow(saturate(1.0f - x * x), 2.0f);
            float attenuation = fade / (1.0f + d*d);
            float3 H = normalize(V + L);
            float NoH = saturate(dot(N,H));
            float VoH = saturate(dot(V,H));
            float3 F = F_Schlick(VoH,F0);
            float D = D_GGX(NoH,rough);
            float G = G_Schlick(NoV,rough) * G_Schlick(NoL,rough);
            float3 specular = (D*G*F) / max(4.0f*NoV*NoL,0.001f);
            float3 diffuse = (1.0f-F) * (1.0f-metal) * albedo / PI;
            float3 radiance = lightData.colorIntensity.rgb *
                              lightData.colorIntensity.w * attenuation * angular;
            return (diffuse + specular) * radiance * NoL;
        }

 
        float3 BoxProjectedDirection(float3 worldPos, float3 R)
        {
            // Signed reciprocal: avoid division by zero without flipping signs.
            float3 safeR = float3(abs(R.x) < 1e-5f ? (R.x < 0 ? -1e-5f : 1e-5f) : R.x,
                                  abs(R.y) < 1e-5f ? (R.y < 0 ? -1e-5f : 1e-5f) : R.y,
                                  abs(R.z) < 1e-5f ? (R.z < 0 ? -1e-5f : 1e-5f) : R.z);
            float3 a = (probeMin.xyz - worldPos) / safeR;
            float3 b = (probeMax.xyz - worldPos) / safeR;
            float3 farT = max(a, b);
            float t = min(farT.x, min(farT.y, farT.z));
            // Outside the box: non-box-projected fallback.
            if (any(worldPos < probeMin.xyz) || any(worldPos > probeMax.xyz) || t <= 0)
                return R;
            return normalize(worldPos + t * R - probeCenter.xyz);
        }

        float4 main(PS_IN input) : SV_TARGET0
        {
            float2 tileCoord = input.worldPos.xz / max(settings.x, 0.01f);
            float2 cellId = floor(tileCoord);
            
            float2 uv = tileCoord;

            float3 albedo = baseMap.Sample(linearSampler, uv).rgb * baseColor.rgb;
            albedo *= 1.0f + (TileHash(cellId) - 0.5f) * settings.z;
            float rough = clamp(roughnessMap.Sample(linearSampler, uv).r * material.x, 0.08f, 1.0f);
            float metal = saturate(metallicMap.Sample(linearSampler, uv).r * material.y);

            
            float3 tangentNormal = normalMap.Sample(linearSampler, uv).xyz * 2.0f - 1.0f;
            float3 N = normalize(float3(tangentNormal.x * settings.w,
                                         max(tangentNormal.z, 0.05f),
                                         tangentNormal.y * settings.w));
            float3 V = normalize(cameraPos.xyz - input.worldPos);
            float3 L = normalize(lightDirection.xyz);
            float3 H = normalize(V + L);
            float NoL = saturate(dot(N, L));
            float NoV = max(dot(N, V), 0.001f);
            float NoH = saturate(dot(N, H));
            float VoH = saturate(dot(V, H));

            float3 F0 = lerp(float3(0.04f, 0.04f, 0.04f), albedo, metal);
            float3 F = F_Schlick(VoH, F0);
            float D = D_GGX(NoH, rough);
            float G = G_Schlick(NoV, rough) * G_Schlick(NoL, rough);
            float3 specular = (D * G * F) / max(4.0f * NoV * max(NoL, 0.001f), 0.001f);
            float3 diffuse = (1.0f - F) * (1.0f - metal) * albedo / PI;

            
            // Approximate ambient contact shadow at the inner wall planes.
            float ambientVisibility = 1.0f;
            if (reflection.w > 0.0f)
            {
                float edgeDistance = reflection.z - max(abs(input.worldPos.x), abs(input.worldPos.z));
                ambientVisibility = lerp(0.50f, 1.0f,
                    smoothstep(0.0f, reflection.w, edgeDistance));
            }
            // One ambient fill plus one IBL contribution; no duplicate albedo add.
            float3 ambient = albedo * material.w * (0.50f + 0.50f * (1.0f - metal));
            float3 result = ambient * ambientVisibility
                + (diffuse + specular) * lightColor.rgb * material.z * NoL;
            if (ibl.w > 0.5f)
            {
                // Environment textures are interpreted as LINEAR by the sRGB SRV.
                // This diffuse term is a blurred-cubemap APPROXIMATION of irradiance.
                float3 diffuseEnv = environmentMap.SampleLevel(cubeSampler, N, ibl.z).rgb;
                float3 Ribl = reflect(-V, N);
                float3 dir = BoxProjectedDirection(input.worldPos, Ribl);
                float3 prefiltered = environmentMap.SampleLevel(cubeSampler, dir,
                                      saturate(rough) * ibl.z).rgb;
                float3 Fresnel = F_Schlick(NoV, F0);
                float3 envDiffuse = diffuseEnv * albedo * (1.0f-metal) * ibl.x;
                float3 envSpecular = prefiltered * Fresnel * (1.0f - 0.35f*rough) * ibl.y;
                
                result += (envDiffuse + envSpecular) * ambientVisibility;
            }

            // 簡易的な環境鏡面反射（実景の映り込みではない）。
            // 視線の反射方向とroughnessによって周囲の照明の見え方を変える。
            float3 R = reflect(-V, N);
            float sky = saturate(R.y * 0.5f + 0.5f);
            float3 envColor = lerp(float3(0.035f, 0.046f, 0.062f),
                                   float3(0.23f, 0.29f, 0.35f), sky);
            float3 envFresnel = F_Schlick(NoV, F0);
            float roughReflect = 1.0f - rough * 0.45f;
            result += envColor * envFresnel * roughReflect * reflection.x;

            // 研究施設の天井にある細長い照明を「反射したように」近似。
            // roughnessが大きいとハイライトも太く、薄くなる。
            float stripWidth = 0.04f + rough * 0.38f;
            float stripDist = abs(R.x - 0.12f);
            float strip = exp(-pow(stripDist / stripWidth, 2.0f));
            strip *= saturate(R.y * 1.6f + 0.1f);
            float stripAmplitude = (1.0f - 0.65f * rough);
            result += float3(0.54f, 0.68f, 0.81f) *
                      envFresnel * strip * stripAmplitude * reflection.y;

            // ワールド座標に固定された常設点光源。
            // 電撃ライトと完全に別枠なので、撃破時に消えたり数を奪い合ったりしない。
            [unroll]
            for (int i = 0; i < 8; ++i)
            {
                float visibility = ComputeSpotVisibility(input.worldPos, i);
                result += EvaluateSceneLight(sceneLights[i], input.worldPos,
                                             N, V, albedo, F0, rough, metal, NoV) * visibility;
            }
            // 電撃による一時的な点光源。
            [loop]
            for (int i = 0; i < (int)electricCount.x; ++i)
            {
                result += EvaluatePointLight(electricLights[i], input.worldPos,
                                             N, V, albedo, F0, rough, metal, NoV);
            }

            // タイルの継ぎ目はPBRテクスチャに収録。二重描画しない。
            return float4(max(result, 0.0f), 1.0f);
        }
    )HLSL";
}

FloorRenderer::~FloorRenderer() { Uninit(); }

bool FloorRenderer::Init(float width, float depth, float floorY)
{
    Uninit();
    ClearStaticLights();
    if (!GetDevice() || width <= 0 || depth <= 0) return false;

    m_vs = new VertexShader();
    m_ps = new PixelShader();
    if (FAILED(m_vs->Compile(kVS)) || FAILED(m_ps->Compile(kPS)))
    {
        Uninit(); return false;
    }

    const float x = width * 0.5f, z = depth * 0.5f;
    const Vertex vertices[6] =
    {
        {{-x, floorY, -z}, {0, 0}}, {{ x, floorY, -z}, {1, 0}},
        {{-x, floorY,  z}, {0, 1}}, {{-x, floorY,  z}, {0, 1}},
        {{ x, floorY, -z}, {1, 0}}, {{ x, floorY,  z}, {1, 1}}
    };
    D3D11_BUFFER_DESC vb = {};
    vb.ByteWidth = sizeof(vertices);
    vb.Usage = D3D11_USAGE_IMMUTABLE;
    vb.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA init = {};
    init.pSysMem = vertices;
    if (FAILED(GetDevice()->CreateBuffer(&vb, &init, &m_vb)))
    {
        Uninit(); return false;
    }

    D3D11_DEPTH_STENCIL_DESC ds = {};
    ds.DepthEnable = TRUE;
    ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    ds.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(GetDevice()->CreateDepthStencilState(&ds, &m_depthState)))
    {
        Uninit(); return false;
    }

    D3D11_RASTERIZER_DESC rs = {};
    rs.FillMode = D3D11_FILL_SOLID;
    rs.CullMode = D3D11_CULL_NONE;
    rs.DepthClipEnable = TRUE;
    if (FAILED(GetDevice()->CreateRasterizerState(&rs, &m_rasterState)))
    {
        Uninit(); return false;
    }

    D3D11_BLEND_DESC bs = {};
    bs.RenderTarget[0].BlendEnable = FALSE;
    bs.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(GetDevice()->CreateBlendState(&bs, &m_opaqueBlend)))
    {
        Uninit(); return false;
    }

    D3D11_SAMPLER_DESC smp = {};
    // Anisotropic filtering for the four floor material maps.
    smp.Filter = D3D11_FILTER_ANISOTROPIC;
    smp.MaxAnisotropy = 8;
    smp.ComparisonFunc = D3D11_COMPARISON_NEVER;
    smp.AddressU = smp.AddressV = smp.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    smp.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(GetDevice()->CreateSamplerState(&smp, &m_sampler)))
    {
        Uninit(); return false;
    }
    // Keep the reflection cube sampler independent.
    smp.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    smp.MaxAnisotropy = 1;
    smp.AddressU = smp.AddressV = smp.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    if (FAILED(GetDevice()->CreateSamplerState(&smp, &m_cubeSampler)))
    {
        Uninit(); return false;
    }
    D3D11_SAMPLER_DESC shadowSmp = {};
    shadowSmp.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    shadowSmp.AddressU = shadowSmp.AddressV = shadowSmp.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
    shadowSmp.BorderColor[0] = shadowSmp.BorderColor[1] = shadowSmp.BorderColor[2] = shadowSmp.BorderColor[3] = 1.0f;
    shadowSmp.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
    shadowSmp.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(GetDevice()->CreateSamplerState(&shadowSmp, &m_shadowSampler)))
    {
        Uninit(); return false;
    }

    const wchar_t* paths[4] =
    {
        L"Assets/Texture/floor_basecolor.png",
        L"Assets/Texture/floor_normal.png",
        L"Assets/Texture/floor_roughness.png",
        L"Assets/Texture/floor_metallic.png"
    };
    for (int i = 0; i < 4; ++i)
    {
        if (!LoadPngSRV(paths[i], &m_maps[i], i != MapBase))
        {
            Uninit(); return false;
        }
    }

    m_params.baseColor = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
    m_params.settings = XMFLOAT4(5.0f, 0.015f, 0.075f, 0.7f);
    m_params.material = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f); 
    m_params.cameraPos = XMFLOAT4(0, 4, -5, 1);
    m_params.lightDirection = XMFLOAT4(-0.4f, 0.85f, -0.3f, 0);
    m_params.lightColor = XMFLOAT4(1.0f, 0.97f, 0.93f, 1);
    m_params.reflection = XMFLOAT4(0.0f, 0.0f, 0, 0); 
    m_params.ibl = XMFLOAT4(0.45f, 0.9f, 7.0f, 0.0f);
    for (size_t i = 0; i < 8; ++i)
    {
        XMStoreFloat4x4(&m_shadowParams.lightViewProj[i], XMMatrixIdentity());
        m_shadowParams.settings[i] = XMFLOAT4(0, 1, 1.0f / 1024.0f, SHADOW_RECEIVER_BIAS);
    }
    m_params.probeCenter = XMFLOAT4(0, 3, 0, 0);
    m_params.probeMin = XMFLOAT4(-25, 0, -25, 0);
    m_params.probeMax = XMFLOAT4(25, 9, 25, 0);
    return true;
}

void FloorRenderer::Uninit()
{
    for (int i = 0; i < 4; ++i) SAFE_RELEASE(m_maps[i]);
    SAFE_RELEASE(m_shadowSampler);
    SAFE_RELEASE(m_cubeSampler);
    SAFE_RELEASE(m_sampler);
    SAFE_RELEASE(m_opaqueBlend);
    SAFE_RELEASE(m_rasterState);
    SAFE_RELEASE(m_depthState);
    SAFE_RELEASE(m_vb);
    SAFE_DELETE(m_ps);
    SAFE_DELETE(m_vs);
}

bool FloorRenderer::AddStaticLight(const XMFLOAT3& worldPosition, float radius,
    float intensity, const XMFLOAT3& color)
{
    // Backward-compatible wrapper. New code should use SceneLightManager directly.
    if (!m_legacyLights.AddPointLight(worldPosition, radius, intensity, color)) return false;
    m_sceneLights = m_legacyLights.GetBuffer();
    return true;
}

void FloorRenderer::ClearStaticLights()
{
    m_legacyLights.Clear();
    m_sceneLights = {};
}

void FloorRenderer::SetSceneLights(const SceneLightManager& lights)
{
    m_sceneLights = lights.GetBuffer();
}

void FloorRenderer::SetElectricLights(const ElectricLightGPU* lights, size_t count)
{
    m_electric = {};
    if (!lights) return;
    count = (std::min)(count, ElectricLightManager::MaxShaderLights);
    m_electric.count.x = static_cast<float>(count);
    for (size_t i = 0; i < count; ++i) m_electric.lights[i] = lights[i];
}

void FloorRenderer::SetTileSize(float size)
{
    if (size > 0.01f) m_params.settings.x = size;
}

void FloorRenderer::SetMaterial(float roughnessMultiplier, float metallicMultiplier)
{
    m_params.material.x = (std::max)(0.05f, roughnessMultiplier);
    m_params.material.y = (std::max)(0.0f, metallicMultiplier);
}

void FloorRenderer::SetBaseLighting(float directionalStrength, float ambientStrength)
{
    m_params.material.z = (std::max)(0.0f, directionalStrength);
    m_params.material.w = (std::max)(0.0f, ambientStrength);
}

void FloorRenderer::SetReflection(float ambientSpecular, float stripIntensity)
{
    m_params.reflection.x = (std::max)(0.0f, ambientSpecular);
    m_params.reflection.y = (std::max)(0.0f, stripIntensity);
}

void FloorRenderer::SetWallContact(float innerHalfExtent, float width)
{
    m_params.reflection.z = (std::max)(0.0f, innerHalfExtent);
    m_params.reflection.w = (std::max)(0.0f, width);
}

void FloorRenderer::SetReflectionProbe(const RoomReflectionProbe* probe)
{
    m_probe = probe;
    m_params.ibl.w = (probe && probe->GetSRV()) ? 1.0f : 0.0f;
}

void FloorRenderer::SetIBLStrength(float diffuseStrength, float specularStrength)
{
    m_params.ibl.x = (std::max)(0.0f, diffuseStrength);
    m_params.ibl.y = (std::max)(0.0f, specularStrength);
}

void FloorRenderer::SetProbeBox(const XMFLOAT3& center, const XMFLOAT3& halfExtents)
{
    m_params.probeCenter = XMFLOAT4(center.x, center.y, center.z, 0);
    const float hx = (std::max)(0.1f, halfExtents.x);
    const float hy = (std::max)(0.1f, halfExtents.y);
    const float hz = (std::max)(0.1f, halfExtents.z);
    m_params.probeMin = XMFLOAT4(center.x - hx, center.y - hy, center.z - hz, 0);
    m_params.probeMax = XMFLOAT4(center.x + hx, center.y + hy, center.z + hz, 0);
}

void FloorRenderer::SetSceneShadows(const SceneShadowManager* shadows)
{
    m_sceneShadows = shadows;
    m_shadowMap = nullptr;
}

void FloorRenderer::SetSpotShadowMap(const SpotShadowMap* shadow, float strength)
{
    m_shadowMap = shadow;
    m_sceneShadows = nullptr;
    m_shadowParams.settings[0].y = (std::max)(0.0f, (std::min)(strength, 1.0f));
}

void FloorRenderer::Draw(const XMFLOAT4X4& view, const XMFLOAT4X4& projection,
    const XMFLOAT3& cameraWorldPos)
{
    
    if (!m_vs || !m_ps || !m_vb || !m_sampler || !GetContext()) return;
    ID3D11DeviceContext* ctx = GetContext();

    ID3D11BlendState* oldBlend = nullptr;
    ID3D11DepthStencilState* oldDepth = nullptr;
    ID3D11RasterizerState* oldRaster = nullptr;
    ID3D11Buffer* oldVB = nullptr;
    ID3D11InputLayout* oldLayout = nullptr;
    ID3D11VertexShader* oldVS = nullptr;
    ID3D11PixelShader* oldPS = nullptr;
    ID3D11Buffer* oldVSCB = nullptr;
    ID3D11Buffer* oldPSCB[4] = {};
    ID3D11ShaderResourceView* oldSRVs[13] = {};
    ID3D11SamplerState* oldSamplers[3] = {};
    FLOAT oldBlendFactor[4] = {};
    UINT oldMask = 0, oldStencil = 0, oldStride = 0, oldOffset = 0;
    D3D11_PRIMITIVE_TOPOLOGY oldTopology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;

    ctx->OMGetBlendState(&oldBlend, oldBlendFactor, &oldMask);
    ctx->OMGetDepthStencilState(&oldDepth, &oldStencil);
    ctx->RSGetState(&oldRaster);
    ctx->IAGetVertexBuffers(0, 1, &oldVB, &oldStride, &oldOffset);
    ctx->IAGetInputLayout(&oldLayout);
    ctx->IAGetPrimitiveTopology(&oldTopology);
    ctx->VSGetShader(&oldVS, nullptr, nullptr);
    ctx->PSGetShader(&oldPS, nullptr, nullptr);
    ctx->VSGetConstantBuffers(0, 1, &oldVSCB);
    ctx->PSGetConstantBuffers(0, 4, oldPSCB);
    ctx->PSGetShaderResources(0, 13, oldSRVs);
    ctx->PSGetSamplers(0, 3, oldSamplers);

    const FLOAT blendFactor[4] = {};
    ctx->OMSetBlendState(m_opaqueBlend, blendFactor, 0xffffffff);
    ctx->OMSetDepthStencilState(m_depthState, 0);
    ctx->RSSetState(m_rasterState);
    UINT stride = sizeof(Vertex), offset = 0;
    ctx->IASetVertexBuffers(0, 1, &m_vb, &stride, &offset);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    XMFLOAT4X4 matrices[3];
    XMStoreFloat4x4(&matrices[0], XMMatrixIdentity());
    matrices[1] = view;
    matrices[2] = projection;
    m_vs->WriteBuffer(0, matrices);

    m_params.cameraPos = XMFLOAT4(cameraWorldPos.x, cameraWorldPos.y, cameraWorldPos.z, 1);
    m_params.ibl.w = (m_probe && m_probe->GetSRV()) ? 1.0f : 0.0f;
    if (m_probe && m_probe->GetSRV()) m_params.ibl.z = (float)(m_probe->GetMipCount() - 1);
    m_ps->WriteBuffer(0, &m_params);
    m_ps->WriteBuffer(1, &m_electric);
    m_ps->WriteBuffer(2, &m_sceneLights);
    ID3D11ShaderResourceView* shadowSRVs[8] = {};
    for (size_t i = 0; i < 8; ++i)
    {
        const SpotShadowMap* map = m_sceneShadows ? m_sceneShadows->GetShadow(i)
            : (i == 0 ? m_shadowMap : nullptr);
        const bool enabled = map && map->GetSRV();
        m_shadowParams.settings[i].x = enabled ? 1.0f : 0.0f;
        if (enabled)
        {
            m_shadowParams.lightViewProj[i] = map->GetLightViewProjection();
            m_shadowParams.settings[i].z = 1.0f / (float)map->GetResolution();
            if (m_sceneShadows) m_shadowParams.settings[i].y = m_sceneShadows->GetStrength(i);
        }
        shadowSRVs[i] = enabled ? map->GetSRV() : nullptr;
    }
    m_ps->WriteBuffer(3, &m_shadowParams);
    m_vs->Bind();
    m_ps->Bind();
    // Shader::Bind() may set its own SRVs, so bind material maps AFTER it.
    ctx->PSSetShaderResources(0, 4, m_maps);
    ID3D11ShaderResourceView* probeSRV = m_probe ? m_probe->GetSRV() : nullptr;
    ctx->PSSetShaderResources(4, 1, &probeSRV);
    ctx->PSSetShaderResources(5, 8, shadowSRVs);
    ID3D11SamplerState* samplers[3] = { m_sampler, m_cubeSampler, m_shadowSampler };
    ctx->PSSetSamplers(0, 3, samplers);
    ctx->Draw(6, 0);

    // Restore all states changed here. OM/IA/VS/PS state are COM references.
    ctx->PSSetShaderResources(0, 13, oldSRVs);
    ctx->PSSetSamplers(0, 3, oldSamplers);
    ctx->OMSetBlendState(oldBlend, oldBlendFactor, oldMask);
    ctx->OMSetDepthStencilState(oldDepth, oldStencil);
    ctx->RSSetState(oldRaster);
    ctx->IASetVertexBuffers(0, 1, &oldVB, &oldStride, &oldOffset);
    ctx->IASetInputLayout(oldLayout);
    ctx->IASetPrimitiveTopology(oldTopology);
    ctx->VSSetShader(oldVS, nullptr, 0);
    ctx->PSSetShader(oldPS, nullptr, 0);
    ctx->VSSetConstantBuffers(0, 1, &oldVSCB);
    ctx->PSSetConstantBuffers(0, 4, oldPSCB);

    for (int i = 0; i < 13; ++i) SAFE_RELEASE(oldSRVs[i]);
    for (auto& sampler : oldSamplers) SAFE_RELEASE(sampler);
    for (auto& cb : oldPSCB) SAFE_RELEASE(cb);
    SAFE_RELEASE(oldVSCB);
    SAFE_RELEASE(oldPS);
    SAFE_RELEASE(oldVS);
    SAFE_RELEASE(oldLayout);
    SAFE_RELEASE(oldVB);
    SAFE_RELEASE(oldRaster);
    SAFE_RELEASE(oldDepth);
    SAFE_RELEASE(oldBlend);
}
