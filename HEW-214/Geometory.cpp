#include "Geometory.h"
#include <cmath>
#include <cstring>
#include <wrl/client.h>
#include <algorithm>
#include "SceneLightManager.h"
#include "ElectricLightManager.h"

MeshBuffer* Geometory::m_pBox;
MeshBuffer* Geometory::m_pCylinder;
MeshBuffer* Geometory::m_pSphere;
MeshBuffer* Geometory::m_pLines;
Shader* Geometory::m_pVS;
Shader* Geometory::m_pPS;
Shader* Geometory::m_pLineShader[2];
DirectX::XMFLOAT4X4 Geometory::m_WVP[3];
void* Geometory::m_pLineVtx;
int Geometory::m_lineCnt = 0;
namespace {
    struct alignas(16) WallLightingBuffer
    {
        DirectX::XMFLOAT4 settings; // enabled, electric count, albedo tint, ambient
        DirectX::XMFLOAT4 keyEnabled;
        SceneLightGPU key;
        ElectricLightGPU electric[4];
    };
    static_assert(sizeof(WallLightingBuffer) == 224, "Wall lighting HLSL layout");
    WallLightingBuffer wallLighting = {};
    constexpr UINT EffectVertexCapacity = 24000;
    struct EffectVertex { DirectX::XMFLOAT3 pos; DirectX::XMFLOAT4 color; };
    EffectVertex effectVertices[EffectVertexCapacity];
    UINT effectCount = 0;
    // Separate queue so a shadow flush never consumes existing additive effects.
    constexpr UINT ContactVertexCapacity = 6 * 128;
    EffectVertex contactVertices[ContactVertexCapacity];
    UINT contactCount = 0;
    static_assert(ContactVertexCapacity <= EffectVertexCapacity, "shared VB capacity");
    Microsoft::WRL::ComPtr<ID3D11Buffer> effectBuffer;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> effectDepth;
}

Shader* Geometory::m_pTexturePS = nullptr;
Shader* Geometory::m_pWallPS = nullptr;
Shader* Geometory::m_pContactShadowPS = nullptr;
ID3D11SamplerState* Geometory::m_pSampler = nullptr;
ID3D11ShaderResourceView* Geometory::m_pCurrentTexture = nullptr;

void Geometory::Init()
{
	for (int i = 0; i < 3; ++i)
		DirectX::XMStoreFloat4x4(&m_WVP[i], DirectX::XMMatrixIdentity());
	MakeBox();
	MakeCylinder();
	MakeSphere();
	MakeVS();
	MakePS();
	MakeTexturePS();
    MakeWallPS();
    MakeContactShadowPS();
	MakeLineShader();
	MakeLine();
    D3D11_BUFFER_DESC desc = {};
    desc.ByteWidth = sizeof(EffectVertex) * EffectVertexCapacity;
    desc.Usage = D3D11_USAGE_DYNAMIC;
    desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    GetDevice()->CreateBuffer(&desc, nullptr, effectBuffer.GetAddressOf());
    D3D11_DEPTH_STENCIL_DESC ds={};
    ds.DepthEnable=TRUE;
    ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
    ds.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
    ds.StencilEnable=FALSE;
    GetDevice()->CreateDepthStencilState(&ds,effectDepth.GetAddressOf());
}
void Geometory::Uninit()
{
    effectDepth.Reset();
    effectBuffer.Reset();
    effectCount = 0;
    contactCount = 0;
    delete[] reinterpret_cast<LineVertex*>(m_pLineVtx);
    m_pLineVtx = nullptr;
	SAFE_DELETE(m_pLineShader[1]);
	SAFE_DELETE(m_pLineShader[0]);
	SAFE_DELETE(m_pPS);
	SAFE_DELETE(m_pVS);
	SAFE_DELETE(m_pLines);
	SAFE_DELETE(m_pSphere);
	SAFE_DELETE(m_pCylinder);
	SAFE_DELETE(m_pBox);
	SAFE_DELETE(m_pTexturePS);
    SAFE_DELETE(m_pWallPS);
    SAFE_DELETE(m_pContactShadowPS);
    wallLighting = {};
	SAFE_RELEASE(m_pSampler);
	m_pCurrentTexture = nullptr;
}

