#include "ShaderList.h"
#include <algorithm>

VertexShader* ShaderList::m_pVS[VS_KIND_MAX];
PixelShader* ShaderList::m_pPS[PS_KIND_MAX];
DirectX::XMFLOAT4X4 ShaderList::m_wvp[3];

ShaderList::ShaderList()
{
}
ShaderList::~ShaderList()
{
}

void ShaderList::Init()
{
	MakeWorldVS();
	MakeAnimeVS();
	MakeUnlitPS();
	MakeLambertPS();
	MakeSpecularPS();
	MakeToonPS();
	MakeFogPS();
	MakePBRPS();

	DirectX::XMFLOAT4X4 mat[250];
	for (int i = 0; i < 250; ++i)
	{
		DirectX::XMStoreFloat4x4(&mat[i], DirectX::XMMatrixIdentity());
	}
	SetWorld(mat[0]);
	SetView(mat[0]);
	SetProjection(mat[0]);
	SetBones(mat);

	Model::Material material = {
		DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f),
		DirectX::XMFLOAT4(0.3f, 0.3f, 0.3f, 1.0f),
		DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f),
		nullptr
	};
	SetMaterial(material);
	SetLight(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), DirectX::XMFLOAT3(-1.0f, -1.0f, 1.0f));
	SetCameraPos(DirectX::XMFLOAT3(0.0f, 1.0f, -2.0f));
	SetFog(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), 50.0f, 50.0f);
	SetPBRMaterial(0.0f, 0.5f);
}

void ShaderList::Uninit()
{
	for (int i = 0; i < VS_KIND_MAX; ++i)
	{
		if (m_pVS[i])
		{
			delete m_pVS[i];
			m_pVS[i] = nullptr;
		}
	}
	for (int i = 0; i < PS_KIND_MAX; ++i)
	{
		if (m_pPS[i])
		{
			delete m_pPS[i];
			m_pPS[i] = nullptr;
		}
	}
}

VertexShader* ShaderList::GetVS(VSKind vs)
{
	return m_pVS[vs];
}
PixelShader* ShaderList::GetPS(PSKind ps)
{
	return m_pPS[ps];
}

void ShaderList::SetWorld(const DirectX::XMFLOAT4X4& world)
{
	m_wvp[0] = world;
	for (int i = 0; i < VS_KIND_MAX; ++i)
	{
		m_pVS[i]->WriteBuffer(0, m_wvp);
	}
}
void ShaderList::SetView(const DirectX::XMFLOAT4X4& view)
{
	m_wvp[1] = view;
	for (int i = 0; i < VS_KIND_MAX; ++i)
	{
		m_pVS[i]->WriteBuffer(0, m_wvp);
	}
}
void ShaderList::SetProjection(const DirectX::XMFLOAT4X4& proj)
{
	m_wvp[2] = proj;
	for (int i = 0; i < VS_KIND_MAX; ++i)
	{
		m_pVS[i]->WriteBuffer(0, m_wvp);
	}
}
void ShaderList::SetBones(DirectX::XMFLOAT4X4* bones200)
{
	m_pVS[VS_ANIME]->WriteBuffer(1, bones200);
}
void ShaderList::SetMaterial(const Model::Material& material)
{
	DirectX::XMFLOAT4 param[3] = {
		material.diffuse,
		material.ambient,
		material.specular
	};
	param[1].w = material.pTexture ? 1.0f : 0.0f;
	for (int i = 0; i < PS_KIND_MAX; ++i)
	{
		m_pPS[i]->SetTexture(0, material.pTexture);
		m_pPS[i]->WriteBuffer(0, param);
	}
}
void ShaderList::SetLight(DirectX::XMFLOAT4 color, DirectX::XMFLOAT3 dir)
{
	DirectX::XMFLOAT4 param[2] = {
		color
	};
	DirectX::XMStoreFloat4(&param[1], DirectX::XMVector3Normalize(
		DirectX::XMVectorSet(dir.x, dir.y, dir.z, 0.0f)
	));
	for (int i = 0; i < PS_KIND_MAX; ++i)
	{
		m_pPS[i]->WriteBuffer(1, param);
	}
}
void ShaderList::SetCameraPos(const DirectX::XMFLOAT3 pos)
{
	DirectX::XMFLOAT4 param[] = {
		{pos.x, pos.y, pos.z, 0.0f}
	};
	m_pPS[PS_SPECULAR]->WriteBuffer(2, param);
	m_pPS[PS_TOON]->WriteBuffer(2, param);
	m_pPS[PS_FOG]->WriteBuffer(2, param);

	m_pPS[PS_PBR]->WriteBuffer(2, param);
}
void ShaderList::SetFog(DirectX::XMFLOAT4 color, float start, float range)
{
	DirectX::XMFLOAT4 param[] = {
		color,
		{start, range, 0.0f, 0.0f}
	};
	m_pPS[PS_FOG]->WriteBuffer(3, param);
}

