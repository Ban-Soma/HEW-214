
#pragma once

#include <vector>
#include "Wall.h"
#include"ContectShadow.h"
#include "Texture.h"

class WallManager
{
public:
    WallManager();
    ~WallManager();

    struct WallHit
    {
        float t = 1.0f;  // à⁄ìÆê¸ï™è„ÇÃè’ìÀäÑçáÅi0Å`1Åj

        DirectX::XMFLOAT3 position = {};
        DirectX::XMFLOAT3 normal = {};
    };

    bool SweepCircleXZ(
        const DirectX::XMFLOAT3& start,
        const DirectX::XMFLOAT3& end,
        float radius,
        WallHit& outHit
    ) const;

private:
    Texture* m_pShadowTexture;
    ContactShadow* m_pContactShadow;


private:
    std::vector<Wall> m_walls;
public:
    DirectX::XMFLOAT3 ResolveMovement(
        const DirectX::XMFLOAT3& currentPos,
        const DirectX::XMFLOAT3& nextPos,
        float radius
    ) const;
public:
    void Init(const char* shadowTexturePath);
    void AddWall(
        const DirectX::XMFLOAT3& pos,
        const DirectX::XMFLOAT3& size
    );

    void Clear();
    const std::vector<Wall>& GetWalls() const;
    void Draw();
};
