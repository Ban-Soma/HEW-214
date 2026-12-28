#pragma once

#include <DirectXMath.h>
#include <d3d11.h>
#include <vector>
#include "Shader.h"

class Camera;

// 軌跡本体と周辺の細い放電を一括描画する。
// 判定・交差・寿命は PlayerTrajectory が管理する。
class TrajectoryRenderer
{
public:
    TrajectoryRenderer() = default;
    ~TrajectoryRenderer();

    TrajectoryRenderer(const TrajectoryRenderer&) = delete;
    TrajectoryRenderer& operator=(const TrajectoryRenderer&) = delete;

    void Draw(const std::vector<DirectX::XMFLOAT3>& points, const std::vector<float>& pointTimes, const std::vector<float>& fadePointTimes, float lifeTime, float elapsedTime, Camera* camera, float brightness = 1.0f, float fadeDistance = 0.0f, float fadeWidth = 0.5f, bool useFade = false, float trailDistanceOffset = 0.0f);

    void SetWidth(float width) { m_width = width; }
    void SetSparkIntensity(float intensity) { m_sparkIntensity = intensity; }
    void SetSparkSpacing(float spacing) { m_sparkSpacing = spacing; }

private:
    struct Vertex
    {
        DirectX::XMFLOAT3 position;
        DirectX::XMFLOAT2 perpendicular;
        DirectX::XMFLOAT2 uv; // x: 長さ方向, y: -1～+1
        float age;
        float width;
        float kind; // 0: 本体, 1: 放電
        float fadeAge; // ポイント追加からの経過時間
    };

    struct VSConstants
    {
        DirectX::XMFLOAT4X4 view;
        DirectX::XMFLOAT4X4 projection;
        DirectX::XMFLOAT4 parameters;
    };

    struct PSConstants
    {
        DirectX::XMFLOAT4 parameters; // x: 時間, y: 寿命, z: 明るさ, w: 放電強度
        DirectX::XMFLOAT4 fadeParameters; // x: フェード開始までの待機時間, y: フェードにかかる時間, z: フェード有効フラグ
    };

    bool Init();
    void Release();
    void AddRibbonSegment(const DirectX::XMFLOAT3& a,
        const DirectX::XMFLOAT3& b,
        float ageA,
        float ageB,
        float fadeAgeA,
        float fadeAgeB,
        float width,
        float kind,
        float u0,
        float u1);
    void AddSparks(const std::vector<DirectX::XMFLOAT3>& points,
        const std::vector<float>& pointTimes,
        size_t firstSegment,
        float elapsedTime);

    static const UINT kMaxSegments = 2048;
    static const UINT kMaxSparkSegments = 900; // 最大300本×3線分
    static const UINT kMaxVertices = (kMaxSegments + kMaxSparkSegments) * 6;

    VertexShader m_vs;
    PixelShader m_ps;
    ID3D11Buffer* m_vertexBuffer = nullptr;
    ID3D11BlendState* m_blendState = nullptr;
    ID3D11DepthStencilState* m_depthState = nullptr;
    ID3D11RasterizerState* m_rasterizerState = nullptr;
    std::vector<Vertex> m_vertices;
    bool m_initialized = false;
    bool m_attempted = false;
    float m_width = 0.22f;
    float m_sparkIntensity = 1.0f;
    float m_sparkSpacing = 0.80f;

    float m_pointFadeDelay = 2.0f; // 各ポイントの透明化が始まるまでの時間
    float m_pointFadeDuration = 2.0f; // 透明化にかかる時間
};
