#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

// Shared geometry and shading for world-space and screen-space lightning.
namespace ElectricBoltStyle {
using DirectX::XMFLOAT3;
inline XMFLOAT3 Add(XMFLOAT3 a,XMFLOAT3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline XMFLOAT3 Sub(XMFLOAT3 a,XMFLOAT3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline XMFLOAT3 Mul(XMFLOAT3 a,float s){return {a.x*s,a.y*s,a.z*s};}
inline float Dot(XMFLOAT3 a,XMFLOAT3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline float Len(XMFLOAT3 a){return std::sqrt(Dot(a,a));}
inline XMFLOAT3 Cross(XMFLOAT3 a,XMFLOAT3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline XMFLOAT3 Unit(XMFLOAT3 a){float l=Len(a);return l>1e-6f?Mul(a,1/l):XMFLOAT3{0,0,0};}
inline XMFLOAT3 Mix(XMFLOAT3 a,XMFLOAT3 b,float t){return Add(a,Mul(Sub(b,a),t));}
inline float Sat(float x){return (std::max)(0.f,(std::min)(1.f,x));}
inline float Rnd(uint32_t s){s^=s>>16;s*=0x7feb352du;s^=s>>15;s*=0x846ca68bu;s^=s>>16;return float(s&0xffffffu)/16777216.f;}
inline float Signed(uint32_t s){return 2*Rnd(s)-1;}
inline int Segments(int requested){int n=2;while(n<requested&&n<64)n*=2;return n;}
inline void Midpoints(XMFLOAT3* p,int lo,int hi,XMFLOAT3 side,XMFLOAT3 up,float amplitude,uint32_t seed)
{
    if(hi-lo<=1)return;
    int mid=(lo+hi)/2;
    p[mid]=Add(Mix(p[lo],p[hi],.5f),Add(Mul(side,Signed(seed)*amplitude),Mul(up,Signed(seed+17u)*amplitude*.43f)));
    Midpoints(p,lo,mid,side,up,amplitude*.54f,seed*1664525u+1013904223u);
    Midpoints(p,mid,hi,side,up,amplitude*.54f,seed*22695477u+1u);
}
// p must have capacity >= 65. Same seed = same geometry; never randomize every render.
inline int Path(XMFLOAT3* p,XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 side,float amplitude,int requested,uint32_t seed,bool planar=false)
{
    int n=Segments(requested);
    auto axis=Unit(Sub(b,a));
    side=Unit(Sub(side,Mul(axis,Dot(side,axis))));
    if(Len(side)<.01f)side=Unit(Cross(axis,{0,1,0}));
    if(Len(side)<.01f)side=Unit(Cross(axis,{1,0,0}));
    auto up=planar?XMFLOAT3{0,0,0}:Unit(Cross(axis,side));
    p[0]=a;p[n]=b;
    Midpoints(p,0,n,side,up,(std::min)(amplitude,Len(Sub(b,a))*.38f),seed);
    return n;
}
}
// Analytic flipbook: eight seeded brightness frames, hot core + soft blue corona.
// No imported texture, no rectangular billboard boundary and no per-frame texture upload.
#define ELECTRIC_BOLT_PROFILE \
"float3 ElectricRadiance(float r,float u,float frame,float3 tint) {\n" \
" r=abs(r); float edge=1-smoothstep(.72,1.0,r);\n" \
" float corona=exp(-r*r*5.5)*edge; float shoulder=exp(-r*r*29.0);\n" \
" float core=exp(-r*r*70.0);\n" \
" float pattern=frac(sin(floor(u*13.0)+frame*3.71)*43758.5453);\n" \
" float packet=pow(saturate(1-abs(frac(u*1.7-frame*.125)-.5)*2),6);\n" \
" float flicker=.76+.20*pattern+.26*packet;\n" \
" return (tint*(.38*corona+1.15*shoulder)+lerp(tint,float3(1,1,1),.72)*core*3.2)*flicker*edge; }\n"
