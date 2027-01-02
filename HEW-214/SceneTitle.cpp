#include "SceneTitle.h"
#include "Input.h"
#include "DirectX.h"
#include "Defines.h"
#include "GameTime.h"
#include "SoundManager.h"
#include "Camera.h"
#include "Model.h"
#include "ShaderList.h"
#include "Geometory.h"
#include "Texture.h"
#include "Sprite.h"
#include "FloorRenderer.h"
#include "BloomEffect.h"
#include "SpotShadowMap.h"
#include "SceneLightManager.h"
#include <wrl/client.h>
#include <d3dcompiler.h>
#include <DirectXTex/DirectXTex.h>
#include <cstring>
#include <cstdint>
#include "EffekseerManager.h"
#include "Rect2DRenderer.h"
#include "Font/FontSystem.h"
#include <Windows.h>
#include <Xinput.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <fstream>

#pragma comment(lib, "Xinput.lib")
#pragma comment(lib, "d3dcompiler.lib")

using namespace DirectX;
namespace
{
    // タイトル専用の演出設定。時間は秒単位。
    constexpr float FirstFlash = 1.2f;
    constexpr float FlashIntervalMin = 3.65f;
    constexpr float FlashIntervalMax = 6.4f;
    constexpr float FlashLife = 0.38f;
    constexpr float LightningEffectScale = 0.16f;
    constexpr float LightningEffectSpeed = 1.15f;
    constexpr float LightningEffectLife = 0.48f;
    constexpr float FloorFlashPower = 4.8f;
    constexpr float SearchWaitMin = 0.55f;
    constexpr float SearchWaitMax = 1.65f;
    constexpr float ReactionMin = 0.08f;
    constexpr float ReactionMax = 0.52f;
    constexpr float TrackHoldMin = 0.60f;
    constexpr float TrackHoldMax = 1.40f;
    constexpr float SearchTurnMin = 0.85f;
    constexpr float SearchTurnMax = 2.0f;
    constexpr float TrackTurnMin = 2.6f;
    constexpr float TrackTurnMax = 4.3f;
    constexpr float WorldDarken = 0.10f; // 背景だけにかける暗幕の強さ
    constexpr float FloorDirectional = 0.12f;
    constexpr float FloorAmbient = 0.34f; // 床レンダラーの代替描画時の環境光
    constexpr float TitleExposure = 0.82f; // タイトルの露出（全体の明るさ）

    // カメラを滑らかなノイズで揺らす（周期的な往復や急な位置変化を防ぐ）。
    constexpr float HandheldPosition=0.115f;
    constexpr float HandheldAim=0.22f;
    constexpr float HandheldSpeed=0.75f;
    constexpr float BackgroundBlurStrength=2.30f; // 1080p 基準のガウスブラーの幅
    constexpr unsigned TitleShadowResolution=1024;
    constexpr float ShadowRefreshSeconds=1.0f/30.0f;
    constexpr float KeyLightIntensity=160.0f;
    constexpr float ShadowStrength=0.93f;
    // タイトル専用の材質設定。既存テクスチャ自体は変更しない。
    constexpr float FloorTextureRepeat=2.4f;
    constexpr float WallTextureRepeat=3.6f;
    constexpr float WallRelief=1.4f;
    constexpr float FloorRoughness=0.78f;
    constexpr float SurfaceStains=0.85f;
    constexpr float MaterialFlashPower=16.0f;
    // タイトル専用のライティング設定。本編には影響しない。
    constexpr float FloorAmbientFinal=0.70f; // 床の環境光
    constexpr float FloorFlashReflection=0.22f;
    constexpr float FloorFillPower=9.0f;
    constexpr float RobotRimPower=0.26f; // 敵の輪郭光
    constexpr float RobotKeyPower=1.45f; // 敵の主照明
    constexpr float RobotFlashPower=8.0f;
    constexpr float AirHaze=0.055f;
    constexpr float DustOpacity=0.105f;
    const XMFLOAT3 RimLightPosition={-5.0f,3.6f,5.2f};
    const XMFLOAT3 KeyLightPosition={4.5f,3.4f,-4.8f};
    const XMFLOAT3 KeyLightDirection={-4.5f,-2.4f,8.0f};

    // 雷の発生候補座標。敵の位置とは独立しており、窓の奥も含む。
    const std::array<XMFLOAT3,7> FlashLocations = {{
        {-3.30f,0.65f,0.10f}, {3.55f,0.55f,0.10f},
        {-4.60f,0.65f,4.40f}, {4.85f,0.70f,4.50f},
        {-0.30f,0.55f,-3.40f}, {0.30f,0.65f,4.90f},
        {4.9f,2.75f,9.15f}
    }};

    float Clamp01(float x) { return (std::max)(0.0f, (std::min)(1.0f, x)); }
    XMFLOAT4X4 Matrix(FXMMATRIX m)
    {
        XMFLOAT4X4 result;
        XMStoreFloat4x4(&result, XMMatrixTranspose(m));
        return result;
    }
    void RequestGameExit()
    {
        auto* chain = GetSwapChain();
        DXGI_SWAP_CHAIN_DESC desc = {};
        if (chain && SUCCEEDED(chain->GetDesc(&desc)) && desc.OutputWindow)
            PostMessage(desc.OutputWindow, WM_CLOSE, 0, 0);
    }

    float NoisePoint(std::uint32_t index,std::uint32_t seed)
    {
        std::uint32_t x=index*747796405u+seed*2891336453u+277803737u;
        x=((x>>( (x>>28u)+4u ))^x)*277803737u;
        x=(x>>22u)^x;
        return float(x & 0x00ffffffu)/8388607.5f-1.0f;
    }
    float SmoothNoise(float t,std::uint32_t seed)
    {
        const float base=std::floor(t);
        const auto i=static_cast<std::uint32_t>(base);
        float f=t-base;
        f=f*f*f*(f*(f*6-15)+10);
        const float a=NoisePoint(i,seed),b=NoisePoint(i+1,seed);
        return a+(b-a)*f;
    }
    float HandheldNoise(float t,std::uint32_t seed)
    {
        return 0.80f*SmoothNoise(t*HandheldSpeed,seed)
            +0.20f*SmoothNoise(t*2.7f+3.0f,seed+19);
    }

    class TitleCamera : public Camera
    {
    public:
        void Update() override {}
        void Configure(float aspect, float time)
        {
            const float x=HandheldNoise(time,31)*HandheldPosition;
            const float y=HandheldNoise(time,67)*HandheldPosition*0.65f;
            const float z=HandheldNoise(time,91)*HandheldPosition*0.45f;
            const float aimX=HandheldNoise(time,127)*HandheldAim;
            const float aimY=HandheldNoise(time,193)*HandheldAim*0.68f;
            m_pos={x,2.35f+y,-8.0f+z};
            m_look={x+aimX,1.30f+y+aimY,2.0f+z};
            m_up={0,1,0};
            m_fovy=XMConvertToRadians(42.0f);
            m_aspect=aspect;
            m_near=0.1f;
            m_far=60.0f;
        }
    };

    float WrapAngle(float a)
    {
        return std::atan2(std::sin(a),std::cos(a));
    }

    float TurnTowards(float current,float target,float maxStep)
    {
        float delta=WrapAngle(target-current);
        delta=(std::max)(-maxStep,(std::min)(maxStep,delta));
        return WrapAngle(current+delta);
    }

    struct Robot
    {
        XMFLOAT3 pos;
        float scale;
        float yaw;
        float targetYaw;
        float turnSpeed=1.3f;
        float waitTimer=0;
        float reactionTimer=0;
        bool reactionPending=false;
        XMFLOAT3 lookAt={};
        Robot(XMFLOAT3 p, float s, float y, float initialWait)
            : pos(p), scale(s), yaw(WrapAngle(y)), targetYaw(yaw), waitTimer(initialWait) {}
    };

    // タイトル専用ブラー。3Dシーンをテクスチャへ描画し、半解像度でぼかす。
    // 最後にバックバッファへ戻し、メニューとフェードはブラーの後に描く。
    class TitleBackgroundBlur
    {
        using Blob = Microsoft::WRL::ComPtr<ID3DBlob>;
        Microsoft::WRL::ComPtr<ID3D11VertexShader> vs;
        Microsoft::WRL::ComPtr<ID3D11PixelShader> ps;
        Microsoft::WRL::ComPtr<ID3D11Buffer> constants;
        Microsoft::WRL::ComPtr<ID3D11SamplerState> sampler;
        std::unique_ptr<RenderTarget> source, half;
        UINT width=0,height=0;
        bool ready=false;
        struct alignas(16) Params { float stepX,stepY,pad0,pad1; };