void Geometory::SetWorld(DirectX::XMFLOAT4X4 world)
{
	m_WVP[0] = world;
}
void Geometory::SetView(DirectX::XMFLOAT4X4 view)
{
	m_WVP[1] = view;
}
void Geometory::SetProjection(DirectX::XMFLOAT4X4 proj)
{
	m_WVP[2] = proj;
}

void Geometory::AddLine(DirectX::XMFLOAT3 start, DirectX::XMFLOAT3 end, DirectX::XMFLOAT4 color)
{
	if (m_lineCnt < MAX_LINE_NUM)
	{
		LineVertex* pVtx = reinterpret_cast<LineVertex*>(m_pLineVtx);
		pVtx[m_lineCnt * 2 + 0] = { start.x, start.y, start.z, color.x, color.y, color.z, color.w};
		pVtx[m_lineCnt * 2 + 1] = { end.x, end.y, end.z, color.x, color.y, color.z, color.w };
		++m_lineCnt;
	}
}
void Geometory::DrawLines()
{
	m_pLineShader[0]->WriteBuffer(0, m_WVP);
	m_pLineShader[0]->Bind();
	m_pLineShader[1]->Bind();
	m_pLines->Write(m_pLineVtx);
	m_pLines->Draw(m_lineCnt * 2);
	m_lineCnt = 0;
}