void ShaderList::MakeWorldVS()
{
	const char* code = R"EOT(
struct VS_IN {
	float3 pos : POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
};
struct VS_OUT {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float4 wPos : POSITION0;
};
cbuffer WVP : register(b0) {
	float4x4 world;
	float4x4 view;
	float4x4 proj;
};
VS_OUT main(VS_IN vin) {
	VS_OUT vout;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos = mul(vout.pos, world);
	vout.wPos = vout.pos;
	vout.pos = mul(vout.pos, view);
	vout.pos = mul(vout.pos, proj);
	vout.normal = mul(vin.normal, (float3x3)world);
	vout.uv = vin.uv;
	vout.color = vin.color;
	return vout;
})EOT";
	m_pVS[VS_WORLD] = new VertexShader();
	m_pVS[VS_WORLD]->Compile(code);
}
void ShaderList::MakeAnimeVS()
{
	const char* code = R"EOT(
struct VS_IN {
	float3 pos : POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float4 weight : WEIGHT0;
	uint4 index : INDEX0;
};
struct VS_OUT {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float4 wPos : POSITION0;
};
cbuffer WVP : register(b0) {
	float4x4 world;
	float4x4 view;
	float4x4 proj;
};
cbuffer Bone : register(b1) {
	float4x4 bone[200];
};
VS_OUT main(VS_IN vin) {
	VS_OUT vout;
	float4x4 anime;
	anime  = bone[vin.index.x] * vin.weight.x;
	anime += bone[vin.index.y] * vin.weight.y;
	anime += bone[vin.index.z] * vin.weight.z;
	anime += bone[vin.index.w] * vin.weight.w;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos = mul(vout.pos, anime);
	vout.pos = mul(vout.pos, world);
	vout.wPos = vout.pos;
	vout.pos = mul(vout.pos, view);
	vout.pos = mul(vout.pos, proj);
	vout.normal = vin.normal;
	vout.normal = mul(vout.normal, (float3x3)anime);
	vout.normal = mul(vout.normal, (float3x3)world);
	vout.uv = vin.uv;
	vout.color = vin.color;
	return vout;
})EOT";
	m_pVS[VS_ANIME] = new VertexShader();
	m_pVS[VS_ANIME]->Compile(code);
}
void ShaderList::MakeUnlitPS()
{
	const char* code = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
};
cbuffer Material : register(b0)
{
	float4 objDiffuse;
	float4 objAmbient;
	float4 objSpecular;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = float4(1.0f, 1.0f, 1.0f, 1.0f);
	if(objAmbient.a >= 1.0f)
		color = tex.Sample(samp, pin.uv);
	float3 diffuse = objDiffuse.rgb;
	color.rgb *= diffuse;
float3 low = color.rgb * 12.92f;
float3 high = 1.055f * pow(max(color.rgb, 0.0f), 1.0f / 2.4f) - 0.055f;

color.rgb = lerp(
    low,
    high,
    step(0.0031308f, color.rgb)
);
	return color;
})EOT";
	m_pPS[PS_UNLIT] = new PixelShader();
	m_pPS[PS_UNLIT]->Compile(code);
}
void ShaderList::MakeLambertPS()
{
	const char* code = R"EOT(
struct PS_IN
{
    float4 pos    : SV_POSITION;
    float3 normal : NORMAL0;
    float2 uv     : TEXCOORD0;
    float4 color  : COLOR0;
};

cbuffer Material : register(b0)
{
    float4 objDiffuse;
    float4 objAmbient;
    float4 objSpecular;
};

cbuffer Light : register(b1)
{
    float4 lightDiffuse;
    float4 lightDir;
};

Texture2D tex : register(t0);
SamplerState samp : register(s0);

float3 LinearToSRGB(float3 c)
{
    c = max(c, 0.0f);

    float3 low = c * 12.92f;
    float3 high =
        1.055f * pow(c, 1.0f / 2.4f) - 0.055f;

    return lerp(
        low,
        high,
        step(0.0031308f, c)
    );
}

float4 main(PS_IN pin) : SV_TARGET
{
    float4 color = float4(1, 1, 1, 1);

    if (objAmbient.a >= 1.0f)
    {
        color = tex.Sample(samp, pin.uv);
    }

    // 法線と光源方向
    float3 N = normalize(pin.normal);
    float3 L = normalize(-lightDir.xyz);

    float dotNL = saturate(dot(N, L));

    // 環境光 + 拡散光
    float3 ambient = float3(0.35f, 0.35f, 0.35f);
    float3 diffuse = lightDiffuse.rgb * dotNL;

    float3 lighting = ambient + diffuse;

    // FBXマテリアルカラー
    float3 baseColor = color.rgb * objDiffuse.rgb;

    // ライティング
    float3 result = baseColor * lighting;

    // 診断用：リニアからsRGBへ
    color.rgb = LinearToSRGB(result);

    return color;
}

)EOT";
	m_pPS[PS_LAMBERT] = new PixelShader();
	m_pPS[PS_LAMBERT]->Compile(code);
}
void ShaderList::MakeSpecularPS()
{
	const char* code = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float4 wPos : POSITION0;
};
cbuffer Material : register(b0)
{
	float4 objDiffuse;
	float4 objAmbient;
	float4 objSpecular;
};
cbuffer Light : register(b1)
{
	float4 lightDiffuse;
	float4 lightDir;
};
cbuffer Camera : register(b2)
{
	float4 cameraPos;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = float4(1.0f, 1.0f, 1.0f, 1.0f);
	if(objAmbient.a >= 1.0f)
		color = tex.Sample(samp, pin.uv);
	float3 N = normalize(pin.normal);
	float3 L = normalize(-lightDir);
	float3 V = normalize(cameraPos.xyz - pin.wPos.xyz);
	float3 R = reflect(-V, N);
	float dotNL = saturate(dot(N, L));
	float dotRL = saturate(dot(R, L));
	float3 diffuse = objDiffuse.rgb * lightDiffuse.rgb;
	float3 ambient = objAmbient.rgb * lightDiffuse.rgb;
	float3 specular = objSpecular.rgb * lightDiffuse.rgb;
	color.rgb *= saturate(lerp(diffuse * ambient, diffuse, dotNL));
	if(objSpecular.a >= 1.0f)
		color.rgb += specular * saturate(pow(dotRL, max(1.0f, objSpecular.a)));
	return color;
})EOT";
	m_pPS[PS_SPECULAR] = new PixelShader();
	m_pPS[PS_SPECULAR]->Compile(code);
}
void ShaderList::MakeToonPS()
{
	const char* code = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float4 wPos : POSITION0;
};
cbuffer Material : register(b0)
{
	float4 objDiffuse;
	float4 objAmbient;
	float4 objSpecular;
};
cbuffer Light : register(b1)
{
	float4 lightDiffuse;
	float4 lightDir;
};
cbuffer Camera : register(b2)
{
	float4 cameraPos;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = float4(1.0f, 1.0f, 1.0f, 1.0f);
	if(objAmbient.a >= 1.0f)
		color = tex.Sample(samp, pin.uv);
	float3 N = normalize(pin.normal);
	float3 L = normalize(-lightDir);
	float3 V = normalize(cameraPos.xyz - pin.wPos.xyz);
	float dotNL = saturate((dot(N, L) + 0.1f) / 1.1f);
	float3 diffuse = objDiffuse.rgb * lightDiffuse.rgb;
	float3 ambient = objAmbient.rgb * lightDiffuse.rgb;
	float3 specular = objSpecular.rgb * lightDiffuse.rgb;
	float toonNL = saturate(dotNL * 70.0f); // 陰の境目を柔らかく
	color.rgb *= saturate(lerp(diffuse * ambient, diffuse, toonNL));
	if(objSpecular.a >= 1.0f) {
		float3 R = reflect(-V, N);
		float dotRL = saturate(dot(R, L));
		float toonSpec = pow(dotRL, max(1.0f, objSpecular.a));
		toonSpec = saturate((toonSpec - 0.8f) / 0.2f);
		color.rgb += specular * saturate(toonSpec * 70.0f);
	}
	// エセアウトライン
	float edge = 1.0f - saturate(dot(V, N));
	edge = step(0.8f, edge);
	color.rgb *= 1.0f - edge;

	return color;
})EOT";
	m_pPS[PS_TOON] = new PixelShader();
	m_pPS[PS_TOON]->Compile(code);
}
void ShaderList::MakeFogPS()
{
	const char* code = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float4 wPos : POSITION0;
};
cbuffer Material : register(b0)
{
	float4 objDiffuse;
	float4 objAmbient;
	float4 objSpecular;
};
cbuffer Light : register(b1)
{
	float4 lightDiffuse;
	float4 lightDir;
};
cbuffer Camera : register(b2)
{
	float4 cameraPos;
};
cbuffer Param : register(b3)
{
	float4 fogColor;
	float fogStart;
	float fogRange;
	float2 dummy;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = float4(1.0f, 1.0f, 1.0f, 1.0f);
	if(objAmbient.a >= 1.0f)
		color = tex.Sample(samp, pin.uv);
	float3 N = normalize(pin.normal);
	float3 L = normalize(-lightDir);
	float dotNL = saturate((dot(N, L) + 0.5f) / 1.5f);
	float3 diffuse = objDiffuse.rgb * lightDiffuse.rgb;
	float3 ambient = objAmbient.rgb * lightDiffuse.rgb;
	color.rgb *= saturate(diffuse * dotNL + ambient);
	float vLen = length(pin.wPos.xyz - cameraPos.xyz);
	color.rgb = lerp(color.rgb, fogColor.rgb, saturate((vLen - fogStart) / fogRange));
	return color;
})EOT";
	m_pPS[PS_FOG] = new PixelShader();
	m_pPS[PS_FOG]->Compile(code);
}