        bool InitShaders()
        {
            auto* dev=GetDevice();
            if (!dev) return false;
            if (vs && ps && constants && sampler) return true;
            vs.Reset(); ps.Reset(); constants.Reset(); sampler.Reset();
            static const char* vertex=R"HLSL(
struct VOut { float4 pos:SV_POSITION; float2 uv:TEXCOORD0; };
VOut main(uint id:SV_VertexID)
{
    VOut o;
    o.uv=float2((id << 1) & 2, id & 2);
    o.pos=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);
    return o;
}
)HLSL";
            static const char* pixel=R"HLSL(
Texture2D image:register(t0);
SamplerState clampLinear:register(s0);
cbuffer Settings:register(b0) { float2 stepUV; float2 pad; };
float4 main(float4 pos:SV_POSITION,float2 uv:TEXCOORD0):SV_TARGET
{
    // Linear sampling combines pairs of Gaussian taps.
    float3 sum=image.Sample(clampLinear,uv).rgb*0.227027;
    sum+=(image.Sample(clampLinear,uv+stepUV*1.384615).rgb
        +image.Sample(clampLinear,uv-stepUV*1.384615).rgb)*0.316216;
    sum+=(image.Sample(clampLinear,uv+stepUV*3.230769).rgb
        +image.Sample(clampLinear,uv-stepUV*3.230769).rgb)*0.070270;
    return float4(sum,1);
}
)HLSL";
            Blob v,p,errors;
            if (FAILED(D3DCompile(vertex,std::strlen(vertex),nullptr,nullptr,nullptr,
                "main","vs_5_0",D3DCOMPILE_ENABLE_STRICTNESS,0,v.GetAddressOf(),errors.GetAddressOf())))
                return false;
            errors.Reset();
            if (FAILED(D3DCompile(pixel,std::strlen(pixel),nullptr,nullptr,nullptr,
                "main","ps_5_0",D3DCOMPILE_ENABLE_STRICTNESS,0,p.GetAddressOf(),errors.GetAddressOf())))
                return false;
            if (FAILED(dev->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,vs.GetAddressOf()))
                || FAILED(dev->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,ps.GetAddressOf())))
                return false;
            D3D11_BUFFER_DESC cb={};
            cb.ByteWidth=sizeof(Params);
            cb.Usage=D3D11_USAGE_DEFAULT;
            cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
            if (FAILED(dev->CreateBuffer(&cb,nullptr,constants.GetAddressOf()))) return false;
            D3D11_SAMPLER_DESC sd={};
            sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;
            sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
            sd.MaxLOD=D3D11_FLOAT32_MAX;
            sd.ComparisonFunc=D3D11_COMPARISON_NEVER;
            sd.MaxAnisotropy=1;
            return SUCCEEDED(dev->CreateSamplerState(&sd,sampler.GetAddressOf()));
        }

        void Pass(RenderTarget* dst,ID3D11ShaderResourceView* input,float dx,float dy)
        {
            auto* ctx=GetContext();
            ID3D11ShaderResourceView* none=nullptr;
            ctx->PSSetShaderResources(0,1,&none);
            SetRenderTargets(1,&dst,nullptr);
            SetDepthTest(DEPTH_DISABLE); SetBlendMode(BLEND_NONE);
            SetCullingMode(D3D11_CULL_NONE);
            Params p={dx,dy,0,0};
            ctx->UpdateSubresource(constants.Get(),0,nullptr,&p,0,0);
            ID3D11Buffer* cb=constants.Get();
            ID3D11SamplerState* smp=sampler.Get();
            ctx->VSSetShader(vs.Get(),nullptr,0);
            ctx->PSSetShader(ps.Get(),nullptr,0);
            ctx->GSSetShader(nullptr,nullptr,0);
            ctx->HSSetShader(nullptr,nullptr,0);
            ctx->DSSetShader(nullptr,nullptr,0);
            ctx->PSSetConstantBuffers(0,1,&cb);
            ctx->PSSetSamplers(0,1,&smp);
            ctx->PSSetShaderResources(0,1,&input);
            ctx->IASetInputLayout(nullptr);
            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            ctx->Draw(3,0);
            ctx->PSSetShaderResources(0,1,&none);
        }
    public:
        bool Resize(UINT w,UINT h)
        {
            if (w==width && h==height) return ready;
            width=w; height=h; ready=false;
            source.reset(); half.reset();
            if (!w || !h || !InitShaders()) return false;
            auto a=std::make_unique<RenderTarget>();
            auto b=std::make_unique<RenderTarget>();
            if (FAILED(a->Create(DXGI_FORMAT_R8G8B8A8_UNORM,w,h)) ||
                FAILED(b->Create(DXGI_FORMAT_R8G8B8A8_UNORM,(std::max)(1u,(w+1)/2),(std::max)(1u,(h+1)/2))))
                return false;
            source=std::move(a); half=std::move(b);
            ready=true;
            return true;
        }
        RenderTarget* Source() const { return ready?source.get():nullptr; }
        void Composite(RenderTarget* back,DepthStencil* depth,float strength)
        {
            if (!ready || !back) return;
            const float pixels=strength*height/1080.0f;
            Pass(half.get(),source->GetResource(),pixels/width,0);
            Pass(back,half->GetResource(),0,pixels/height);
            SetRenderTargets(1,&back,depth);
            SetSamplerState(SAMPLER_LINEAR);
        }
    };

    // 床・コンクリート壁・金属部材のタイトル専用レンダラー。
    // 既存の材質テクスチャと敵のシャドウマップを使用する。
    class TitleStageSurface
    {
        VertexShader vs;
        PixelShader ps;
        MeshBuffer mesh;
        Microsoft::WRL::ComPtr<ID3D11SamplerState> comparison,materialSampler;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> concrete,baseMap,normalMap,roughMap,metalMap;
        bool wallMapOK=false,floorMapsOK=false;
        // 色テクスチャと材質データの両方にミップマップを作成する。
        static bool LoadMap(const wchar_t* path,bool srgb,
            Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& out)
        {
            DirectX::TexMetadata meta={};
            DirectX::ScratchImage img,mips;
            if (FAILED(DirectX::LoadFromWICFile(path,srgb?DirectX::WIC_FLAGS_FORCE_SRGB:
                DirectX::WIC_FLAGS_IGNORE_SRGB,&meta,img))) return false;
            if (srgb && !img.OverrideFormat(DirectX::MakeSRGB(img.GetMetadata().format))) return false;
            meta=img.GetMetadata();
            const DirectX::ScratchImage* source=&img;
            if (meta.mipLevels==1 && (meta.width>1||meta.height>1) &&
                SUCCEEDED(DirectX::GenerateMipMaps(img.GetImages(),img.GetImageCount(),meta,
                    DirectX::TEX_FILTER_DEFAULT,0,mips))) source=&mips;
            HRESULT hr=DirectX::CreateShaderResourceView(GetDevice(),source->GetImages(),
                source->GetImageCount(),source->GetMetadata(),out.ReleaseAndGetAddressOf());
            if (FAILED(hr) && source!=&img)
                hr=DirectX::CreateShaderResourceView(GetDevice(),img.GetImages(),img.GetImageCount(),
                    meta,out.ReleaseAndGetAddressOf());
            return SUCCEEDED(hr);
        }
        struct Vertex { XMFLOAT3 p,n; };
        struct alignas(16) VSData
        {
            XMFLOAT4X4 world,view,projection;
        };
        struct alignas(16) PSData
        {
            XMFLOAT4X4 lightVP;
            XMFLOAT4 lightPos,lightDirection,shadowSettings;
            XMFLOAT4 cameraPos,flashPosRadius,flashColorPower,surface,controls;
            XMFLOAT4 fillPosPower,polish;
        };
    public:
        enum Kind { Concrete=0, Floor=1, Metal=2, Accent=3 };
        bool HasFloor() const { return floorMapsOK; }
        bool Init()
        {
            static const char* v=R"HLSL(
struct In { float3 p:POSITION; float3 n:NORMAL; };
struct Out { float4 pos:SV_POSITION; float3 worldPos:TEXCOORD0; float3 n:TEXCOORD1; };
cbuffer WVP:register(b0) { float4x4 world,view,projection; };
Out main(In i)
{
    Out o;
    float4 wp=mul(float4(i.p,1),world);
    o.worldPos=wp.xyz;
    o.n=normalize(mul(float4(i.n,0),world).xyz);
    o.pos=mul(mul(wp,view),projection);
    return o;
}
)HLSL";
            static const char* p=R"HLSL(
Texture2D<float4> paint:register(t0);
Texture2D<float4> wallMap:register(t1);
Texture2D<float4> floorBase:register(t2);
Texture2D<float4> floorNormal:register(t3);
Texture2D<float4> floorRoughness:register(t4);
Texture2D<float> robotShadow:register(t5);
Texture2D<float4> floorMetallic:register(t6);
SamplerComparisonState shadowSampler:register(s0);
SamplerState materialSampler:register(s1);
cbuffer Light:register(b0)
{
    float4x4 lightVP;
    float4 lightPos;
    float4 lightDirection;
    float4 shadowSettings; // enabled, texel, strength, bias
    float4 cameraPos;
    float4 flashPosRadius;
    float4 flashColorPower;
    float4 surface; // kind: 0 concrete, 1 floor, 2 metal, 3 accent; wall map available, floor repeat, wall repeat
    float4 controls; // wall relief, roughness multiplier, key intensity, stain strength
    float4 fillPosPower; // local cool fill light, intensity
    float4 polish; // floor ambient, flash reflection, atmospheric haze, flash envelope
};
static const float PI=3.14159265;
float Visibility(float3 wp)
{
    if(shadowSettings.x<0.5) return 1;
    float4 clip=mul(float4(wp,1),lightVP);
    if(clip.w<=0.0) return 1;
    float3 ndc=clip.xyz/clip.w;
    float2 uv=ndc.xy*float2(.5,-.5)+.5;
    if(any(uv<0)||any(uv>1)||ndc.z<0||ndc.z>1) return 1;
    float vis=0;
    [unroll] for(int y=-1;y<=1;++y)
    [unroll] for(int x=-1;x<=1;++x)
        vis+=robotShadow.SampleCmpLevelZero(shadowSampler,uv+float2(x,y)*shadowSettings.y,
            ndc.z-shadowSettings.w);
    return lerp(1,vis/9,shadowSettings.z);
}
float Hash(float2 p)
{
    float3 q=frac(float3(p.xyx)*0.1031);
    q+=dot(q,q.yzx+33.33);
    return frac((q.x+q.y)*q.z);
}
float Noise(float2 p)
{
    float2 cell=floor(p), u=frac(p);
    u=u*u*(3-2*u);
    return lerp(lerp(Hash(cell),Hash(cell+float2(1,0)),u.x),
        lerp(Hash(cell+float2(0,1)),Hash(cell+1),u.x),u.y);
}
float Gray(float3 c) {return dot(c,float3(.2126,.7152,.0722));}
float3 DirectLight(float3 base,float3 N,float3 V,float3 L,float rough,float metal,float3 radiance)
{
    float nl=saturate(dot(N,L)), nv=max(saturate(dot(N,V)),0.001);
    float3 halfDir=V+L;
    float3 H=halfDir*rsqrt(max(dot(halfDir,halfDir),1e-5));
    float nh=saturate(dot(N,H)), vh=saturate(dot(V,H));
    float a=rough*rough, a2=a*a;
    float d=nh*nh*(a2-1)+1;
    float D=a2/(PI*max(d*d,1e-5));
    float k=(rough+1)*(rough+1)/8;
    float G=nl/max(nl*(1-k)+k,1e-4)*nv/max(nv*(1-k)+k,1e-4);
    float3 f0=lerp(float3(.04,.04,.04),base,metal);
    float3 F=f0+(1-f0)*pow(1-vh,5);
    float3 spec=D*G*F/max(4*nv*nl,0.001);
    float3 lambert=(1-F)*(1-metal)*base/PI;
    return (lambert+spec)*radiance*nl;
}
float3 PointRadiance(float3 wp,float3 origin,float radius,float3 color,float power)
{
    float d=length(origin-wp);
    float fade=pow(saturate(1-d*d/(radius*radius)),2);
    return color*power*fade/(1+d*d);
}
float4 main(float4 pos:SV_POSITION,float3 wp:TEXCOORD0,float3 normal:TEXCOORD1):SV_TARGET
{
    float3 N=normalize(normal);
    float3 V=normalize(cameraPos.xyz-wp);
    float3 L=normalize(lightPos.xyz-wp);
    float3 base=paint.Load(int3(0,0,0)).rgb;
    float rough=.78,metal=.05;
    float ambient=.33;
    float edgeDark=1;
    float2 p;
    float3 T,B;
    // Axis-aligned geometry: world-space material coordinates stay fixed to the room.
    if(abs(N.y)>.5) {p=wp.xz; T=float3(1,0,0); B=float3(0,0,1);}
    else if(abs(N.x)>.5) {p=wp.zy; T=float3(0,0,1); B=float3(0,1,0);}
    else {p=wp.xy; T=float3(1,0,0); B=float3(0,1,0);}
    float broad=Noise(p*.72);
    float grain=Noise(p*10.5);
    float stains=saturate(.72+.28*broad+.10*grain);
    float seam=0;
    if(surface.x>.5 && surface.x<1.5)
    {
        float2 uv=p/max(surface.z,.01);
        base=floorBase.Sample(materialSampler,uv).rgb;
        float3 nm=floorNormal.Sample(materialSampler,uv).rgb*2-1;
        N=normalize(N*max(nm.z,.22)+T*nm.x*.85+B*nm.y*.85);
        float2 tile=frac(uv*2);
        float border=min(min(tile.x,1-tile.x),min(tile.y,1-tile.y));
        float aa=max(fwidth(border),.001);
        seam=1-smoothstep(.012-aa,.026+aa,border);
        float chip=Noise(p*3.0);
        base*=lerp(1,stains,controls.w);
        base*=lerp(1,.59,seam);
        rough=clamp(floorRoughness.Sample(materialSampler,uv).r*controls.y
            +(broad-.5)*.20+seam*.18,.26,.96);
        metal=saturate(floorMetallic.Sample(materialSampler,uv).r*.72);
        // Worn slabs and dust where the floor meets the rear wall.
        edgeDark=lerp(.68,1,smoothstep(0,.7,abs(wp.z-6.82)));
        ambient=polish.x;
    }
    else if(surface.x<.5)
    {
        // The existing concrete texture carries pores and panel joints. Retain
        // the dark blue-grey tint instead of restoring the old white wall.
        float2 uv=p/float2(max(surface.w,.01),max(surface.w*.667,.01));
        if(surface.y>.5)
        {
            float lum=Gray(wallMap.Sample(materialSampler,uv).rgb);
            float hx=Gray(wallMap.Sample(materialSampler,uv+float2(.003,0)).rgb)-lum;
            float hy=Gray(wallMap.Sample(materialSampler,uv+float2(0,.003)).rgb)-lum;
            N=normalize(N-T*hx*controls.x-B*hy*controls.x);
            base*=.55+lum*1.70;
        }
        else base*=lerp(.75,1.20,grain);
        // Vertical variation and moisture near the base, not uniform noise.
        float streak=Noise(float2(p.x*2.6,p.y*.28));
        float dirt=1-controls.w*.42*(1-smoothstep(.02,.90,wp.y));
        base*=dirt*lerp(.82,1.12,streak)*lerp(1,stains,controls.w);
        rough=clamp(.80+(broad-.5)*.23,.55,.95);
        ambient=.48;
    }
    else
    {
        float brushed=Noise(float2(p.x*32,p.y*1.8));
        base*=lerp(.80,1.12,brushed);
        metal=.60;
        rough=clamp(.34+(broad-.5)*.22,.24,.57);
        ambient=.34;
        if(surface.x>2.5) {metal=.05;rough=.54;}
    }
    float cone=smoothstep(lightDirection.w,lightPos.w,dot(-L,lightDirection.xyz));
    float3 key=PointRadiance(wp,lightPos.xyz,25,
        float3(.72,.87,1),controls.z)*cone;
    if(surface.x<.5) key*=2.20; // concrete walls need a legible pool of key light
    float vis=Visibility(wp);
    float3 result=base*ambient*edgeDark;
    result+=DirectLight(base,N,V,L,rough,metal,key)*vis;

    // Soft local fill from the side/rear, not a brighter global exposure.
    float3 fillL=normalize(fillPosPower.xyz-wp+float3(0,.0001,0));
    float3 fill=PointRadiance(wp,fillPosPower.xyz,13,
        float3(.43,.62,.86),fillPosPower.w);
    result+=DirectLight(base,N,V,fillL,rough,metal,fill);
    if(surface.x>.5 && surface.x<1.5)
    {
        // Broad, low-frequency reflected room light, with tile seams intact.
        // This is a material response, not a screen-space reflection.
        float pool=exp(-dot((wp.xz-float2(-2.8,1.5))/float2(5.8,7.0),
                            (wp.xz-float2(-2.8,1.5))/float2(5.8,7.0)));
        result+=base*float3(.25,.38,.56)*pool*(1-seam*.55);
    }

    // Soft environment response (not real-time reflections / IBL).
    float fresnel=pow(1-saturate(dot(N,V)),4);
    float3 reflectTint=float3(.12,.18,.24);
    result+=reflectTint*(.015+.085*fresnel)*(1-rough*.64)*lerp(.55,1,metal);
    if(flashColorPower.w>0)
    {
        float3 F=normalize(flashPosRadius.xyz-wp+float3(0,.0001,0));
        float3 power=PointRadiance(wp,flashPosRadius.xyz,flashPosRadius.w,
            flashColorPower.rgb,flashColorPower.w);
        result+=DirectLight(base,N,V,F,rough,metal,power);
        if(surface.x>.5 && surface.x<1.5)
        {
            // A broad, roughness-dependent reflected flash on the floor.
            // Keeps the glow local even at grazing camera angles.
            float2 d=(wp.xz-flashPosRadius.xz)/float2(1.65,3.3);
            float pool=exp(-dot(d,d)*1.25);
            float mask=saturate((1-rough)*.85+.12)*(1-seam*.65);
            result+=flashColorPower.rgb*polish.y*pool*mask
                *saturate(polish.w);
        }
    }
    if(surface.x>2.5) result+=base*.30; // understated indicator light
    // Subtle distance haze: the foreground retains its contrast.
    float air=smoothstep(5,21,length(cameraPos.xyz-wp))*polish.z;
    result=lerp(result,float3(.085,.125,.18),air);
    return float4(max(result,0),1);
}
)HLSL";
            if (FAILED(vs.Compile(v)) || FAILED(ps.Compile(p))) return false;
            // 既存の Geometory の箱と同じ頂点の並び順で面を作成。
            const XMFLOAT3 corners[8]={{-.5f,.5f,-.5f},{.5f,.5f,-.5f},
                {-.5f,-.5f,-.5f},{.5f,-.5f,-.5f},
                {-.5f,.5f,.5f},{.5f,.5f,.5f},{-.5f,-.5f,.5f},{.5f,-.5f,.5f}};
            const int idx[6][6]={{0,1,2,1,3,2},{1,5,3,5,7,3},
                {5,4,7,4,6,7},{4,0,6,0,2,6},{4,5,0,5,1,0},{2,3,6,3,7,6}};
            const XMFLOAT3 normals[6]={{0,0,-1},{1,0,0},{0,0,1},{-1,0,0},{0,1,0},{0,-1,0}};
            std::array<Vertex,36> vertices={};
            for(int i=0;i<6;++i) for(int j=0;j<6;++j)
                vertices[i*6+j]={corners[idx[i][j]],normals[i]};
            MeshBuffer::Description d={};
            d.pVtx=vertices.data(); d.vtxSize=sizeof(Vertex); d.vtxCount=36;
            d.topology=D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
            if (FAILED(mesh.Create(d))) return false;
            D3D11_SAMPLER_DESC smp={};
            smp.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
            smp.AddressU=smp.AddressV=smp.AddressW=D3D11_TEXTURE_ADDRESS_BORDER;
            smp.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
            smp.BorderColor[0]=smp.BorderColor[1]=smp.BorderColor[2]=smp.BorderColor[3]=1;
            smp.MaxLOD=D3D11_FLOAT32_MAX;
            smp.MaxAnisotropy=1;
            if (FAILED(GetDevice()->CreateSamplerState(&smp,comparison.GetAddressOf()))) return false;
            D3D11_SAMPLER_DESC mat={};
            mat.Filter=D3D11_FILTER_ANISOTROPIC;
            mat.AddressU=mat.AddressV=mat.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
            mat.ComparisonFunc=D3D11_COMPARISON_NEVER;
            mat.MaxAnisotropy=8; mat.MaxLOD=D3D11_FLOAT32_MAX;
            if (FAILED(GetDevice()->CreateSamplerState(&mat,materialSampler.GetAddressOf()))) return false;
            wallMapOK=LoadMap(L"Assets/Texture/kari_WallTexture.png",true,concrete);
            floorMapsOK=LoadMap(L"Assets/Texture/floor_basecolor.png",true,baseMap)
                && LoadMap(L"Assets/Texture/floor_normal.png",false,normalMap)
                && LoadMap(L"Assets/Texture/floor_roughness.png",false,roughMap)
                && LoadMap(L"Assets/Texture/floor_metallic.png",false,metalMap);
            if (!wallMapOK) OutputDebugStringA("Title: concrete map unavailable; procedural wall.\n");
            if (!floorMapsOK) OutputDebugStringA("Title: floor maps unavailable; original floor fallback.\n");
            return true;
        }
        void Draw(Texture& tex, const XMFLOAT4X4& world,Camera& camera,
            const SpotShadowMap& shadow,bool valid,const XMFLOAT3& lightPos,const XMFLOAT3& lightDir,
            Kind kind,const XMFLOAT3& flashPosition,float flash)
        {
            VSData v={world,camera.GetViewMatrix(),camera.GetProjectionMatrix()};
            PSData p={};
            p.lightVP=shadow.GetLightViewProjection();
            p.lightPos={lightPos.x,lightPos.y,lightPos.z,std::cos(XMConvertToRadians(35.0f))};
            XMFLOAT3 dir;
            XMStoreFloat3(&dir,XMVector3Normalize(XMLoadFloat3(&lightDir)));
            p.lightDirection={dir.x,dir.y,dir.z,std::cos(XMConvertToRadians(52.0f))};
            p.shadowSettings={valid?1.0f:0.0f,1.0f/(std::max)(1u,shadow.GetResolution()),ShadowStrength,0.0014f};
            auto eye=camera.GetPos();
            p.cameraPos={eye.x,eye.y,eye.z,1};
            p.flashPosRadius={flashPosition.x,flashPosition.y,flashPosition.z,4.8f};
            p.flashColorPower={0.25f,0.68f,1.0f,flash*MaterialFlashPower};
            p.surface={static_cast<float>(kind),wallMapOK?1.0f:0.0f,FloorTextureRepeat,WallTextureRepeat};
            p.controls={WallRelief,FloorRoughness,KeyLightIntensity,SurfaceStains};
            p.fillPosPower={RimLightPosition.x,RimLightPosition.y,RimLightPosition.z,FloorFillPower};
            p.polish={FloorAmbientFinal,FloorFlashReflection,AirHaze,flash};
            vs.WriteBuffer(0,&v);
            ps.WriteBuffer(0,&p);
            vs.Bind(); ps.Bind();
            auto* ctx=GetContext();
            ID3D11SamplerState* samplers[2]={comparison.Get(),materialSampler.Get()};
            ID3D11ShaderResourceView* maps[7]={tex.GetResource(),concrete.Get(),
                baseMap.Get(),normalMap.Get(),roughMap.Get(),valid?shadow.GetSRV():nullptr,metalMap.Get()};
            ctx->PSSetSamplers(0,2,samplers);
            ctx->PSSetShaderResources(0,7,maps);
            mesh.Draw();
            ID3D11ShaderResourceView* none[7]={};
            ctx->PSSetShaderResources(0,7,none);
            SetSamplerState(SAMPLER_ANISOTROPIC);
        }
    };

    // 既存の VS_ANIME と互換性のある、タイトル敵専用ピクセルシェーダー。
    // 本編の ShaderList や FBX 素材は変更しない。
    class TitleRobotLighting
    {
        PixelShader ps;
        struct alignas(16) MaterialData
        {
            XMFLOAT4 diffuse,textureFlag;
        };
        struct alignas(16) LightData
        {
            XMFLOAT4 cameraPosition,keyPosPower,keyDirection,rimPosPower;
            XMFLOAT4 flashPosPower,settings;
        };
    public:
        bool Init()
        {
            static const char* code=R"HLSL(
struct In
{
    float4 pos:SV_POSITION;
    float3 normal:NORMAL0;
    float2 uv:TEXCOORD0;
    float4 color:COLOR0;
    float4 wPos:POSITION0;
};
cbuffer Material:register(b0) {float4 diffuse,textureFlag;};
cbuffer Lights:register(b1)
{
    float4 cameraPosition,keyPosPower,keyDirection,rimPosPower;
    float4 flashPosPower,settings;
};
Texture2D tex:register(t0);
SamplerState samp:register(s0);
float3 SafeNormal(float3 v) {return v*rsqrt(max(dot(v,v),1e-6));}
float Falloff(float3 d,float radius)
{
    float distance2=dot(d,d);
    float edge=saturate(1-distance2/(radius*radius));
    return edge*edge/(1+distance2*.045);
}
float3 Gamma(float3 c)
{
    c=max(c,0);
    return lerp(c*12.92,1.055*pow(c,1.0/2.4)-.055,step(.0031308,c));
}
float4 main(In i):SV_TARGET
{
    float4 albedo=float4(1,1,1,1);
    if(textureFlag.x>.5) albedo=tex.Sample(samp,i.uv);
    float3 base=max(albedo.rgb*diffuse.rgb,0);
    float3 wp=i.wPos.xyz;
    float3 N=SafeNormal(i.normal), V=SafeNormal(cameraPosition.xyz-wp);
    float3 delta=keyPosPower.xyz-wp, L=SafeNormal(delta);
    float cone=smoothstep(.615,.819,dot(-L,keyDirection.xyz));
    float key=Falloff(delta,25)*keyPosPower.w*cone;
    float nl=saturate(dot(N,L));
    float3 result=base*float3(.30,.34,.39);
    result+=base*float3(.78,.88,1)*key*nl;
    float3 H=SafeNormal(L+V);
    result+=float3(.70,.84,1)*pow(saturate(dot(N,H)),28)*nl*key*.13;

    // Cool backlight: strongest on the edge facing the actual rear light.
    float3 backDelta=rimPosPower.xyz-wp,R=SafeNormal(backDelta);
    float back=Falloff(backDelta,18);
    float rim=pow(1-saturate(dot(N,V)),2.6);
    float toward=saturate(dot(N,R));
    float3 tint=float3(.28,.65,1);
    result+=base*tint*toward*back*.24;
    result+=tint*rim*(.12+.88*toward)*back*rimPosPower.w;

    // Only robots near the lightning receive the electric light.
    float3 fDelta=flashPosPower.xyz-wp,F=SafeNormal(fDelta);
    float f=Falloff(fDelta,5.2)*flashPosPower.w;
    float nf=saturate(dot(N,F));
    float3 fColor=float3(.22,.66,1);
    result+=base*fColor*f*nf;
    result+=fColor*f*(pow(saturate(dot(N,SafeNormal(F+V))),24)*nf*.17
        +rim*nf*.11);

    float air=smoothstep(5,21,length(cameraPosition.xyz-wp))*settings.x;
    result=lerp(result,float3(.085,.125,.18),air);
    // Title uses legacy Bloom mode (no output sRGB encoding).
    // Encode here, matching the original Lambert model shader.
    return float4(Gamma(result),albedo.a);
}
)HLSL";
            return SUCCEEDED(ps.Compile(code));
        }
        PixelShader* GetShader() {return &ps;}
        void SetMaterial(const Model::Material& mat)
        {
            MaterialData data={mat.diffuse,{mat.pTexture?1.0f:0.0f,0,0,0}};
            ps.WriteBuffer(0,&data);
            // Model::Draw の内部で先に Bind されるため、描画前に材質を登録する。
            ps.SetTexture(0,mat.pTexture);
        }
        void SetLights(Camera& camera,const XMFLOAT3& flashPos,float flash)
        {
            const auto eye=camera.GetPos();
            XMFLOAT3 dir;
            XMStoreFloat3(&dir,XMVector3Normalize(XMLoadFloat3(&KeyLightDirection)));
            LightData data={
                {eye.x,eye.y,eye.z,0},
                {KeyLightPosition.x,KeyLightPosition.y,KeyLightPosition.z,RobotKeyPower},
                {dir.x,dir.y,dir.z,0},
                {RimLightPosition.x,RimLightPosition.y,RimLightPosition.z,RobotRimPower},
                {flashPos.x,flashPos.y,flashPos.z,flash*RobotFlashPower},
                {AirHaze,0,0,0}};
            ps.WriteBuffer(1,&data);
        }
    };

    struct Label
    {
        TextMesh original, mesh;
        void Init(FontSystem& font, const char* text)
        {
            original = font.BuildTextMesh(text, 0, 0);
        }
        void Layout(float height, float maxWidth)
        {
            mesh = original;
            if (mesh.vertices.empty()) return;
            float loX = mesh.vertices[0].x, hiX = loX;
            float loY = mesh.vertices[0].y, hiY = loY;
            for (const auto& v : mesh.vertices)
            {
                loX = (std::min)(loX, v.x); hiX = (std::max)(hiX, v.x);
                loY = (std::min)(loY, v.y); hiY = (std::max)(hiY, v.y);
            }
            const float s = (std::min)(height / (std::max)(1.0f, hiY-loY),
                maxWidth / (std::max)(1.0f, hiX-loX));
            for (auto& v : mesh.vertices)
            {
                v.x = (v.x - (loX + hiX)*0.5f) * s;
                v.y = (v.y - (loY + hiY)*0.5f) * s;
            }
        }
        void Draw(FontSystem& font, float w, float x, float y,
            float r, float g, float b, float a = 1.0f)
        {
            font.DrawMesh(mesh, x-w*0.5f, y, r,g,b,a);
        }
    };
}

