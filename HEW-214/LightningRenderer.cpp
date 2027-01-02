
#include "LightningRenderer.h"
#include "ElectricBoltStyle.h"
#include <algorithm>
#include <cmath>
#include <cstring>
using namespace DirectX;

namespace
{
    const char* VS_CODE=R"HLSL(
cbuffer Matrix:register(b0){float4x4 world,view,proj;};
struct VSIn{float3 pos:POSITION0;float4 color:COLOR0;float2 uv:TEXCOORD0;float frame:TEXCOORD1;};
struct VSOut{float4 pos:SV_POSITION;float4 color:COLOR0;float2 uv:TEXCOORD0;float frame:TEXCOORD1;};
VSOut main(VSIn i){VSOut o;o.pos=mul(mul(mul(float4(i.pos,1),world),view),proj);
o.color=i.color;o.uv=i.uv;o.frame=i.frame;return o;}
)HLSL";
    const char* PS_CODE=ELECTRIC_BOLT_PROFILE R"HLSL(
struct PSIn{float4 pos:SV_POSITION;float4 color:COLOR0;float2 uv:TEXCOORD0;float frame:TEXCOORD1;};
float4 main(PSIn i):SV_TARGET{
    return float4(ElectricRadiance(i.uv.y,i.uv.x,i.frame,i.color.rgb)*i.color.a,0);
}
)HLSL";
}

LightningRenderer::~LightningRenderer() { Uninit(); }

bool LightningRenderer::Init()
{
    Uninit();
    m_vs = new VertexShader();
    m_ps = new PixelShader();
    if (FAILED(m_vs->Compile(VS_CODE)) || FAILED(m_ps->Compile(PS_CODE)))
    {
        Uninit(); return false;
    }

    D3D11_BUFFER_DESC vb = {};
    vb.ByteWidth = sizeof(Vertex) * MAX_VERTICES;
    vb.Usage = D3D11_USAGE_DYNAMIC;
    vb.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(GetDevice()->CreateBuffer(&vb, nullptr, &m_vertexBuffer)))
    {
        Uninit(); return false;
    }

    D3D11_BLEND_DESC bs = {};
    auto& rt = bs.RenderTarget[0];
    rt.BlendEnable = TRUE;
    rt.SrcBlend = D3D11_BLEND_ONE;
    rt.DestBlend = D3D11_BLEND_ONE;
    rt.BlendOp = D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha = D3D11_BLEND_ZERO;
    rt.DestBlendAlpha = D3D11_BLEND_ONE;
    rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(GetDevice()->CreateBlendState(&bs, &m_blend)))
    {
        Uninit(); return false;
    }

    D3D11_DEPTH_STENCIL_DESC ds = {};
    ds.DepthEnable = TRUE;
    ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    ds.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(GetDevice()->CreateDepthStencilState(&ds, &m_depth)))
    {
        Uninit(); return false;
    }

    ds.DepthEnable=FALSE;
    if(FAILED(GetDevice()->CreateDepthStencilState(&ds,&m_noDepth))){Uninit();return false;}
    D3D11_RASTERIZER_DESC rs = {};
    rs.FillMode = D3D11_FILL_SOLID;
    rs.CullMode = D3D11_CULL_NONE;
    rs.DepthClipEnable = TRUE;
    if (FAILED(GetDevice()->CreateRasterizerState(&rs, &m_raster)))
    {
        Uninit(); return false;
    }

    m_vertices.reserve(MAX_VERTICES);
    return true;
}

void LightningRenderer::Uninit()
{
    m_vertices.clear();
    SAFE_RELEASE(m_noDepth);
    SAFE_RELEASE(m_raster);
    SAFE_RELEASE(m_depth);
    SAFE_RELEASE(m_blend);
    SAFE_RELEASE(m_vertexBuffer);
    SAFE_DELETE(m_ps);
    SAFE_DELETE(m_vs);
}