void Geometory::AddTriangle(DirectX::XMFLOAT3 a, DirectX::XMFLOAT3 b,
    DirectX::XMFLOAT3 c, DirectX::XMFLOAT4 color)
{
    if (effectCount + 3 > EffectVertexCapacity) return;
    effectVertices[effectCount++] = {a,color};
    effectVertices[effectCount++] = {b,color};
    effectVertices[effectCount++] = {c,color};
}
void Geometory::AddRibbon(DirectX::XMFLOAT3 a, DirectX::XMFLOAT3 b,
    float width, DirectX::XMFLOAT4 color)
{
    float dx=b.x-a.x, dz=b.z-a.z;
    float len=std::sqrt(dx*dx+dz*dz);
    if (len < 0.0001f) return;
    float x=-dz/len*width*0.5f, z=dx/len*width*0.5f;
    DirectX::XMFLOAT3 al{a.x+x,a.y,a.z+z}, ar{a.x-x,a.y,a.z-z};
    DirectX::XMFLOAT3 bl{b.x+x,b.y,b.z+z}, br{b.x-x,b.y,b.z-z};
    AddTriangle(al,ar,bl,color); AddTriangle(bl,ar,br,color);
}
void Geometory::AddRing(DirectX::XMFLOAT3 c, float radius, float width,
    DirectX::XMFLOAT4 color, int segments)
{
    if (segments < 3 || radius <= width*0.5f) return;
    float inner=radius-width*0.5f, outer=radius+width*0.5f;
    for (int i=0;i<segments;++i)
    {
        float a=DirectX::XM_2PI*i/segments,b=DirectX::XM_2PI*(i+1)/segments;
        DirectX::XMFLOAT3 p0{c.x+std::cos(a)*inner,c.y,c.z+std::sin(a)*inner};
        DirectX::XMFLOAT3 p1{c.x+std::cos(a)*outer,c.y,c.z+std::sin(a)*outer};
        DirectX::XMFLOAT3 p2{c.x+std::cos(b)*inner,c.y,c.z+std::sin(b)*inner};
        DirectX::XMFLOAT3 p3{c.x+std::cos(b)*outer,c.y,c.z+std::sin(b)*outer};
        AddTriangle(p0,p1,p2,color); AddTriangle(p2,p1,p3,color);
    }
}
namespace
{
void DrawWorldBatch(const EffectVertex* vertices, UINT count,
    Shader* vertexShader, Shader* pixelShader,
    DirectX::XMFLOAT4X4 view, DirectX::XMFLOAT4X4 projection, bool additive)
{
    if (!count || !effectBuffer || !effectDepth || !vertexShader || !pixelShader) return;
    auto* ctx=GetContext();
    D3D11_MAPPED_SUBRESOURCE map={};
    if (FAILED(ctx->Map(effectBuffer.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map))) return;
    std::memcpy(map.pData,vertices,sizeof(EffectVertex)*count);
    ctx->Unmap(effectBuffer.Get(),0);
    Microsoft::WRL::ComPtr<ID3D11BlendState> blend;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depth;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> raster;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> layout;
    Microsoft::WRL::ComPtr<ID3D11Buffer> oldVB,oldCB;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> vs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> ps;
    UINT oldStride=0,oldOffset=0;
    D3D11_PRIMITIVE_TOPOLOGY topology=D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    ctx->IAGetInputLayout(layout.GetAddressOf());
    ctx->IAGetVertexBuffers(0,1,oldVB.GetAddressOf(),&oldStride,&oldOffset);
    ctx->IAGetPrimitiveTopology(&topology);
    ctx->VSGetShader(vs.GetAddressOf(),nullptr,nullptr);
    ctx->PSGetShader(ps.GetAddressOf(),nullptr,nullptr);
    ctx->VSGetConstantBuffers(0,1,oldCB.GetAddressOf());
    FLOAT factors[4]={}; UINT mask=0,ref=0;
    ctx->OMGetBlendState(blend.GetAddressOf(),factors,&mask);
    ctx->OMGetDepthStencilState(depth.GetAddressOf(),&ref);
    ctx->RSGetState(raster.GetAddressOf());
    SetBlendMode(additive ? BLEND_ADDALPHA : BLEND_ALPHA);
    ctx->OMSetDepthStencilState(effectDepth.Get(),0);
    SetCullingMode(D3D11_CULL_NONE);
    DirectX::XMFLOAT4X4 matrices[3];
    DirectX::XMStoreFloat4x4(&matrices[0],DirectX::XMMatrixIdentity());
    matrices[1]=view; matrices[2]=projection;
    vertexShader->WriteBuffer(0,matrices);
    vertexShader->Bind(); pixelShader->Bind();
    ID3D11Buffer* vb=effectBuffer.Get(); UINT stride=sizeof(EffectVertex),offset=0;
    ctx->IASetVertexBuffers(0,1,&vb,&stride,&offset);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->Draw(count,0);
    ctx->IASetInputLayout(layout.Get());
    ID3D11Buffer* restoreVB=oldVB.Get();
    ctx->IASetVertexBuffers(0,1,&restoreVB,&oldStride,&oldOffset);
    ctx->IASetPrimitiveTopology(topology);
    ctx->VSSetShader(vs.Get(),nullptr,0);
    ctx->PSSetShader(ps.Get(),nullptr,0);
    ID3D11Buffer* restoreCB=oldCB.Get();
    ctx->VSSetConstantBuffers(0,1,&restoreCB);
    ctx->OMSetBlendState(blend.Get(),factors,mask);
    ctx->OMSetDepthStencilState(depth.Get(),ref);
    ctx->RSSetState(raster.Get());
}
} // namespace

void Geometory::DrawEffectTriangles(DirectX::XMFLOAT4X4 view,
    DirectX::XMFLOAT4X4 projection, bool additive)
{
    const UINT count = effectCount;
    effectCount = 0;
    DrawWorldBatch(effectVertices, count, m_pLineShader[0], m_pLineShader[1], view, projection, additive);
}

void Geometory::AddContactShadow(DirectX::XMFLOAT3 center,
    float radiusX, float radiusZ, float yaw, float opacity)
{
    if (contactCount + 6 > ContactVertexCapacity || radiusX <= 0.0f ||
        radiusZ <= 0.0f || opacity <= 0.0f) return;
    const float c = std::cos(yaw), s = std::sin(yaw);
    const float alpha = (std::min)(1.0f, opacity);
    const float coords[4][2] = {{-1,-1},{1,-1},{-1,1},{1,1}};
    EffectVertex quad[4];
    for (int i=0; i<4; ++i)
    {
        const float u=coords[i][0], v=coords[i][1];
        const float x=u*radiusX, z=v*radiusZ;
        quad[i] = {{center.x + c*x + s*z, center.y, center.z - s*x + c*z},
            {u,v,0.0f,alpha}};
    }
    const int indices[6] = {0,1,2,2,1,3};
    for (int i : indices) contactVertices[contactCount++] = quad[i];
}