struct SceneTitle::Presentation
{
    TitleCamera camera;
    TitleRobotLighting robotLighting;
    Model model;
    SpotShadowMap titleShadow;
    TitleStageSurface wallReceiver;
    FloorRenderer floor;
    BloomEffect bloom;
    TitleBackgroundBlur blur;
    EffekseerManager effects;
    FontSystem font;
    Rect2DRenderer rect;
    Texture wall, dark, trim, red, logo, shadow, lightningGlow;
    std::array<Robot,5> robots = {{
        Robot({-2.45f,0.04f,-3.15f},0.13f,XM_PI+0.15f,0.20f),
        Robot({-1.85f,0.04f,-0.65f},0.12f,XM_PI-0.35f,0.72f),
        Robot({-1.0f,0.04f,1.55f},0.115f,XM_PI+0.5f,1.15f),
        Robot({2.35f,0.04f,-1.4f},0.13f,XM_PI-0.25f,0.48f),
        Robot({4.1f,2.05f,8.4f},0.105f,XM_PI,0.91f)
    }};
    std::mt19937 rng{std::random_device{}()};
    float time=0, flashTimer=FirstFlash, flashAge=10, flash=0;
    float flashPeak=1.0f;
    int lastFlashIndex=-1, selected=0;
    bool modelOK=false, floorOK=false, effectsOK=false, robotLightingOK=false;
    bool strikeOK=false, rectOK=false, fontOK=false;
    bool logoOK=false, stageOK=false, bloomOK=false, contactShadowOK=false, glowOK=false;
    UINT width=0, height=0;
    bool shadowOK=false,shadowValid=false,wallShadowOK=false;
    float shadowAge=1.0f;
    WORD oldButtons=0;
    int stickLatch=0;
    XMFLOAT3 strikePos={};
    Effekseer::Handle activeLightning=-1;
    enum TextID { Title, Start, Exit, Controls, TextCount };
    std::array<Label, TextCount> labels;