// A connected camera-facing ribbon. One continuous cross-section at each joint.
// Arc length is used to clip a traveling discharge without changing its seed.
void LightningRenderer::Path(const XMFLOAT3* p,int count,XMFLOAT3 eye,float width,
    XMFLOAT3 tint,float intensity,float front,float tail,int frame,bool branch)
{
    using namespace ElectricBoltStyle;
    if(!p||count<2||count>65||width<=0||intensity<=0||front<=tail)return;
    float u[65]={}; XMFLOAT3 side[65]={};
    for(int i=1;i<count;++i)u[i]=u[i-1]+Len(Sub(p[i],p[i-1]));
    const float total=u[count-1];if(total<1.e-5f)return;
    for(int i=0;i<count;++i)
    {
        auto tangent=Unit(Sub(p[(std::min)(count-1,i+1)],p[(std::max)(0,i-1)]));
        auto normal=Unit(Cross(tangent,Sub(eye,p[i])));
        // Orthographic title bolts lie exactly in the XY plane.
        if(std::abs(eye.z-p[i].z)>90000.f)normal=Unit({-tangent.y,tangent.x,0});
        if(Len(normal)<.01f)normal=Unit(Cross(tangent,{0,1,0}));
        if(Len(normal)<.01f)normal=Unit(Cross(tangent,{1,0,0}));
        if(i&&Dot(side[i-1],normal)<0)normal=Mul(normal,-1);
        side[i]=normal;
    }
    auto vertex=[&](int i,float t,float sign)->Vertex {
        float v=(u[i]+(u[i+1]-u[i])*t)/total;
        auto center=Mix(p[i],p[i+1],t);
        auto offset=Unit(Mix(side[i],side[i+1],t));
        const float taper=branch?(1-.83f*v):(.86f+.14f*std::sin(v*DirectX::XM_PI)-.28f*v);
        const float variation=.84f+.16f*std::sin(v*17.f+float(frame)*.7f);
        float endFade=branch?(1-.82f*v):1.f;
        // Soft head/tail; do not dim the ends of a full-length ordinary arc.
        if(front<.999f)endFade*=.45f+.55f*Sat((front-v)*25.f);
        if(tail>0.f)endFade*=Sat((v-tail)*13.f);
        return {ElectricBoltStyle::Add(center,Mul(offset,sign*width*2.4f*taper*variation)),
            {tint.x,tint.y,tint.z,intensity*endFade},{v,sign},float(frame&7)};
    };
    for(int i=0;i<count-1;++i)
    {
        if(m_vertices.size()+6>MAX_VERTICES)return;
        float a=u[i]/total,b=u[i+1]/total;
        if(b<=tail||a>=front||b-a<1.e-6f)continue;
        float l=Sat((tail-a)/(b-a)),r=Sat((front-a)/(b-a));
        auto al=vertex(i,l,-1),ar=vertex(i,l,1),bl=vertex(i,r,-1),br=vertex(i,r,1);
        m_vertices.insert(m_vertices.end(),{al,ar,bl,bl,ar,br});
    }
}

void LightningRenderer::AddBolt(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 eye,uint32_t seed,int segments,
    float jitter,float width,float intensity,XMFLOAT3 tint,int branches,float front,float tail,bool planar,int frame)
{
    using namespace ElectricBoltStyle;
    auto axis=Unit(Sub(b,a));
    if(!m_vertexBuffer||Len(axis)<.01f||intensity<=0||front<=tail)return;
    auto side=planar?Unit(XMFLOAT3{-axis.y,axis.x,0}):Unit(Cross(axis,Sub(eye,Mix(a,b,.5f))));
    if(Len(side)<.01f)side=Unit(Cross(axis,{0,1,0}));
    if(Len(side)<.01f)side=Unit(Cross(axis,{1,0,0}));
    XMFLOAT3 pts[65];
    int n=ElectricBoltStyle::Path(pts,a,b,side,jitter,segments,seed,planar);
    if(frame<0)frame=int(seed&7u);
    Path(pts,n+1,eye,width,tint,intensity,front,tail,frame,false);
    branches=(std::max)(0,(std::min)(branches,4));
    const float length=Len(Sub(b,a));
    for(int j=0;j<branches;++j)
    {
        uint32_t k=seed+uint32_t(j)*3919u+99u;
        int idx=(std::max)(1,(std::min)(n-1,int((j+.30f+.40f*Rnd(k))*n/(branches+1))));
        float t=float(idx)/n;
        if(t<tail||t>front)continue;
        float dir=Rnd(k+1)>.5f?1.f:-1.f;
        float scale=(.14f+.19f*Rnd(k+2))*length;
        auto end=ElectricBoltStyle::Add(pts[idx],ElectricBoltStyle::Add(Mul(axis,scale*.67f),Mul(side,scale*dir)));
        XMFLOAT3 twig[65];
        int sub=ElectricBoltStyle::Path(twig,pts[idx],end,side,scale*.22f,4,k,planar);
        Path(twig,sub+1,eye,width*.47f,tint,intensity*.72f,Sat((front-t)*8.f),0,frame,true);
        // Small detached discharge beyond the tip (a spark, not a square sprite).
        if(Rnd(k+6)>.43f)
        {
            XMFLOAT3 spark[2]={ElectricBoltStyle::Add(end,Mul(side,scale*dir*.09f)),
                ElectricBoltStyle::Add(end,ElectricBoltStyle::Add(Mul(side,scale*dir*.22f),Mul(axis,scale*.10f)))};
            Path(spark,2,eye,width*.24f,tint,intensity*.55f,1,0,frame,true);
        }
    }
}

