#pragma once
#include "Shader.h" // project GetDevice/GetContext/SAFE_RELEASE
#include <d3d11.h>
#include <cstdint>

// STATIC example reflection probe: generated procedural laboratory cube map.
// A scene may later replace this with a captured or authored HDR cubemap.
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