    Presentation()
    {
        // 敵モデルは初期化時に1回だけ読み込む。本編の戦闘・敵管理は使用しない。
        modelOK = model.Load("Assets/Model/teki_gun.fbx");
        if (modelOK)
        {
            auto idle = model.AddAnimation("Assets/Animation/teki_gun_idle.fbx");
            if (idle == Model::ANIME_NONE)
            {
                modelOK = false;
                OutputDebugStringA("Title: enemy idle FBX failed to load.\n");
            }
            else
            {
                model.SetVertexShader(ShaderList::GetVS(ShaderList::VS_ANIME));
                robotLightingOK=robotLighting.Init();
                model.SetPixelShader(robotLightingOK?robotLighting.GetShader():
                    ShaderList::GetPS(ShaderList::PS_LAMBERT));
                if(!robotLightingOK) OutputDebugStringA("Title: rim shader unavailable; Lambert fallback.\n");
                model.Play(idle, true);
                model.Step(0.0f);
            }
        }
        else OutputDebugStringA("Title: enemy model failed to load.\n");

        shadowOK=titleShadow.Init(TitleShadowResolution);
        if (shadowOK)
        {
            titleShadow.Configure(KeyLightPosition,KeyLightDirection,52.0f,0.1f,27.0f);
        }
        else OutputDebugStringA("Title: shadow map unavailable; using contact shadows.\n");

        wallShadowOK=wallReceiver.Init();
        if (!wallShadowOK) OutputDebugStringA("Title: material shader unavailable; using original stage.\n");
        floorOK = !(wallShadowOK && wallReceiver.HasFloor()) && floor.Init(28,32,0.0f);
        if (floorOK)
        {
            floor.SetTileSize(1.6f);
            floor.SetMaterial(FloorRoughness,0.72f);
            floor.SetReflection(0.08f,0.12f);
            floor.SetBaseLighting(FloorDirectional,FloorAmbient);
            // 光源の先頭スロットにシャドウマップを対応させる。
            SceneLightManager lights;
            lights.AddSpotLight(KeyLightPosition,KeyLightDirection,25.0f,
                KeyLightIntensity,35.0f,52.0f,{0.72f,0.87f,1.0f});
            lights.AddPointLight({-3,4,0},8,0.30f,{0.30f,0.55f,1.0f});
            floor.SetSceneLights(lights);
        }
        const unsigned char wallColor[4] = {43,52,66,255};
        const unsigned char darkColor[4] = {8,13,21,255};
        const unsigned char trimColor[4] = {35,76,112,255};
        const unsigned char redColor[4] = {95,20,19,255};
        stageOK = SUCCEEDED(wall.Create(DXGI_FORMAT_R8G8B8A8_UNORM,1,1,wallColor))
            && SUCCEEDED(dark.Create(DXGI_FORMAT_R8G8B8A8_UNORM,1,1,darkColor))
            && SUCCEEDED(trim.Create(DXGI_FORMAT_R8G8B8A8_UNORM,1,1,trimColor))
            && SUCCEEDED(red.Create(DXGI_FORMAT_R8G8B8A8_UNORM,1,1,redColor));
        // 円形アルファテクスチャで足元に柔らかい接地影を作る。
        std::array<unsigned char,64*64*4> shadowPixels = {};
        for (int y=0;y<64;++y) for (int x=0;x<64;++x)
        {
            float dx=(x+0.5f-32)/32.0f, dy=(y+0.5f-32)/32.0f;
            float a=Clamp01(1.0f-dx*dx-dy*dy);
            shadowPixels[(y*64+x)*4+3]=static_cast<unsigned char>(a*a*135);
        }
        contactShadowOK=SUCCEEDED(shadow.Create(DXGI_FORMAT_R8G8B8A8_UNORM,64,64,shadowPixels.data()));
        // 画面全体ではなく雷の周辺だけを発光させる。
        std::array<unsigned char,64*64*4> glowPixels = {};
        for (int y=0;y<64;++y) for (int x=0;x<64;++x)
        {
            float dx=(x+0.5f-32)/32.0f, dy=(y+0.5f-32)/32.0f;
            float a=Clamp01(1.0f-dx*dx-dy*dy);
            const int i=(y*64+x)*4;
            glowPixels[i]=90; glowPixels[i+1]=180; glowPixels[i+2]=255;
            glowPixels[i+3]=static_cast<unsigned char>(a*a*a*255);
        }
        glowOK=SUCCEEDED(lightningGlow.Create(DXGI_FORMAT_R8G8B8A8_UNORM,64,64,glowPixels.data()));
        effectsOK = effects.Init();
        if (effectsOK)
            strikeOK = effects.LoadExploEffect(u"Assets/Effekseer/LightningStrike.efk");
        rectOK = rect.Initialize(GetDevice());
        const char* preferred = ASSETFONT;
        std::ifstream check(preferred, std::ios::binary);
        fontOK = font.Initialize(GetDevice(),GetContext(),check.good()?preferred:ASSETFONT,96);
        if (fontOK)
        {
            const char* names[TextCount] = {u8"SPARK BERSERK",u8"ゲームスタート",u8"ゲーム終了",
                u8"L STICK:選択      A:決定       "};
            for (int i=0;i<TextCount;++i) labels[i].Init(font,names[i]);
        }
        std::ifstream logoFile("Assets/Texture/TitleLogo.png",std::ios::binary);
        if (logoFile.good()) logoOK = SUCCEEDED(logo.Create("Assets/Texture/TitleLogo.png"));
        bloom.SetThreshold(0.72f);
        bloom.SetStrength(0.55f);
        bloom.SetToneMapping(true);
        bloom.SetExposure(TitleExposure);
        XINPUT_STATE pad = {};
        if (XInputGetState(0,&pad)==ERROR_SUCCESS)
        {
            oldButtons=pad.Gamepad.wButtons;
            if (pad.Gamepad.sThumbLY > 18000) stickLatch=-1;
            if (pad.Gamepad.sThumbLY < -18000) stickLatch=1;
        }
    }

