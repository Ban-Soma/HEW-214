#pragma once

#include <d3d11.h>
#include <DirectXMath.h>

class ContactShadow {
public:
        void SetTexture(ID3D11ShaderResourceView* texture); 

    void Draw(
        const DirectX::XMFLOAT3& position,
        const DirectX::XMFLOAT3& size,
        const DirectX::XMFLOAT3& rotation = { 0.0f, 0.0f, 0.0f }
    ) const;


private:
    // 所有権は持たない。テクスチャ本体は呼び出し元で保持する
    ID3D11ShaderResourceView* m_texture = nullptr;
};