void Geometory::DrawContactShadows(DirectX::XMFLOAT4X4 view, DirectX::XMFLOAT4X4 projection)
{
    const UINT count = contactCount;
    contactCount = 0;
    DrawWorldBatch(contactVertices, count, m_pLineShader[0], m_pContactShadowPS, view, projection, false);
}

void Geometory::SetWallLighting(const SceneLightManager& scene, const ElectricLightGPU* lights,
    std::size_t count, bool enabled, float albedoTint, float ambientStrength)
{
    wallLighting = {};
    count = lights ? (std::min)(count, static_cast<std::size_t>(4)) : 0;
    wallLighting.settings = { enabled ? 1.0f : 0.0f,
        static_cast<float>(count), albedoTint, ambientStrength };
    if (scene.GetCount() > 0)
    {
        wallLighting.keyEnabled.x = 1.0f;
        wallLighting.key = scene.GetBuffer().lights[0];
    }
    for (std::size_t i = 0; i < count; ++i) wallLighting.electric[i] = lights[i];
    if (m_pWallPS) m_pWallPS->WriteBuffer(0, &wallLighting);
}

void Geometory::DrawWall()
{
    if (!m_pBox || !m_pVS || !m_pWallPS || !m_pSampler || !m_pCurrentTexture)
    {
        DrawBox();
        return;
    }
    m_pVS->WriteBuffer(0, m_WVP);
    m_pVS->Bind();
    m_pWallPS->Bind();
    GetContext()->PSSetShaderResources(0, 1, &m_pCurrentTexture);
    GetContext()->PSSetSamplers(0, 1, &m_pSampler);
    m_pBox->Draw();
}

void Geometory::DrawBox()
{
	if (m_pBox == nullptr)
		return;
	m_pVS->WriteBuffer(0, m_WVP);
	m_pVS->Bind();
	if (m_pCurrentTexture != nullptr && m_pTexturePS != nullptr && m_pSampler != nullptr)
	{
		m_pTexturePS->Bind();
		ID3D11ShaderResourceView* srv = m_pCurrentTexture;
		GetContext()->PSSetShaderResources(0, 1, &srv);
		GetContext()->PSSetSamplers(0,1,&m_pSampler);
	}
	else
	{
		m_pPS->Bind();

		ID3D11ShaderResourceView* nullSRV = nullptr;
		GetContext()->PSSetShaderResources(0, 1, &nullSRV);
	}
	m_pBox->Draw();
}
void Geometory::DrawCylinder()
{
	if (m_pCylinder == nullptr)
		return;
	m_pVS->WriteBuffer(0, m_WVP);
	m_pVS->Bind();
	m_pPS->Bind();
	m_pCylinder->Draw();
}
void Geometory::DrawSphere()
{
	if (m_pSphere == nullptr)
		return;
	m_pVS->WriteBuffer(0, m_WVP);
	m_pVS->Bind();
	m_pPS->Bind();
	m_pSphere->Draw();
}

void Geometory::SetTexture(ID3D11ShaderResourceView* texture)
{
	m_pCurrentTexture = texture;
}

void Geometory::MakeVS()
{
const char* VSCode = R"EOT(
struct VS_IN {
	float3 pos : POSITION0;
	float2 uv : TEXCOORD0;
};
struct VS_OUT {
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
    float3 localPos : TEXCOORD2;
};
cbuffer Matrix : register(b0) {
	float4x4 world;
	float4x4 view;
	float4x4 proj;
};
VS_OUT main(VS_IN vin) {
	VS_OUT vout;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos = mul(vout.pos, world);
    vout.worldPos = vout.pos.xyz;
    vout.localPos = vin.pos;
	vout.pos = mul(vout.pos, view);
	vout.pos = mul(vout.pos, proj);
	vout.uv = vin.uv;
	return vout;
})EOT";

	m_pVS = new VertexShader();
	m_pVS->Compile(VSCode);
}