    ~Presentation()
    {
        StopEffects();
        rect.Finalize();
        ShaderList::SetLight({1,1,1,1},{-1,-1,1});
        // 残りの所有リソースは各デストラクタで解放される。
    }

    float Random(float lo,float hi)
    {
        return std::uniform_real_distribution<float>(lo,hi)(rng);
    }

    void StopEffects()
    {
        if (effectsOK && activeLightning>=0) effects.Stop(activeLightning);
        activeLightning=-1;
    }

    XMMATRIX RobotWorld(const Robot& r) const
    {
        return XMMatrixScaling(r.scale,r.scale,r.scale)
            * XMMatrixRotationY(r.yaw)
            * XMMatrixTranslation(r.pos.x,r.pos.y,r.pos.z);
    }

    void BeginFlash()
    {
        // 同じ場所で連続して雷が発生しないようにする。
        const int count=static_cast<int>(FlashLocations.size());
        int index=std::uniform_int_distribution<int>(0,count-2)(rng);
        if (lastFlashIndex<0)
            index=std::uniform_int_distribution<int>(0,count-1)(rng);
        else if (index>=lastFlashIndex) ++index;
        lastFlashIndex=index;
        strikePos=FlashLocations[index];
        strikePos.x+=Random(-0.16f,0.16f);
        strikePos.z+=Random(-0.16f,0.16f);
        flashAge=0;
        flashPeak=Random(0.75f,1.0f);
        flash=flashPeak;
        flashTimer=Random(FlashIntervalMin,FlashIntervalMax);
        // 各敵の反応に異なる短い遅延を与える。
        for (auto& r:robots)
        {
            r.lookAt=strikePos;
            const float dx=r.lookAt.x-r.pos.x, dz=r.lookAt.z-r.pos.z;
            float distance=std::sqrt(dx*dx+dz*dz);
            r.reactionTimer=Random(ReactionMin,ReactionMax)+0.025f*distance;
            r.reactionPending=true;
        }
        StopEffects();
        if (effectsOK && strikeOK)
            activeLightning=effects.PlayExploEffect(strikePos,LightningEffectScale,LightningEffectSpeed);
        g_sound.PlaySe(SeCue::Kaminari);
    }

