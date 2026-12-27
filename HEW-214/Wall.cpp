#include "Geometory.h"
#include "Wall.h"

Wall::Wall(const DirectX::XMFLOAT3& pos,const DirectX::XMFLOAT3& size)
    : m_pos(pos)
    ,m_size(size)
    , m_pTexture(nullptr)

{
    m_pTexture = std::make_shared<Texture>();
    HRESULT hr = m_pTexture->Create("Assets/Texture/kari_WallTexture.png", true);
    if (FAILED(hr))
    {
        MessageBox(NULL, "Walltexture", "Texture Load Error", MB_OK | MB_ICONERROR);
    }
}

const DirectX::XMFLOAT3& Wall::GetPos() const
{
    return m_pos;
}

const DirectX::XMFLOAT3& Wall::GetSize() const
{
    return m_size;
}

DirectX::XMFLOAT3 Wall::GetMin() const
{
    return {
        m_pos.x - m_size.x * 0.5f,
        m_pos.y - m_size.y * 0.5f,
        m_pos.z - m_size.z * 0.5f
    };
}

DirectX::XMFLOAT3 Wall::GetMax() const
{
    return {
        m_pos.x + m_size.x * 0.5f,
        m_pos.y + m_size.y * 0.5f,
        m_pos.z + m_size.z * 0.5f
    };
}
void Wall::Draw() const
{
    using namespace DirectX;

    // 壁の大きさ
    XMMATRIX scale = XMMatrixScaling(
        m_size.x,
        m_size.y,
        m_size.z
    );

    // 壁の位置
    XMMATRIX translation = XMMatrixTranslation(
        m_pos.x,
        m_pos.y,
        m_pos.z
    );

    // ワールド行列
    XMMATRIX world = scale * translation;

    XMFLOAT4X4 worldMatrix;

    XMStoreFloat4x4(
        &worldMatrix,
        XMMatrixTranspose(world)
    );

    Geometory::SetWorld(worldMatrix);

    // 前の描画で使ったテクスチャを解除
    Geometory::SetTexture(m_pTexture ? m_pTexture->GetResource() : nullptr);

    // 直方体を描画
    Geometory::DrawWall();
    Geometory::SetTexture(nullptr);
}