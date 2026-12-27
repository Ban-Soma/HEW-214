#include "WallManager.h"
#include "Texture.h"
#include "Defines.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include "Defines.h"
#include "DirectX.h"
#include "Profiler.h"
WallManager::WallManager()
    :m_pContactShadow(nullptr)
    ,m_pShadowTexture(nullptr)
{
}

WallManager::~WallManager() {
    // 先に壁を破棄し、各壁が所有するTextureを解放する。
    Clear();
    SAFE_DELETE(m_pContactShadow);
    SAFE_DELETE(m_pShadowTexture);
    // 遮蔽描画用に生成したD3D11ステートも所有者が解放する。
    SAFE_RELEASE(m_occlusionBlend);
    SAFE_RELEASE(m_occlusionDepth);
}

void WallManager::Init(const char* shadowTexturePath)
{
    Clear();

    // マネージャー内でテクスチャを読み込む
    m_pShadowTexture = new Texture();
    m_pShadowTexture->Create(shadowTexturePath); // Textureクラスの実際の関数名に合わせる

    // 読み込んだテクスチャのSRVを影クラスに設定
    m_pContactShadow = new ContactShadow();
    m_pContactShadow->SetTexture(m_pShadowTexture->GetResource());


    //up
    AddWall(
        { 0.0f, WALL_POS_Y, 40.0f },
        { 80.0f, 30.0f, 1.0f }
    );
    //down
    AddWall(
        { 0.0f, WALL_POS_Y, -40.0f },
        { 80.0f, 30.0f, 1.0f }
    );
    //left
    AddWall(
        {40.0f,WALL_POS_Y,0.0f},
        {1.0f,30.0f,80.0f}
    );
    //right
    AddWall(
        {-40.0f,WALL_POS_Y,0.0f},
        {1.0f,30.0f,80.0f}
    );
    m_occluded.assign(m_walls.size(), 0);

    if (!m_occlusionBlend || !m_occlusionDepth)
    {
        if (!CreateOcclusionStates())
        {
            OutputDebugStringA(
                "WallManager: Occlusion state creation failed\n"
            );
        }
    }
}


void WallManager::AddWall(
    const DirectX::XMFLOAT3& pos,
    const DirectX::XMFLOAT3& size
)
{
    m_walls.emplace_back(pos, size);
}

void WallManager::Clear()
{
    m_walls.clear();
    m_occluded.clear();
}

const std::vector<Wall>& WallManager::GetWalls() const
{
    return m_walls;
}


bool WallManager::SweepCircleXZ(
    const DirectX::XMFLOAT3& start,
    const DirectX::XMFLOAT3& end,
    float radius,
    WallHit& outHit
) const
{
    using namespace DirectX;

    constexpr float EPSILON = 0.000001f;

    const float dx = end.x - start.x;
    const float dz = end.z - start.z;

    if (dx * dx + dz * dz < EPSILON * EPSILON)
        return false;

    radius = (std::max)(0.0f, radius);

    bool found = false;
    float nearestT = 1.0f;

    for (const Wall& wall : m_walls)
    {
        const XMFLOAT3 wallMin = wall.GetMin();
        const XMFLOAT3 wallMax = wall.GetMax();

        // 壁をプレイヤーの半径分だけ拡張
        const float minX = wallMin.x - radius;
        const float maxX = wallMax.x + radius;
        const float minZ = wallMin.z - radius;
        const float maxZ = wallMax.z + radius;

        // 開始地点が壁内部なら今回のSweepでは扱わない
        if (start.x > minX && start.x < maxX &&
            start.z > minZ && start.z < maxZ)
        {
            continue;
        }

        float tEnter = 0.0f;
        float tExit = 1.0f;

        XMFLOAT3 hitNormal = { 0.0f, 0.0f, 0.0f };

        // X軸との交差
        if (std::fabs(dx) < EPSILON)
        {
            if (start.x < minX || start.x > maxX)
                continue;
        }
        else
        {
            float t1 = (minX - start.x) / dx;
            float t2 = (maxX - start.x) / dx;

            XMFLOAT3 normal =
            { dx > 0.0f ? -1.0f : 1.0f,
              0.0f, 0.0f };

            if (t1 > t2)
                std::swap(t1, t2);

            if (t1 > tEnter)
            {
                tEnter = t1;
                hitNormal = normal;
            }

            tExit = (std::min)(tExit, t2);

            if (tEnter > tExit)
                continue;
        }

        // Z軸との交差
        if (std::fabs(dz) < EPSILON)
        {
            if (start.z < minZ || start.z > maxZ)
                continue;
        }
        else
        {
            float t1 = (minZ - start.z) / dz;
            float t2 = (maxZ - start.z) / dz;

            XMFLOAT3 normal =
            { 0.0f, 0.0f,
              dz > 0.0f ? -1.0f : 1.0f };

            if (t1 > t2)
                std::swap(t1, t2);

            if (t1 >= tEnter)
            {
                tEnter = t1;
                hitNormal = normal;
            }

            tExit = (std::min)(tExit, t2);

            if (tEnter > tExit)
                continue;
        }

        // 線分内で衝突しているか
        if (tEnter < 0.0f ||
            tEnter > 1.0f ||
            tEnter > tExit)
        {
            continue;
        }

        // 進入していない場合は無視
        const float dot =
            dx * hitNormal.x + dz * hitNormal.z;

        if (dot >= 0.0f)
            continue;

        if (tEnter <= nearestT)
        {
            nearestT = tEnter;

            outHit.t = tEnter;

            outHit.position = {
                start.x + dx * tEnter,
                start.y + (end.y - start.y) * tEnter,
                start.z + dz * tEnter
            };

            outHit.normal = hitNormal;
            found = true;
        }
    }

    return found;
}

