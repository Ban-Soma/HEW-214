
#pragma once

#include <DirectXMath.h>

class Wall
{
private:
    DirectX::XMFLOAT3 m_pos;
    DirectX::XMFLOAT3 m_size;

public:
    Wall(
        const DirectX::XMFLOAT3& pos,
        const DirectX::XMFLOAT3& size
    );

    const DirectX::XMFLOAT3& GetPos() const;
    const DirectX::XMFLOAT3& GetSize() const;

    DirectX::XMFLOAT3 GetMin() const;
    DirectX::XMFLOAT3 GetMax() const;
    void Draw()const;
};
