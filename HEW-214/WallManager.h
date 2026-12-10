
#pragma once

#include <vector>
#include "Wall.h"
#include"ContectShadow.h"
#include "Texture.h"
#include <cstdint>
#include <d3d11.h>

class WallManager
{
public:
    WallManager();
    ~WallManager();

    struct WallHit
    {
        float t = 1.0f;  // 移動線分上の衝突割合（0～1）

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
    DirectX::XMFLOAT3 ResolveMovement(const DirectX::XMFLOAT3& currentPos,const DirectX::XMFLOAT3& nextPos,float radius) const;
public:
    void Init(const char* shadowTexturePath);
    WallManager() = default;
    ~WallManager();

    WallManager(const WallManager&) = delete;
    WallManager& operator=(const WallManager&) = delete;

    // カメラからプレイヤーへの遮蔽判定
    void UpdateOcclusion(
        const DirectX::XMFLOAT3& cameraPos,
        const DirectX::XMFLOAT3& playerPos
    );

    // 通常の不透明壁を描画
    void DrawOpaque() const;

    // 遮蔽している壁だけ半透明で描画
    void DrawOccluded() const;
    void Init();

    void AddWall(
        const DirectX::XMFLOAT3& pos,
        const DirectX::XMFLOAT3& size
    );

    void Clear();
    const std::vector<Wall>& GetWalls() const;
    void Draw();
    void Draw() const;
private:
   
    std::vector<uint8_t> m_occluded;

    // 半透明壁用の描画ステート
    ID3D11BlendState* m_occlusionBlend = nullptr;
    ID3D11DepthStencilState* m_occlusionDepth = nullptr;

    // 描画ステート生成
    bool CreateOcclusionStates();

    // 3D線分とAABBの交差判定
    static bool IntersectsSegmentAABB(
        const DirectX::XMFLOAT3& start,
        const DirectX::XMFLOAT3& end,
        const DirectX::XMFLOAT3& boxMin,
        const DirectX::XMFLOAT3& boxMax
    );
};
