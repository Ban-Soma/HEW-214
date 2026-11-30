#pragma once
#include "Shader.h" 
#include <d3d11.h>
#include <cstdint>

class RoomReflectionProbe
{
public:
    RoomReflectionProbe() = default;
    ~RoomReflectionProbe() { Uninit(); }
    RoomReflectionProbe(const RoomReflectionProbe&) = delete;
    RoomReflectionProbe& operator=(const RoomReflectionProbe&) = delete;

    bool Init(unsigned faceSize = 128);
    void Uninit();
    ID3D11ShaderResourceView* GetSRV() const { return m_srv; }
    unsigned GetMipCount() const { return m_mipCount; }

private:
    ID3D11Texture2D* m_texture = nullptr;
    ID3D11ShaderResourceView* m_srv = nullptr;
    unsigned m_mipCount = 0;
};
