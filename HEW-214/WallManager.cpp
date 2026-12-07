#include "WallManager.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include "Defines.h"
void WallManager::Init()
{
    Clear();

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

void WallManager::Draw() const
{
    for (const Wall& wall : m_walls)
    {
        wall.Draw();
    }
}