#include "ContectShadow.h"
#include "Geometory.h"

void ContactShadow::SetTexture(ID3D11ShaderResourceView* texture)
{
    m_texture = texture;
}

void ContactShadow::Draw(
    const DirectX::XMFLOAT3& position,
    const DirectX::XMFLOAT3& size,
    const DirectX::XMFLOAT3& rotation
) const
{
    using namespace DirectX;

    if (m_texture == nullptr)
        return;

    const XMMATRIX scale = XMMatrixScaling(
        size.x,
        size.y,
        size.z
    );

    const XMMATRIX rotate = XMMatrixRotationRollPitchYaw(
        rotation.x,
        rotation.y,
        rotation.z
    );

    const XMMATRIX translate = XMMatrixTranslation(
        position.x,
        position.y,
        position.z
    );

    // このプロジェクトの壁描画と同じ行列の並び
    const XMMATRIX world = scale * rotate * translate;

    XMFLOAT4X4 worldMatrix;
    XMStoreFloat4x4(
        &worldMatrix,
        XMMatrixTranspose(world)
    );

    Geometory::SetTexture(m_texture);
    Geometory::SetWorld(worldMatrix);
    Geometory::DrawBox();

    // 呼び出し先の描画に影テクスチャを残さない
    Geometory::SetTexture(nullptr);
}