DirectX::XMFLOAT3 WallManager::ResolveMovement(
    const DirectX::XMFLOAT3& currentPos,
    const DirectX::XMFLOAT3& nextPos,
    float radius
) const
{
    using namespace DirectX;

    XMFLOAT3 result = currentPos;

    // Yは通常移動の処理に任せる
    result.y = nextPos.y;

    radius = (std::max)(radius, 0.0f);

    // X方向の移動を判定
    result.x = nextPos.x;

    for (const Wall& wall : m_walls)
    {
        const XMFLOAT3 min = wall.GetMin();
        const XMFLOAT3 max = wall.GetMax();

        const float left = min.x - radius;
        const float right = max.x + radius;
        const float nearZ = min.z - radius;
        const float farZ = max.z + radius;

        // Z座標が壁の範囲外なら衝突しない
        if (currentPos.z < nearZ ||
            currentPos.z > farZ)
            continue;

        // +X方向に移動したとき
        if (result.x > currentPos.x)
        {
            if (currentPos.x <= left &&
                result.x >= left)
            {
                result.x = left;
            }
        }
        // -X方向に移動したとき
        else if (result.x < currentPos.x)
        {
            if (currentPos.x >= right &&
                result.x <= right)
            {
                result.x = right;
            }
        }
    }

    // Z方向の移動を判定
    result.z = nextPos.z;

    for (const Wall& wall : m_walls)
    {
        const XMFLOAT3 min = wall.GetMin();
        const XMFLOAT3 max = wall.GetMax();

        const float left = min.x - radius;
        const float right = max.x + radius;
        const float nearZ = min.z - radius;
        const float farZ = max.z + radius;

        // X座標が壁の範囲外なら衝突しない
        if (result.x < left ||
            result.x > right)
            continue;

        // +Z方向
        if (result.z > currentPos.z)
        {
            if (currentPos.z <= nearZ &&
                result.z >= nearZ)
            {
                result.z = nearZ;
            }
        }
        // -Z方向
        else if (result.z < currentPos.z)
        {
            if (currentPos.z >= farZ &&
                result.z <= farZ)
            {
                result.z = farZ;
            }
        }
    }

    return result;
}