    void UpdateRobot(Robot& r,float dt)
    {
        if (r.reactionPending)
        {
            r.reactionTimer-=dt;
            if (r.reactionTimer<=0)
            {
                r.reactionPending=false;
                r.targetYaw=WrapAngle(std::atan2(r.lookAt.x-r.pos.x,
                    r.lookAt.z-r.pos.z)+Random(-0.10f,0.10f));
                r.turnSpeed=Random(TrackTurnMin,TrackTurnMax);
                // 向きが変わり終わるまで待ち、その方向をしばらく注視する。
                r.waitTimer=Random(TrackHoldMin,TrackHoldMax);
            }
        }
        if (!r.reactionPending && std::abs(WrapAngle(r.targetYaw-r.yaw))<0.025f)
        {
            r.waitTimer-=dt;
            if (r.waitTimer<=0)
            {
                // ランダムな角度と待機時間で周囲を探す。
                // 少しだけ振り向く場合と大きく向きを変える場合がある。
                float direction=Random(0,1)<0.5f?-1.0f:1.0f;
                r.targetYaw=WrapAngle(r.yaw+direction*Random(0.35f,2.25f));
                r.turnSpeed=Random(SearchTurnMin,SearchTurnMax);
                r.waitTimer=Random(SearchWaitMin,SearchWaitMax);
            }
        }
        r.yaw=TurnTowards(r.yaw,r.targetYaw,r.turnSpeed*dt);
    }

    void UpdateAnimation(float dt, bool allowFlash)
    {
        time+=dt;
        shadowAge+=dt;
        flashAge+=dt;
        // 雷の明るさは1回のパルスで素早く減衰する。
        const float envelope=Clamp01(1.0f-flashAge/FlashLife);
        flash=flashPeak*envelope*envelope;
        if (modelOK) model.Step(dt);
        if (allowFlash)
        {
            flashTimer-=dt;
            if (flashTimer<=0) BeginFlash();
        }
        for (auto& r:robots) UpdateRobot(r,dt);
        if (effectsOK)
        {
            if (activeLightning>=0 && flashAge>LightningEffectLife) StopEffects();
            effects.Update(dt);
        }
    }

    // 1: 開始、2: 終了。メニューは循環し、スティック長押しでは連続移動しない。
    int Input()
    {
        XINPUT_STATE pad = {};
        XInputGetState(0,&pad);
        const WORD buttons=pad.Gamepad.wButtons;
        const WORD pressed=buttons & ~oldButtons;
        oldButtons=buttons;
        int move=0;
        const int y=pad.Gamepad.sThumbLY;
        if (std::abs(y)<10000) stickLatch=0;
        if (!stickLatch && (y>18000 || y<-18000))
        {
            move=y>0?-1:1; stickLatch=move;
        }
        if ((pressed & XINPUT_GAMEPAD_DPAD_UP) || IsKeyTrigger(VK_UP) || IsKeyTrigger('W')) move=-1;
        if ((pressed & XINPUT_GAMEPAD_DPAD_DOWN) || IsKeyTrigger(VK_DOWN) || IsKeyTrigger('S')) move=1;
        if (move)
        {
            selected=(selected+move+2)%2;
            g_sound.PlaySe(SeCue::Button);
            return 0;
        }
        if (!(pressed & XINPUT_GAMEPAD_A) && !IsKeyTrigger(VK_RETURN)) return 0;
        g_sound.PlaySe(SeCue::Button);
        return selected==0?1:2;
    }

