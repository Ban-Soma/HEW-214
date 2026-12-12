
#pragma once

#include <DirectXMath.h>
#include <Texture.h>
#include <memory>

class Wall
{
private:
    DirectX::XMFLOAT3 m_pos;
    DirectX::XMFLOAT3 m_size;
    std::shared_ptr<Texture> m_pTexture;

public:
    Wall(const DirectX::XMFLOAT3& pos, const DirectX::XMFLOAT3& size);

    const DirectX::XMFLOAT3& GetPos() const;
    const DirectX::XMFLOAT3& GetSize() const;

    DirectX::XMFLOAT3 GetMin() const;
    DirectX::XMFLOAT3 GetMax() const;
    void Draw()const;
};
