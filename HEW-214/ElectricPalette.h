#pragma once
#include <DirectXMath.h>

namespace ElectricPalette
{
    constexpr float HaloWidth = 3.4f;
    inline DirectX::XMFLOAT4 Halo(float alpha)
    {
        return { 0.16f,0.55f,2.8f,0.19f * alpha };
    }
    inline DirectX::XMFLOAT4 Core(float alpha)
    {
        return { 1.35f,2.3f,4.0f,0.88f * alpha };
    }
}