    void Resize(UINT w,UINT h)
    {
        if (w==width && h==height) return;
        width=w; height=h;
        bloomOK=bloom.Resize(w,h);
        if (BackgroundBlurStrength>0.0f && !blur.Resize(w,h)) OutputDebugStringA("Title: blur unavailable; using normal composite.\n");
        float s=(std::min)(w/1920.0f,h/1080.0f);
        const float heights[TextCount]={124,44,44,18};
        for (int i=0;i<TextCount;++i)
            labels[i].Layout(heights[i]*s, (i==Title?0.77f:0.70f)*w);
    }

    void DrawShadowMap()
    {
        if (!shadowOK || !modelOK) return;
        if (shadowValid && shadowAge<ShadowRefreshSeconds) return;
        if (!titleShadow.BeginDepthPass()) return;
        ShaderList::SetView(Matrix(XMLoadFloat4x4(&titleShadow.GetLightView())));
        ShaderList::SetProjection(Matrix(XMLoadFloat4x4(&titleShadow.GetLightProjection())));
        if (model.UsesGlobalBones()) model.SetGlobalBones();
        for (unsigned int i=0;i<model.GetMeshNum();++i)
        {
            if (!model.UsesGlobalBones()) model.SetMeshBones(i);
            for (const auto& r:robots)
            {
                ShaderList::SetWorld(Matrix(RobotWorld(r)));
                model.DrawShadow(static_cast<int>(i));
            }
        }
        titleShadow.EndDepthPass();
        shadowValid=true;
        shadowAge=0;
        if (floorOK) floor.SetSpotShadowMap(&titleShadow,ShadowStrength);
    }

    void Box(Texture& tex, XMFLOAT3 center, XMFLOAT3 size,
        TitleStageSurface::Kind kind=TitleStageSurface::Concrete)
    {
        const auto world=Matrix(XMMatrixScaling(size.x,size.y,size.z) *
            XMMatrixTranslation(center.x,center.y,center.z));
        if (wallShadowOK)
        {
            wallReceiver.Draw(tex,world,camera,titleShadow,shadowValid,KeyLightPosition,KeyLightDirection,
                kind,strikePos,flash);
        }
        else
        {
            Geometory::SetTexture(tex.GetResource());
            Geometory::SetWorld(world);
            Geometory::DrawBox();
        }
    }

    void DrawStage()
    {
        if (floorOK)
        {
            ElectricLightGPU light = {};
            light.positionRadius={strikePos.x,strikePos.y,strikePos.z,4.5f};
            light.colorIntensity={0.25f,0.68f,1.0f,flash*FloorFlashPower};
            floor.SetElectricLights(&light,flash>0?1:0);
            floor.Draw(camera.GetViewMatrix(),camera.GetProjectionMatrix(),camera.GetPos());
        }
        SetCullingMode(D3D11_CULL_BACK);
        SetDepthTest(DEPTH_ENABLE); SetBlendMode(BLEND_NONE); SetSamplerState(SAMPLER_ANISOTROPIC);
        if (!stageOK) return;
        Geometory::SetView(camera.GetViewMatrix());
        Geometory::SetProjection(camera.GetProjectionMatrix());
        if (wallShadowOK && wallReceiver.HasFloor())
            Box(wall,{0,-0.10f,0},{28,0.2f,32},TitleStageSurface::Floor);
        else if (!floorOK) Box(wall,{0,-0.12f,0},{28,0.2f,32});
        // 背面の壁と開口部。窓の奥には高い通路がある。
        Box(dark,{0,3,11.2f},{18,6,0.4f});
        Box(wall,{0,1,7},{18,2,0.35f});
        Box(wall,{-3.65f,3.35f,7},{10.7f,2.7f,0.35f});
        Box(wall,{7.75f,3.35f,7},{2.5f,2.7f,0.35f});
        Box(wall,{0,5.15f,7},{18,1.0f,0.35f});
        Box(dark,{4.1f,1.9f,8.8f},{4.8f,0.25f,3.6f},TitleStageSurface::Metal);
        Box(trim,{4.1f,2.04f,7},{4.8f,0.09f,0.5f},TitleStageSurface::Metal);
        Box(trim,{4.1f,4.66f,7},{4.8f,0.09f,0.5f},TitleStageSurface::Metal);
        Box(red,{4.1f,4.0f,10.95f},{1.7f,0.05f,0.1f},TitleStageSurface::Accent);
        for (int i=0;i<4;++i)
        {
            float x=-8.0f+i*2.6f;
            Box(dark,{x,3,6.74f},{0.22f,5.9f,0.25f},TitleStageSurface::Metal);
            Box(trim,{x+0.17f,3.25f,6.56f},{0.035f,2.0f,0.07f},TitleStageSurface::Accent);
        }
        Geometory::SetTexture(nullptr);
    }

    void DrawContactShadows()
    {
        if (!contactShadowOK || !modelOK) return;
        SetCullingMode(D3D11_CULL_NONE);
        SetDepthTest(DEPTH_READONLY); SetBlendMode(BLEND_ALPHA);
        Sprite::SetVertexShader(nullptr); Sprite::SetPixelShader(nullptr);
        Sprite::SetView(camera.GetViewMatrix()); Sprite::SetProjection(camera.GetProjectionMatrix());
        Sprite::SetOffset({0,0}); Sprite::SetUVPos({0,0}); Sprite::SetUVScale({1,1});
        Sprite::SetTexture(&shadow); Sprite::SetColor({1,1,1,1});
        for (size_t i=0;i<robots.size();++i)
        {
            const auto& r=robots[i];
            const float groundY=(i==4)?2.035f:0.025f;
            Sprite::SetSize({r.scale*14.0f,r.scale*12.0f});
            Sprite::SetWorld(Matrix(XMMatrixRotationX(XM_PIDIV2) *
                XMMatrixTranslation(r.pos.x,groundY,r.pos.z)));
            Sprite::Draw();
        }
        Sprite::SetTexture(nullptr);
        SetCullingMode(D3D11_CULL_BACK);
        SetDepthTest(DEPTH_ENABLE); SetBlendMode(BLEND_NONE);
    }

    void DrawRobots()
    {
        // 敵全体でアニメーション・材質・ボーンを共有する。
        // メッシュごとにボーンを設定し、敵ごとの重複処理を減らす。
        if (model.UsesGlobalBones()) model.SetGlobalBones();
        for (unsigned int i=0;i<model.GetMeshNum();++i)
        {
            const auto* mesh=model.GetMesh(i);
            if (!mesh) continue;
            const auto* mat=model.GetMaterial(mesh->materialID);
            if (!mat) continue;
            if (!model.UsesGlobalBones()) model.SetMeshBones(i);
            if(robotLightingOK) robotLighting.SetMaterial(*mat);
            else ShaderList::SetMaterial(*mat);
            for (const auto& r:robots)
            {
                ShaderList::SetWorld(Matrix(RobotWorld(r)));
                model.Draw(static_cast<int>(i));
            }
        }
    }

    void DrawAirParticles()
    {
        if (!glowOK || DustOpacity<=0) return;
        // 少数の埃をゆっくり移動させる。既存の円形テクスチャを使用する。
        // Effekseer の追加インスタンスや毎フレームのメモリ確保は不要。
        SetDepthTest(DEPTH_READONLY);
        SetBlendMode(BLEND_ADDALPHA);
        SetCullingMode(D3D11_CULL_NONE);
        Sprite::SetVertexShader(nullptr); Sprite::SetPixelShader(nullptr);
        Sprite::SetView(camera.GetViewMatrix()); Sprite::SetProjection(camera.GetProjectionMatrix());
        Sprite::SetOffset({0,0}); Sprite::SetUVPos({0,0}); Sprite::SetUVScale({1,1});
        Sprite::SetTexture(&lightningGlow);
        const auto eye=camera.GetPos();
        for (int i=0;i<12;++i)
        {
            float seed=static_cast<float>(i);
            float x=-5.0f+10.0f*Clamp01(.5f+.5f*NoisePoint(i,281))
                +.24f*std::sin(time*.28f+seed*2.1f);
            float z=-2.0f+8.0f*Clamp01(.5f+.5f*NoisePoint(i,487))
                +.17f*std::sin(time*.22f+seed);
            float y=.4f+2.8f*Clamp01(.5f+.5f*NoisePoint(i,719))
                +.12f*std::sin(time*.41f+seed*1.9f);
            float dx=x-strikePos.x,dy=y-strikePos.y,dz=z-strikePos.z;
            float lit=flash*Clamp01(1-(dx*dx+dy*dy+dz*dz)/16.0f);
            float a=DustOpacity*(.40f+.60f*lit);
            float size=.023f+.032f*Clamp01(.5f+.5f*NoisePoint(i,971));
            const float yaw=std::atan2(x-eye.x,z-eye.z);
            Sprite::SetWorld(Matrix(XMMatrixRotationY(yaw)*XMMatrixTranslation(x,y,z)));
            Sprite::SetSize({size,size});
            Sprite::SetColor({.72f,.85f,1,a});
            Sprite::Draw();
        }
        Sprite::SetTexture(nullptr); Sprite::SetColor({1,1,1,1});
        SetDepthTest(DEPTH_ENABLE); SetBlendMode(BLEND_NONE);
        SetCullingMode(D3D11_CULL_BACK);
    }