void ShaderList::MakePBRPS()
{
	const char* code = R"EOT(

static const float PI = 3.14159265359f;

struct PS_IN
{
    float4 pos    : SV_POSITION;
    float3 normal : NORMAL0;
    float2 uv     : TEXCOORD0;
    float4 color  : COLOR0;
    float4 wPos   : POSITION0;
};

// 既存のMaterialと同じ構造
cbuffer Material : register(b0)
{
    float4 objDiffuse;
    float4 objAmbient;
    float4 objSpecular;
};

// 既存のLightと同じ構造
cbuffer Light : register(b1)
{
    float4 lightDiffuse;
    float4 lightDir;
};

// カメラ位置
cbuffer Camera : register(b2)
{
    float4 cameraPos;
};

// PBR専用パラメータ
cbuffer PBRParams : register(b3)
{
    float4 pbrParams;
    // x : metallic
    // y : roughness
};

Texture2D tex : register(t0);
SamplerState samp : register(s0);

// GGX法線分布関数
float DistributionGGX(
    float NdotH,
    float roughness)
{
    float a = roughness * roughness;
    float a2 = a * a;

    float NdotH2 = NdotH * NdotH;

    float denominator =
        NdotH2 * (a2 - 1.0f) + 1.0f;

    return a2 / max(
        PI * denominator * denominator,
        0.00001f
    );
}

// Smith幾何減衰の近似
float GeometrySchlickGGX(
    float NdotV,
    float roughness)
{
    float r = roughness + 1.0f;
    float k = (r * r) / 8.0f;

    return NdotV / max(
        NdotV * (1.0f - k) + k,
        0.00001f
    );
}

float GeometrySmith(
    float NdotV,
    float NdotL,
    float roughness)
{
    float ggxV =
        GeometrySchlickGGX(NdotV, roughness);

    float ggxL =
        GeometrySchlickGGX(NdotL, roughness);

    return ggxV * ggxL;
}

// Schlickフレネル反射
float3 FresnelSchlick(
    float cosTheta,
    float3 F0)
{
    return F0 +
        (1.0f - F0) *
        pow(1.0f - cosTheta, 5.0f);
}

// 既存Lambertと同じ手動sRGB変換
float3 LinearToSRGB(float3 c)
{
    c = max(c, 0.0f);

    float3 low = c * 12.92f;

    float3 high =
        1.055f * pow(c, 1.0f / 2.4f)
        - 0.055f;

    return lerp(
        low,
        high,
        step(0.0031308f, c)
    );
}

float4 main(PS_IN pin) : SV_TARGET
{
    // ===================================
    // 1. Base Color
    // ===================================
    float4 textureColor = float4(1, 1, 1, 1);

    // 既存のテクスチャ有無フラグ
    if (objAmbient.a >= 1.0f)
    {
        textureColor = tex.Sample(samp, pin.uv);
    }

    float3 albedo = textureColor.rgb;
        

    // ===================================
    // 2. Metallic / Roughness
    // ===================================
    float metallic = saturate(pbrParams.x);

    float roughness = clamp(
        pbrParams.y, 0.08f, 1.0f
    );

    // ===================================
    // 3. 法線・光源・視線方向
    // ===================================
    float3 N = normalize(pin.normal);

    float3 L = normalize(-lightDir.xyz);

    float3 V = normalize(
        cameraPos.xyz - pin.wPos.xyz
    );

    float3 H = normalize(V + L);

    float NdotL = saturate(dot(N, L));
    float NdotV = max(dot(N, V), 0.001f);
    float NdotH = saturate(dot(N, H));
    float VdotH = saturate(dot(V, H));

    // ===================================
    // 4. フレネルの基本反射率
    // ===================================
    float3 F0 = lerp(
        float3(0.04f, 0.04f, 0.04f),
        albedo,
        metallic
    );

    // ===================================
    // 5. Cook-Torrance BRDF
    // ===================================
    float D = DistributionGGX(
        NdotH, roughness
    );

    float G = GeometrySmith(
        NdotV, NdotL, roughness
    );

    float3 F = FresnelSchlick(
        VdotH, F0
    );

    float3 numerator = D * G * F;

    float denominator = max(
        4.0f * NdotV * NdotL,
        0.001f
    );

    float3 specular =
        numerator / denominator;

    // 拡散反射
    float3 kD = (1.0f - F)
              * (1.0f - metallic);

    float3 diffuse = kD * albedo / PI;

    // ===================================
    // 6. 直接光
    // ===================================
    float3 directLight =
        (diffuse + specular)
        * lightDiffuse.rgb
        * NdotL;

    // ===================================
    // 7. 仮の環境光
    // ===================================
    // 次のSTEPでIBLに置き換える
    float3 ambient =
        albedo * 0.22f * (1.0f - metallic);

    const float rimStrength = 0.5f;
    const float rimPower = 5.0f;
    const float3 rimColor = float3(0.12f, 0.55f, 0.85f);
    float edge = 1.0f - saturate(dot(N, V));
    float rim = pow(edge, rimPower);
    float3 result = ambient + directLight + rimColor * rim * rimStrength;

    // ===================================
    // 8. 最終出力
    // ===================================
    return float4(
        LinearToSRGB(result),
        textureColor.a * objDiffuse.a
    );
}

)EOT";

	m_pPS[PS_PBR] = new PixelShader();

	HRESULT hr = m_pPS[PS_PBR]->Compile(code);

	if (FAILED(hr))
	{
		OutputDebugStringA(
			"PS_PBR compile failed.\n"
		);
	}
}

void ShaderList::SetPBRMaterial(
	float metallic,
	float roughness)
{
	DirectX::XMFLOAT4 params(
		(std::max)(0.0f, (std::min)(metallic, 1.0f)),
		(std::max)(0.08f, (std::min)(roughness, 1.0f)),
		0.0f,
		0.0f
	);

	if (m_pPS[PS_PBR] != nullptr)
	{
		m_pPS[PS_PBR]->WriteBuffer(3, &params);
	}
}
