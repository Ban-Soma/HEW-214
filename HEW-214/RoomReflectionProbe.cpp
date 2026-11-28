#include "RoomReflectionProbe.h"
#include <DirectXMath.h>
#include <vector>
#include <cmath>
#include <algorithm>
using namespace DirectX;
namespace
{
    struct Vec3 { float x, y, z; };
    Vec3 Normalize(Vec3 a)
    {
        const float l = sqrtf(a.x * a.x + a.y * a.y + a.z * a.z);
        return { a.x / l,a.y / l,a.z / l };
    }
    Vec3 FaceDirection(unsigned face, float u, float v)
    {
        // D3D cube face mapping. v=-1 at image top.
        switch (face)
        {
        case 0: return Normalize({ 1,-v,-u }); // +X
        case 1: return Normalize({ -1,-v, u }); // -X
        case 2: return Normalize({ u, 1, v }); // +Y
        case 3: return Normalize({ u,-1,-v }); // -Y
        case 4: return Normalize({ u,-v, 1 }); // +Z
        default:return Normalize({ -u,-v,-1 }); // -Z
        }
    }
    float Clamp(float x, float lo, float hi) { return (std::max)(lo, (std::min)(hi, x)); }
    unsigned char SRGBByte(float linear)
    {
        linear = Clamp(linear, 0.0f, 1.0f);
        float s = linear <= 0.0031308f ? linear * 12.92f : 1.055f * powf(linear, 1.0f / 2.4f) - 0.055f;
        return static_cast<unsigned char>(Clamp(s * 255.0f + 0.5f, 0.0f, 255.0f));
    }
    Vec3 RoomRadiance(Vec3 d)
    {
        // A stylized static room, NOT a realtime render of game objects.
        // Intersect ray with room centered at (0,3,0), half extents (25,6,25).
        // Wall/ceiling panels are in world-space so the cube data has coherent structure.
        float tx = 25.0f / (std::max)(fabsf(d.x), 0.00001f);
        float ty = 6.0f / (std::max)(fabsf(d.y), 0.00001f);
        float tz = 25.0f / (std::max)(fabsf(d.z), 0.00001f);
        float t = (std::min)(tx, (std::min)(ty, tz));
        float x = d.x * t, y = d.y * t, z = d.z * t;
        if (ty <= tx && ty <= tz && d.y > 0)
        {
            // Ceiling: broad gray panels and local rectangular softboxes.
            float fx = fabsf(fmodf(fabsf(x) + 2.5f, 5.0f) - 2.5f);
            float fz = fabsf(fmodf(fabsf(z) + 2.5f, 5.0f) - 2.5f);
            const float gap = (fx > 2.42f || fz > 2.42f) ? 0.60f : 1.0f;
            float line = (fx < 0.28f && fz < 1.8f) ? 1.0f : 0.0f;
            float broad = (fx < 0.62f && fz < 2.0f) ? 0.22f : 0.0f;
            float e = line * 0.72f + broad;
            return { 0.065f * gap + e,0.078f * gap + e * 0.96f,0.090f * gap + e * 0.82f };
        }
        if (ty <= tx && ty <= tz)
        {
            float v = ((int)(floorf(x / 5.0f) + floorf(z / 5.0f)) & 1) ? 0.027f : 0.035f;
            return { v,v * 1.08f,v * 1.18f };
        }
        // Walls: muted machine-room panels; lighter horizontal trim at y=0.
        float seam = (fabsf(fmodf(fabsf(x + z) + 1.5f, 3.0f) - 1.5f) > 1.45f) ? 0.65f : 1.0f;
        float band = (fabsf(y) < 0.35f) ? 0.045f : 0.0f;
        float blue = (y > 2.0f) ? 0.008f : 0.0f;
        return { 0.046f * seam + band,0.058f * seam + band + blue,0.068f * seam + band + blue * 2.0f };
    }
}

bool RoomReflectionProbe::Init(unsigned faceSize)
{
    Uninit();
    if (!GetDevice() || !GetContext() || faceSize < 16 || faceSize > 512 ||
        (faceSize & (faceSize - 1)) != 0) return false;
    unsigned n = faceSize;
    m_mipCount = 1;
    while (n > 1) { n >>= 1; ++m_mipCount; }
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = faceSize;
    desc.Height = faceSize;
    desc.MipLevels = 0; // complete mip chain
    desc.ArraySize = 6;
    desc.Format = DXGI_FORMAT_R8G8B8A8_TYPELESS;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    desc.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE | D3D11_RESOURCE_MISC_GENERATE_MIPS;
    HRESULT hr = GetDevice()->CreateTexture2D(&desc, nullptr, &m_texture);
    if (FAILED(hr)) { Uninit();return false; }
    D3D11_SHADER_RESOURCE_VIEW_DESC srv = {};
    srv.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    srv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
    srv.TextureCube.MostDetailedMip = 0;
    srv.TextureCube.MipLevels = m_mipCount;
    hr = GetDevice()->CreateShaderResourceView(m_texture, &srv, &m_srv);
    if (FAILED(hr)) { Uninit();return false; }
    // GenerateMips needs an RTV-compatible texture; typeless underlying texture
    // allows the SRGB SRV and compatible UNORM RTV.
    D3D11_RENDER_TARGET_VIEW_DESC rtv = {};
    rtv.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    rtv.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
    rtv.Texture2DArray.MipSlice = 0;
    rtv.Texture2DArray.ArraySize = 6;
    ID3D11RenderTargetView* tempRTV = nullptr;
    hr = GetDevice()->CreateRenderTargetView(m_texture, &rtv, &tempRTV);
    if (FAILED(hr)) { Uninit();return false; }
    SAFE_RELEASE(tempRTV);
    std::vector<unsigned char> pixels(faceSize * faceSize * 4);
    for (unsigned f = 0;f < 6;++f)
    {
        for (unsigned py = 0;py < faceSize;++py)
            for (unsigned px = 0;px < faceSize;++px)
            {
                float u = 2.0f * (px + 0.5f) / faceSize - 1.0f;
                float v = 2.0f * (py + 0.5f) / faceSize - 1.0f;
                Vec3 rad = RoomRadiance(FaceDirection(f, u, v));
                const size_t index = (py * faceSize + px) * 4;
                pixels[index + 0] = SRGBByte(rad.x);
                pixels[index + 1] = SRGBByte(rad.y);
                pixels[index + 2] = SRGBByte(rad.z);
                pixels[index + 3] = 255;
            }
        GetContext()->UpdateSubresource(m_texture, D3D11CalcSubresource(0, f, m_mipCount),
            nullptr, pixels.data(), faceSize * 4, 0);
    }
    GetContext()->GenerateMips(m_srv);
    return true;
}

void RoomReflectionProbe::Uninit()
{
    SAFE_RELEASE(m_srv);
    SAFE_RELEASE(m_texture);
    m_mipCount = 0;
}