void LightningRenderer::Add(const LightningArc& arc,const XMFLOAT3& cameraPos)
{
    if(!m_vertexBuffer||!arc.IsActive())return;
    const auto& points=arc.GetPoints();
    auto base=arc.GetColor();
    const XMFLOAT3 tint={base.x*.48f,base.y*.65f,base.z};
    const float alpha=arc.GetAlpha();
    const int frame=int(alpha*29.f)&7;
    Path(points.data(),int(points.size()),cameraPos,arc.GetWidth(),tint,alpha,1,0,frame,false);
    for(const auto& branch:arc.GetBranches())
    {
        Path(branch.data(),int(branch.size()),cameraPos,arc.GetWidth()*arc.GetBranchWidthScale(),
            tint,alpha*.7f,1,0,frame,true);
        if(branch.size()>1)
        {
            using namespace ElectricBoltStyle;
            auto tip=branch.back(),dir=Unit(Sub(tip,branch[branch.size()-2]));
            float length=arc.GetWidth()*4;
            XMFLOAT3 spark[2]={ElectricBoltStyle::Add(tip,Mul(dir,length*.25f)),ElectricBoltStyle::Add(tip,Mul(dir,length))};
            Path(spark,2,cameraPos,arc.GetWidth()*.3f,tint,alpha*.48f,1,0,frame,true);
        }
    }
}

void LightningRenderer::Flush(const XMFLOAT4X4& view, const XMFLOAT4X4& projection,bool depthTest)
{
    if(m_vertices.empty())return;
    if (!m_vs || !m_ps || !m_vertexBuffer)
    {
        m_vertices.clear(); return;
    }
    auto* ctx = GetContext();

    ID3D11BlendState* oldBlend = nullptr;
    ID3D11DepthStencilState* oldDepth = nullptr;
    ID3D11RasterizerState* oldRaster = nullptr;
    FLOAT oldBlendFactor[4] = {};
    UINT oldMask = 0, oldStencil = 0;
    ctx->OMGetBlendState(&oldBlend, oldBlendFactor, &oldMask);
    ctx->OMGetDepthStencilState(&oldDepth, &oldStencil);
    ctx->RSGetState(&oldRaster);

    const FLOAT factor[4] = {};
    ctx->OMSetBlendState(m_blend, factor, 0xffffffff);
    ctx->OMSetDepthStencilState(depthTest?m_depth:m_noDepth, 0);
    ctx->RSSetState(m_raster);

    Matrices matrices;
    XMStoreFloat4x4(&matrices.world, XMMatrixIdentity());
    matrices.view = view;
    matrices.proj = projection;
    m_vs->WriteBuffer(0, &matrices);
    m_vs->Bind();
    m_ps->Bind();

    const UINT stride = sizeof(Vertex), offset = 0;
    ctx->IASetVertexBuffers(0, 1, &m_vertexBuffer, &stride, &offset);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    D3D11_MAPPED_SUBRESOURCE mapped={};
    if(SUCCEEDED(ctx->Map(m_vertexBuffer,0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))
    {
        std::memcpy(mapped.pData,m_vertices.data(),m_vertices.size()*sizeof(Vertex));
        ctx->Unmap(m_vertexBuffer,0);
        ctx->Draw(static_cast<UINT>(m_vertices.size()),0);
    }

    ctx->OMSetBlendState(oldBlend, oldBlendFactor, oldMask);
    ctx->OMSetDepthStencilState(oldDepth, oldStencil);
    ctx->RSSetState(oldRaster);
    SAFE_RELEASE(oldBlend);
    SAFE_RELEASE(oldDepth);
    SAFE_RELEASE(oldRaster);
    m_vertices.clear();
}
