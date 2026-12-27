#pragma once
#include <DirectXMath.h>
#include "Geometory.h"
#include "ElectricPalette.h"
#include <cmath>
#include <cstdint>

namespace ElectricVisual
{
    using DirectX::XMFLOAT3;
    using DirectX::XMFLOAT4;

    inline XMFLOAT3 Add(XMFLOAT3 a, XMFLOAT3 b)
    {
        return { a.x + b.x,a.y + b.y,a.z + b.z };
    }
    inline XMFLOAT3 Sub(XMFLOAT3 a, XMFLOAT3 b)
    {
        return { a.x - b.x,a.y - b.y,a.z - b.z };
    }
    inline XMFLOAT3 Mul(XMFLOAT3 a, float s)
    {
        return { a.x * s,a.y * s,a.z * s };
    }
    inline XMFLOAT3 Cross(XMFLOAT3 a, XMFLOAT3 b)
    {
        return { a.y * b.z - a.z * b.y,a.z * b.x - a.x * b.z,a.x * b.y - a.y * b.x };
    }
    inline float LengthSq(XMFLOAT3 a)
    {
        return a.x * a.x + a.y * a.y + a.z * a.z;
    }
    inline XMFLOAT3 Normal(XMFLOAT3 a)
    {
        const float q = LengthSq(a);
        return q > 1e-10f ? Mul(a, 1.0f / std::sqrt(q)) : XMFLOAT3{ 0,0,0 };
    }
    inline float Random(std::uint32_t seed)
    {
        seed ^= seed >> 16; seed *= 0x7feb352du;
        seed ^= seed >> 15; seed *= 0x846ca68bu;
        seed ^= seed >> 16;
        return float(seed & 0xffffu) / 65535.0f;
    }
    inline std::uint32_t Tick(float time, float rate = 24.0f)
    {
        return static_cast<std::uint32_t>(std::fmod((time >= 0 ? time : 0) * rate, 1048576.0f));
    }

    inline void Segment(XMFLOAT3 a, XMFLOAT3 b, XMFLOAT3 eye,
        float width, XMFLOAT4 color)
    {
        const XMFLOAT3 axis = Sub(b, a);
        if (LengthSq(axis) < 1e-8f || width <= 0 || color.w <= 0) return;
        XMFLOAT3 side = Cross(axis, Sub(eye, Mul(Add(a, b), 0.5f)));
        if (LengthSq(side) < 1e-8f)side = Cross(axis, { 0,1,0 });
        if (LengthSq(side) < 1e-8f)side = Cross(axis, { 1,0,0 });
        side = Mul(Normal(side), width * 0.5f);
        const XMFLOAT3 al = Add(a, side), ar = Sub(a, side);
        const XMFLOAT3 bl = Add(b, side), br = Sub(b, side);
        Geometory::AddTriangle(al, ar, bl, color);
        Geometory::AddTriangle(bl, ar, br, color);
    }

    inline void Stroke(XMFLOAT3 a, XMFLOAT3 b, XMFLOAT3 eye, float width,
        float alpha, bool green = false)
    {
        const XMFLOAT4 halo = green ? XMFLOAT4{ 0.12f,1.35f,0.36f,0.20f * alpha }
        : ElectricPalette::Halo(alpha);
        const XMFLOAT4 core = green ? XMFLOAT4{ 1.15f,3.2f,1.55f,0.85f * alpha }
        : ElectricPalette::Core(alpha);
        Segment(a, b, eye, width * ElectricPalette::HaloWidth, halo);
        Segment(a, b, eye, width, core);
    }
    inline void Bolt(XMFLOAT3 a, XMFLOAT3 b, XMFLOAT3 eye, std::uint32_t seed,
        int segments, float jitter, float width, float alpha,
        bool green = false, bool branch = true)
    {
        if (segments < 1) return;
        const XMFLOAT3 axis = Sub(b, a);
        if (LengthSq(axis) < 1e-8f) return;
        XMFLOAT3 side = Normal(Cross(axis, Sub(eye, Mul(Add(a, b), 0.5f))));
        if (LengthSq(side) < 1e-8f) side = Normal(Cross(axis, { 0,1,0 }));
        if (LengthSq(side) < 1e-8f) side = Normal(Cross(axis, { 1,0,0 }));
        const XMFLOAT3 second = Normal(Cross(axis, side));
        XMFLOAT3 prev = a;
        for (int k = 1;k <= segments;++k)
        {
            const float t = float(k) / segments;
            XMFLOAT3 next = Add(a, Mul(axis, t));
            if (k < segments)
            {
                const float fade = std::sin(t * DirectX::XM_PI);
                const float zig = (k % 2 ? 1.0f : -1.0f) * (0.4f + 0.6f * Random(seed + std::uint32_t(k) * 17u));
                next = Add(next, Mul(side, zig * jitter * fade));
                next = Add(next, Mul(second, (Random(seed + std::uint32_t(k) * 71u) - 0.5f) * jitter * fade));
            }
            Stroke(prev, next, eye, width * (1.0f - 0.25f * t), alpha, green);
            if (branch&& k == segments / 2 && k < segments)
            {
                const float sign = Random(seed + 333u) > 0.5f ? 1.0f : -1.0f;
                const XMFLOAT3 bend = Add(next, Add(Mul(side, jitter * 1.1f * sign), Mul(axis, 0.12f)));
                const XMFLOAT3 tip = Add(bend, Add(Mul(side, jitter * 0.55f * sign), Mul(axis, 0.10f)));
                Stroke(next, bend, eye, width * 0.55f, alpha * 0.72f, green);
                Stroke(bend, tip, eye, width * 0.30f, alpha * 0.40f, green);
            }
            prev = next;
        }
    }

    inline void Diamond(XMFLOAT3 p, XMFLOAT3 eye, float size, XMFLOAT4 color)
    {
        XMFLOAT3 front = Normal(Sub(eye, p));
        XMFLOAT3 right = Normal(Cross({ 0,1,0 }, front));
        if (LengthSq(right) < 1e-8f) right = { 1,0,0 };
        XMFLOAT3 up = Normal(Cross(front, right));
        if (LengthSq(up) < 1e-8f)up = { 0,0,1 };
        XMFLOAT3 a = Add(p, Mul(up, size)), b = Add(p, Mul(right, size * 0.72f));
        XMFLOAT3 c = Sub(p, Mul(up, size)), d = Sub(p, Mul(right, size * 0.72f));
        Geometory::AddTriangle(a, b, c, color);
        Geometory::AddTriangle(a, c, d, color);
    }
}