    void DrawLightningGlow()
    {
        if (!glowOK || flash<=0.001f) return;
        // 雷の発生位置に深度テスト付きの柔らかい発光を描く。
        SetDepthTest(DEPTH_READONLY);
        SetBlendMode(BLEND_ADDALPHA);
        SetCullingMode(D3D11_CULL_NONE);
        Sprite::SetVertexShader(nullptr);
        Sprite::SetPixelShader(nullptr);
        Sprite::SetView(camera.GetViewMatrix());
        Sprite::SetProjection(camera.GetProjectionMatrix());
        Sprite::SetOffset({0,0});
        Sprite::SetUVPos({0,0});
        Sprite::SetUVScale({1,1});
        const auto eye=camera.GetPos();
        const float yaw=std::atan2(strikePos.x-eye.x,strikePos.z-eye.z);
        Sprite::SetWorld(Matrix(XMMatrixRotationY(yaw)*
            XMMatrixTranslation(strikePos.x,strikePos.y,strikePos.z)));
        Sprite::SetSize({2.25f,2.25f});
        Sprite::SetColor({0.48f,0.80f,1.0f,flash*0.58f});
        Sprite::SetTexture(&lightningGlow);
        Sprite::Draw();
        Sprite::SetTexture(nullptr);
        Sprite::SetColor({1,1,1,1});
        SetDepthTest(DEPTH_ENABLE);
        SetBlendMode(BLEND_NONE);
        SetCullingMode(D3D11_CULL_BACK);
    }

    void Rect(float x,float y,float w,float h,float r,float g,float b,float a)
    {
        if (rectOK && a>0) rect.Draw(GetContext(),x,y,w,h,r,g,b,a);
    }

    void DrawUI()
    {
        const float w=static_cast<float>(width),h=static_cast<float>(height);
        const float s=(std::min)(w/1920.0f,h/1080.0f);
        SetDepthTest(DEPTH_DISABLE); SetCullingMode(D3D11_CULL_NONE);
        SetBlendMode(BLEND_ALPHA);
        // 3D背景だけを暗くし、メニューとロゴの可読性を保つ。
        Rect(0,0,w,h,0.005f,0.011f,0.023f,WorldDarken);
        Rect(0,0,w,h,0.40f,0.65f,1.0f,flash*0.035f);
        Rect(0,0,w,h*0.36f,0.015f,0.026f,0.045f,0.20f);
        if (logoOK)
        {
            float lw=(std::min)(w*0.65f,1100.0f*s);
            float lh=lw*logo.GetHeight()/(std::max)(1u,logo.GetWidth());
            if (lh>h*0.27f) { lw*=h*0.27f/lh; lh=h*0.27f; }
            Sprite::SetVertexShader(nullptr); Sprite::SetPixelShader(nullptr);
            Sprite::SetView(Matrix(XMMatrixIdentity()));
            Sprite::SetProjection(Matrix(XMMatrixOrthographicLH(w,h,0,1)));
            Sprite::SetWorld(Matrix(XMMatrixTranslation(0,h*0.34f,0)));
            Sprite::SetOffset({0,0}); Sprite::SetUVPos({0,0}); Sprite::SetUVScale({1,1});
            Sprite::SetSize({lw,lh}); Sprite::SetColor({1,1,1,1});
            Sprite::SetTexture(&logo); Sprite::Draw(); Sprite::SetTexture(nullptr);
        }
        else
        {
            auto& l=labels[Title];
            l.Draw(font,w,w*0.5f+3*s,h*0.16f+4*s,0.02f,0.15f,0.24f);
            l.Draw(font,w,w*0.5f,h*0.16f,0.92f,0.98f,1);
        }
        Rect(w*0.39f,h*0.257f,w*0.22f,2*s,0.35f,0.83f,1,0.75f);
        const float rowW=(std::min)(w*0.32f,560.0f*s),rowH=76*s;
        const int count=2;
        for (int i=0;i<count;++i)
        {
            float x=(w-rowW)*0.5f, cy=h*(0.57f+i*0.125f), y=cy-rowH*0.5f;
            bool active=selected==i;
            Rect(x,y,rowW,rowH,0.025f,0.055f,0.085f,active?0.90f:0.60f);
            if (active)
            {
                Rect(x,y,5*s,rowH,0.20f,0.84f,1,1);
                Rect(x,y+rowH-2*s,rowW,2*s,0.20f,0.84f,1,0.85f);
            }
            int label=Start+i;
            labels[label].Draw(font,w,w*0.5f,cy,
                active?0.78f:0.70f,active?0.96f:0.78f,1.0f);
        }
        labels[Controls].Draw(font,w,w*0.5f,h*0.94f,0.73f,0.83f,0.90f);
        // この直後に Scene::RootDraw が FadeBlack を描く。
        // BLEND_NONE のままではアルファ0でも画面が黒くなる。
        Sprite::SetVertexShader(nullptr); Sprite::SetPixelShader(nullptr);
        Sprite::SetOffset({0,0}); Sprite::SetUVPos({0,0}); Sprite::SetUVScale({1,1});
        Sprite::SetColor({1,1,1,1}); Sprite::SetTexture(nullptr);
        SetDepthTest(DEPTH_DISABLE); SetBlendMode(BLEND_ALPHA);
        SetCullingMode(D3D11_CULL_NONE); SetSamplerState(SAMPLER_LINEAR);
    }

    void Draw()
    {
        auto* rtv=GetDefaultRTV();
        auto* dsv=GetDefaultDSV();
        if (!rtv || !dsv || !rtv->GetWidth() || !rtv->GetHeight()) return;
        SetRenderTargets(1,&rtv,dsv);
        Resize(rtv->GetWidth(),rtv->GetHeight());
        camera.Configure(static_cast<float>(width)/height,time);
        DrawShadowMap();
        RenderTarget* sceneOutput=blur.Source()?blur.Source():rtv;
        const bool hdr=bloomOK && bloom.BeginScene(dsv->GetView());
        if (!hdr) SetRenderTargets(1,&sceneOutput,dsv);
        const float bg[4]={0.007f,0.012f,0.021f,1.0f};
        GetContext()->ClearRenderTargetView(hdr?bloom.GetSceneRTV():sceneOutput->GetView(),bg);
        GetContext()->ClearDepthStencilView(dsv->GetView(),D3D11_CLEAR_DEPTH,1.0f,0);
        SetDepthTest(DEPTH_ENABLE); SetBlendMode(BLEND_NONE);
        SetCullingMode(D3D11_CULL_BACK); SetSamplerState(SAMPLER_ANISOTROPIC);
        DrawStage();
        DrawContactShadows();
        ShaderList::SetView(camera.GetViewMatrix());
        ShaderList::SetProjection(camera.GetProjectionMatrix());
        ShaderList::SetCameraPos(camera.GetPos());
        if (robotLightingOK) robotLighting.SetLights(camera,strikePos,flash);
        else
        {
            // 専用シェーダーのコンパイル失敗時は既存の Lambert を使う。
            const float directionX=-0.48f*(1-flash)-strikePos.x*0.3f*flash;
            const float directionZ=0.85f*(1-flash)-strikePos.z*0.3f*flash;
            ShaderList::SetLight({0.54f+flash*0.95f,0.63f+flash*1.35f,0.76f+flash*1.75f,1},
                {directionX,-0.36f-flash*0.49f,directionZ});
        }
        if (modelOK) DrawRobots();
        DrawAirParticles();
        DrawLightningGlow();
        if (effectsOK) effects.Draw(&camera);
        if (hdr) bloom.EndScene(sceneOutput->GetView());
        if (blur.Source()) blur.Composite(rtv,dsv,BackgroundBlurStrength);
        else SetRenderTargets(1,&rtv,dsv);
        DrawUI();
    }
};

SceneTitle::SceneTitle() : m_presentation(new Presentation())
{
    g_sound.PlayBgm(BgmCue::Title);
}
SceneTitle::~SceneTitle() = default;
void SceneTitle::Update()
{
    const float dt=(std::max)(0.0f,(std::min)(0.1f,GameTime::UnScaleDeltaTime()));
    m_presentation->UpdateAnimation(dt,!m_committed && NextScene()==-1);
    if (m_committed || NextScene()!=-1) return;
    const int action=m_presentation->Input();
    if (action==1) { m_committed=true; SetNext(1); }
    else if (action==2) { m_committed=true; RequestGameExit(); }
}
void SceneTitle::Draw()
{
    m_presentation->Draw();
}