void WallManager::Draw()
{
    for (const Wall& wall : m_walls)
    {
        wall.Draw();
    }
}
bool WallManager::IntersectsSegmentAABB(
    const DirectX::XMFLOAT3& start,
    const DirectX::XMFLOAT3& end,
    const DirectX::XMFLOAT3& boxMin,
    const DirectX::XMFLOAT3& boxMax)
{
    constexpr float EPS = 0.000001f;

    float tMin = 0.0f;
    float tMax = 1.0f;

    const float origin[3] = {
        start.x, start.y, start.z
    };

    const float direction[3] = {
        end.x - start.x,
        end.y - start.y,
        end.z - start.z
    };

    const float minB[3] = {
        boxMin.x, boxMin.y, boxMin.z
    };

    const float maxB[3] = {
        boxMax.x, boxMax.y, boxMax.z
    };

    for (int axis = 0; axis < 3; ++axis)
    {
        if (std::fabs(direction[axis]) < EPS)
        {
            // その軸に移動しない場合
            if (origin[axis] < minB[axis] ||
                origin[axis] > maxB[axis])
            {
                return false;
            }

            continue;
        }

        const float invD = 1.0f / direction[axis];

        float t1 = (minB[axis] - origin[axis]) * invD;
        float t2 = (maxB[axis] - origin[axis]) * invD;

        if (t1 > t2)
        {
            std::swap(t1, t2);
        }

        tMin = (std::max)(tMin, t1);
        tMax = (std::min)(tMax, t2);

        if (tMin > tMax)
        {
            return false;
        }
    }

    return true;
}
void WallManager::UpdateOcclusion(
    const DirectX::XMFLOAT3& cameraPos,
    const DirectX::XMFLOAT3& playerPos)
{
    
    if (m_occluded.size() != m_walls.size())
    {
        m_occluded.resize(m_walls.size(), 0);
    }

    // プレイヤーの中心より少し上を狙う
    DirectX::XMFLOAT3 targetPos = playerPos;
    targetPos.y += 0.8f;

    for (size_t i = 0; i < m_walls.size(); ++i)
    {
        const Wall& wall = m_walls[i];

        DirectX::XMFLOAT3 min = wall.GetMin();
        DirectX::XMFLOAT3 max = wall.GetMax();

        // 判定を少し広げて、壁の端でも見失いにくくする
        constexpr float MARGIN = 0.2f;

        min.x -= MARGIN;
        min.y -= MARGIN;
        min.z -= MARGIN;

        max.x += MARGIN;
        max.y += MARGIN;
        max.z += MARGIN;

        m_occluded[i] = IntersectsSegmentAABB(
            cameraPos,
            targetPos,
            min,
            max
        ) ? 1 : 0;
    }
}
bool WallManager::CreateOcclusionStates()
{
    ID3D11Device* device = GetDevice();
    if (!device)
        return false;

    // --------------------------------
    // ブレンドステート
    // --------------------------------
    D3D11_BLEND_DESC blendDesc = {};

    blendDesc.RenderTarget[0].BlendEnable = TRUE;

    blendDesc.RenderTarget[0].SrcBlend =
        D3D11_BLEND_BLEND_FACTOR;

    blendDesc.RenderTarget[0].DestBlend =
        D3D11_BLEND_INV_BLEND_FACTOR;

    blendDesc.RenderTarget[0].BlendOp =
        D3D11_BLEND_OP_ADD;

    blendDesc.RenderTarget[0].SrcBlendAlpha =
        D3D11_BLEND_ONE;

    blendDesc.RenderTarget[0].DestBlendAlpha =
        D3D11_BLEND_ZERO;

    blendDesc.RenderTarget[0].BlendOpAlpha =
        D3D11_BLEND_OP_ADD;

    blendDesc.RenderTarget[0].RenderTargetWriteMask =
        D3D11_COLOR_WRITE_ENABLE_ALL;

    HRESULT hr = device->CreateBlendState(
        &blendDesc,
        &m_occlusionBlend
    );

    if (FAILED(hr))
        return false;

    // --------------------------------
    // 深度テスト有効・書き込み無効
    // --------------------------------
    D3D11_DEPTH_STENCIL_DESC depthDesc = {};

    depthDesc.DepthEnable = TRUE;
    depthDesc.DepthWriteMask =
        D3D11_DEPTH_WRITE_MASK_ZERO;

    depthDesc.DepthFunc =
        D3D11_COMPARISON_LESS;

    depthDesc.StencilEnable = FALSE;

    hr = device->CreateDepthStencilState(
        &depthDesc,
        &m_occlusionDepth
    );

    if (FAILED(hr))
        return false;

    return true;
}
void WallManager::DrawOpaque() const
{
    
    const bool ready =
        m_occlusionBlend != nullptr &&
        m_occlusionDepth != nullptr;

    for (size_t i = 0; i < m_walls.size(); ++i)
    {
        // 半透明処理の準備ができていない場合は
        // すべて通常描画する
        if (ready &&
            i < m_occluded.size() &&
            m_occluded[i] != 0)
        {
            continue;
        }

        m_walls[i].Draw();
    }
}
void WallManager::DrawOccluded() const
{
    
    if (!m_occlusionBlend || !m_occlusionDepth)
        return;

    ID3D11DeviceContext* context = GetContext();
    if (!context)
        return;

    // 現在の描画ステートを保存
    ID3D11BlendState* oldBlend = nullptr;
    ID3D11DepthStencilState* oldDepth = nullptr;

    FLOAT oldBlendFactor[4] = {};
    UINT oldSampleMask = 0xffffffff;
    UINT oldStencilRef = 0;

    context->OMGetBlendState(
        &oldBlend,
        oldBlendFactor,
        &oldSampleMask
    );

    context->OMGetDepthStencilState(
        &oldDepth,
        &oldStencilRef
    );

    // 壁の表示割合（25%）
    const FLOAT blendFactor[4] = {
        0.00f, 0.00f, 0.00f, 0.00f
    };

    context->OMSetBlendState(
        m_occlusionBlend,
        blendFactor,
        0xffffffff
    );

    context->OMSetDepthStencilState(
        m_occlusionDepth,
        0
    );

    for (size_t i = 0; i < m_walls.size(); ++i)
    {
        if (i >= m_occluded.size() ||
            m_occluded[i] == 0)
        {
            continue;
        }

        m_walls[i].Draw();
    }

    // 描画ステートを復元
    context->OMSetBlendState(
        oldBlend,
        oldBlendFactor,
        oldSampleMask
    );

    context->OMSetDepthStencilState(
        oldDepth,
        oldStencilRef
    );

    SAFE_RELEASE(oldBlend);
    SAFE_RELEASE(oldDepth);

    if (!m_pContactShadow)  return;

    constexpr float FLOOR_Y = 0.0f;
    constexpr float SHADOW_WIDTH = 5.0f;
    constexpr float SHADOW_THICKNESS = 0.01f;
    constexpr float OFFSET = 0.01f;

    SetBlendMode(BLEND_ALPHA);


    //for (const Wall& wall : m_walls)
    //{
    //    const auto& pos = wall.GetPos();
    //    const auto& size = wall.GetSize();
    //    const float bottomY = wall.GetMin().y;

    //    // 長辺がX方向の壁（z = +/-40）
    //    if (size.x >= size.z)
    //    {
    //        const float sign = pos.z > 0.0f ? 1.0f : -1.0f;

    //        m_pContactShadow->Draw(
    //            { pos.x, FLOOR_Y + OFFSET,
    //              pos.z - sign * (size.z * 0.5f + SHADOW_WIDTH * 0.5f) },
    //            { size.x, SHADOW_THICKNESS, SHADOW_WIDTH }
    //        );

    //        m_pContactShadow->Draw(
    //            { pos.x, bottomY + SHADOW_WIDTH * 0.5f,
    //              pos.z - sign * (size.z * 0.5f + OFFSET) },
    //            { size.x, SHADOW_THICKNESS, SHADOW_WIDTH },
    //            { -sign * DirectX::XM_PIDIV2, 0.0f, 0.0f }
    //        );
    //    }
    //    // 長辺がZ方向の壁（x = +/-40）
    //    else
    //    {
    //        const float sign = pos.x > 0.0f ? 1.0f : -1.0f;

    //        m_pContactShadow->Draw(
    //            { pos.x - sign * (size.x * 0.5f + SHADOW_WIDTH * 0.5f),
    //              FLOOR_Y + OFFSET, pos.z },
    //            { SHADOW_WIDTH, SHADOW_THICKNESS, size.z }
    //        );

    //        m_pContactShadow->Draw(
    //            { pos.x - sign * (size.x * 0.5f + OFFSET),
    //              bottomY + SHADOW_WIDTH * 0.5f, pos.z },
    //            { SHADOW_WIDTH, SHADOW_THICKNESS, size.z },
    //            { 0.0f, 0.0f, sign * DirectX::XM_PIDIV2 }
    //        );
    //    }
    //}
}