void Geometory::MakePS()
{
#ifdef _DEBUG
	const char* PSCode = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float2 uv : TEXCOORD0;
};
float4 main(PS_IN pin) : SV_TARGET0 {
	float4 color = float4(1,1,1,1);
	float2 halfGrid = floor(abs(pin.uv) * 2.0f);
	float2 quatGrid = floor(abs(pin.uv) * 8.0f);

	float half = fmod(halfGrid.x + halfGrid.y, 2.0f);
	float quat = fmod(quatGrid.x + quatGrid.y, 2.0f);

	color.rgb = ((half * 0.1f) * quat + 0.45f) + (1 - quat) * 0.05f;
	return color;
})EOT";
#else
	const char* PSCode = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float2 uv : TEXCOORD0;
};
float4 main(PS_IN pin) : SV_TARGET0 {
	return float4(1.0f, 0.0f, 1.0f, 1.0f);
})EOT";
#endif

	m_pPS = new PixelShader();
	m_pPS->Compile(PSCode);
}
void Geometory::MakeLineShader()
{
	const char* VSCode = R"EOT(
struct VS_IN {
	float3 pos : POSITION0;
	float4 color : COLOR0;
};
struct VS_OUT {
	float4 pos : SV_POSITION;
	float4 color : COLOR0;
};
cbuffer Matrix : register(b0) {
	float4x4 world;
	float4x4 view;
	float4x4 proj;
};
VS_OUT main(VS_IN vin) {
	VS_OUT vout;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos = mul(vout.pos, view);
	vout.pos = mul(vout.pos, proj);
	vout.color = vin.color;
	return vout;
})EOT";

	const char* PSCode = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float4 color : COLOR0;
};
float4 main(PS_IN pin) : SV_TARGET0 {
	return pin.color;
})EOT";

	m_pLineShader[0] = new VertexShader();
	m_pLineShader[0]->Compile(VSCode);
	m_pLineShader[1] = new PixelShader();
	m_pLineShader[1]->Compile(PSCode);
}
void Geometory::MakeLine()
{
	m_pLineVtx = new LineVertex[MAX_LINE_NUM * 2];
	m_lineCnt = 0;
	MeshBuffer::Description desc = {};
	desc.pVtx = m_pLineVtx;
	desc.vtxCount = MAX_LINE_NUM * 2;
	desc.vtxSize = sizeof(LineVertex);
	desc.topology = D3D11_PRIMITIVE_TOPOLOGY_LINELIST;
	desc.isWrite = true;
	m_pLines = new MeshBuffer();
	m_pLines->Create(desc);
}

void Geometory::MakeTexturePS()
{
	const char* PSCode=R"EOT(
Texture2D g_Texture : register(t0);
SamplerState g_Sampler : register(s0);

struct PS_IN
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

float4 main(PS_IN pin) : SV_TARGET0
{
    return g_Texture.Sample(g_Sampler, pin.uv);
}

)EOT";

	m_pTexturePS = new PixelShader();

	HRESULT hr = m_pTexturePS->Compile(PSCode);

	if (FAILED(hr))
	{
		delete m_pTexturePS;
		m_pTexturePS = nullptr;
		return;
	}
	D3D11_SAMPLER_DESC desc = {};

	desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;

	desc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	desc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	desc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;

	desc.MaxLOD = D3D11_FLOAT32_MAX;

	hr = GetDevice()->CreateSamplerState(
		&desc,
		&m_pSampler
	);

	if (FAILED(hr))
	{
		delete m_pTexturePS;
		m_pTexturePS = nullptr;
	}
}


