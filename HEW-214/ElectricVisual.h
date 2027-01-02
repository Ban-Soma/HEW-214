#pragma once
// Small, allocation-free visual helpers. Uses the existing triangle batch/Bloom.
#include <DirectXMath.h>
#include "Geometory.h"
#include "ElectricPalette.h"
#include "LightningRenderer.h"
#include <cmath>
#include <cstdint>

namespace ElectricVisual
{
    using DirectX::XMFLOAT3;
    using DirectX::XMFLOAT4;

    inline XMFLOAT3 Add(XMFLOAT3 a, XMFLOAT3 b)
    { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
    inline XMFLOAT3 Sub(XMFLOAT3 a, XMFLOAT3 b)
    { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
    inline XMFLOAT3 Mul(XMFLOAT3 a, float s)
    { return {a.x*s,a.y*s,a.z*s}; }
    inline XMFLOAT3 Cross(XMFLOAT3 a, XMFLOAT3 b)
    { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
    inline float LengthSq(XMFLOAT3 a)
    { return a.x*a.x+a.y*a.y+a.z*a.z; }
    inline XMFLOAT3 Normal(XMFLOAT3 a)
    {
        const float q=LengthSq(a);
        return q>1e-10f ? Mul(a,1.0f/std::sqrt(q)) : XMFLOAT3{0,0,0};
    }
    // Deterministic integer hash: no rand(), allocation or random_device per frame.
    inline float Random(std::uint32_t seed)
    {
        seed ^= seed >> 16; seed *= 0x7feb352du;
        seed ^= seed >> 15; seed *= 0x846ca68bu;
        seed ^= seed >> 16;
        return float(seed & 0xffffu)/65535.0f;
    }
    inline std::uint32_t Tick(float time, float rate=16.0f)
    { return static_cast<std::uint32_t>(std::fmod((time>=0?time:0)*rate,1048576.0f)); }

    // A billboard ribbon, not a horizontal ground ribbon. Vertical arcs remain visible.
    inline void Segment(XMFLOAT3 a, XMFLOAT3 b, XMFLOAT3 eye,
                        float width, XMFLOAT4 color)
    {
        const XMFLOAT3 axis=Sub(b,a);
        if (LengthSq(axis)<1e-8f || width<=0 || color.w<=0) return;
        XMFLOAT3 side=Cross(axis,Sub(eye,Mul(Add(a,b),0.5f)));
        if(LengthSq(side)<1e-8f)side=Cross(axis,{0,1,0});
        if(LengthSq(side)<1e-8f)side=Cross(axis,{1,0,0});
        side=Mul(Normal(side),width*0.5f);
        const XMFLOAT3 al=Add(a,side),ar=Sub(a,side);
        const XMFLOAT3 bl=Add(b,side),br=Sub(b,side);
        Geometory::AddTriangle(al,ar,bl,color);
        Geometory::AddTriangle(bl,ar,br,color);
    }

    inline void Stroke(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 eye,float width,
                       float alpha,bool green=false)
    {
        const XMFLOAT4 halo=green?XMFLOAT4{0.12f,1.35f,0.36f,0.20f*alpha}
                                    :ElectricPalette::Halo(alpha);
        const XMFLOAT4 core=green?XMFLOAT4{1.15f,3.2f,1.55f,0.85f*alpha}
                                    :ElectricPalette::Core(alpha);
        Segment(a,b,eye,width*ElectricPalette::HaloWidth,halo);
        Segment(a,b,eye,width,core);
    }

    // No path allocation. Jagged bolt, with optional short tapered branches.
    inline void Bolt(LightningRenderer& renderer,XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 eye,
                    std::uint32_t seed,int segments,float jitter,float width,float alpha,
                    bool green=false,bool branch=true)
    {
        renderer.AddBolt(a,b,eye,seed,segments,jitter,width,alpha,
            green?XMFLOAT3{.12f,1.f,.32f}:XMFLOAT3{.12f,.55f,1.f},branch?2:0);
    }

    inline void Diamond(XMFLOAT3 p,XMFLOAT3 eye,float size,XMFLOAT4 color)
    {
        XMFLOAT3 front=Normal(Sub(eye,p));
        XMFLOAT3 right=Normal(Cross({0,1,0},front));
        if(LengthSq(right)<1e-8f) right={1,0,0};
        XMFLOAT3 up=Normal(Cross(front,right));
        if(LengthSq(up)<1e-8f)up={0,0,1};
        XMFLOAT3 a=Add(p,Mul(up,size)),b=Add(p,Mul(right,size*0.72f));
        XMFLOAT3 c=Sub(p,Mul(up,size)),d=Sub(p,Mul(right,size*0.72f));
        Geometory::AddTriangle(a,b,c,color);
        Geometory::AddTriangle(a,c,d,color);
    }
}