void Geometory::MakeWallPS()
{
    const char* code = R"EOT(
Texture2D wallTexture : register(t0);
SamplerState wallSampler : register(s0);
struct KeyLight
{
    float4 positionRadius;
    float4 colorIntensity;
    float4 directionInner;
    float4 outerType;
};
struct PointLight { float4 positionRadius; float4 colorIntensity; };
cbuffer WallLighting : register(b0)
{
    float4 settings;
    float4 keyEnabled;
    KeyLight key;
    PointLight electric[4];
};
struct PS_IN
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
    float3 localPos : TEXCOORD2;
};
float3 LinearToSRGB(float3 c)
{
    c = saturate(c);
    return lerp(12.92f*c, 1.055f*pow(c,1.0f/2.4f)-0.055f, step(0.0031308f,c));
}
// Wall boxes are axis-aligned, with local faces at +/- 0.5.
float3 BoxNormal(float3 p)
{
    float3 a = abs(p);
    if (a.x >= a.y && a.x >= a.z) return float3(sign(p.x),0,0);
    if (a.y >= a.z) return float3(0,sign(p.y),0);
    return float3(0,0,sign(p.z));
}
float3 PointIrradiance(float4 pr, float4 ci, float3 pos, float3 N, float angular)
{
    float3 delta = pr.xyz-pos;
    float d2 = dot(delta,delta);
    if (pr.w <= 0.0f || ci.w <= 0.0f || d2 >= pr.w*pr.w) return 0.0f;
    float3 L = delta*rsqrt(max(d2,0.0001f));
    float f = saturate(1.0f-d2/(pr.w*pr.w));
    return ci.rgb*ci.w*f*f/(1.0f+d2)*saturate(dot(N,L))*angular;
}
float4 main(PS_IN pin) : SV_TARGET0
{
    // Hardware SRGB decode has already converted the wall texture to linear.
    float4 tex = wallTexture.Sample(wallSampler,pin.uv);
    // Legacy comparison: return original display-encoded texture.
    if (settings.x < 0.5f) return float4(LinearToSRGB(tex.rgb),tex.a);
    float3 N = BoxNormal(pin.localPos);
    float3 albedo = tex.rgb * settings.z * float3(0.92f,0.97f,1.0f);
    // Ambient contact darkening; direct electricity still illuminates the base.
    float contact = lerp(0.48f,1.0f,smoothstep(0.1f,2.6f,pin.worldPos.y));
    float3 result = albedo * settings.w * contact;
    if (keyEnabled.x > 0.5f)
    {
        float3 fromLight = pin.worldPos-key.positionRadius.xyz;
        float angular = 1.0f;
        if (key.outerType.y > 0.5f)
        {
            float cosTheta = dot(fromLight*rsqrt(max(dot(fromLight,fromLight),0.0001f)),
                key.directionInner.xyz);
            float a = saturate((cosTheta-key.outerType.x)/max(key.directionInner.w-key.outerType.x,0.0001f));
            angular = a*a*(3.0f-2.0f*a);
        }
        result += albedo * 0.3183099f *
            PointIrradiance(key.positionRadius,key.colorIntensity,pin.worldPos,N,angular);
    }
    [loop] for(int i=0;i<(int)settings.y;++i)
        result += albedo * 0.3183099f *
            PointIrradiance(electric[i].positionRadius,electric[i].colorIntensity,pin.worldPos,N,1.0f);
    return float4(max(result,0.0f),tex.a);
}
)EOT";
    m_pWallPS = new PixelShader();
    if (FAILED(m_pWallPS->Compile(code)))
    {
        SAFE_DELETE(m_pWallPS);
        OutputDebugStringA("Wall lighting shader compile failed; using texture fallback.\n");
        return;
    }
    m_pWallPS->WriteBuffer(0, &wallLighting);
}

void Geometory::MakeContactShadowPS()
{
    // Ellipse UVs and opacity are interpolated through the existing line VS color.
    const char* code = R"EOT(
struct PS_IN
{
    float4 pos : SV_POSITION;
    float4 color : COLOR0;
};
float4 main(PS_IN pin) : SV_TARGET0
{
    float r2 = dot(pin.color.xy,pin.color.xy);
    float fade = 1.0f - smoothstep(0.05f,1.0f,r2);
    // Black alpha blend attenuates the linear HDR floor, with a soft edge.
    return float4(0.0f,0.0f,0.0f,fade*fade*saturate(pin.color.a));
}
)EOT";
    m_pContactShadowPS = new PixelShader();
    if (FAILED(m_pContactShadowPS->Compile(code)))
    {
        SAFE_DELETE(m_pContactShadowPS);
        OutputDebugStringA("Contact shadow shader compile failed.\n");
    }
}
