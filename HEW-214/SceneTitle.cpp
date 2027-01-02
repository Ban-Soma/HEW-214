#include "SceneTitle.h"
#include "Input.h"
#include "DirectX.h"
#include "Defines.h"
#include "GameTime.h"
#include "SoundManager.h"
#include "Model.h"
#include "Shader.h"
#include "MeshBuffer.h"
#include "BloomEffect.h"
#include "Sprite.h"
#include "Rect2DRenderer.h"
#include "Font/FontSystem.h"
#include <Windows.h>
#include <Xinput.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <cstdint>
#include <utility>
#include <memory>
#include <random>
#include <string>
#include <vector>

#pragma comment(lib,"Xinput.lib")
#pragma comment(lib,"d3dcompiler.lib")
#pragma comment(lib,"gdi32.lib")

using namespace DirectX;
namespace
{
    // タイトル専用の調整値。時間は秒、角度は度数法で指定する。
    constexpr float CameraDistance=8.0f;
    constexpr float CameraFov=34.0f;
    constexpr float CameraHeight=11.70f;
    constexpr float EyeYawDegrees=32.0f;
    constexpr float EyePitchDegrees=9.0f;
    constexpr float EyeBrightness=4.8f;
    // スモークガラス：正面の不透明度、反射強度、球の半径（モデル単位）。
    constexpr float GlassOpacity=0.095f;
    constexpr float GlassReflection=1.15f;
    constexpr float GlassRadius=1.69f;
    constexpr float SmokeDensity=1.40f;
    constexpr float SmokeSpeed=0.075f;
    constexpr float FlashIntervalMin=4.0f;
    constexpr float FlashIntervalMax=7.0f;
    constexpr float FlashDuration=0.34f;
    constexpr float LightningIntensity=1.0f;
    constexpr float ConfirmSeconds=0.70f;
    // メニュー用の雷は背景と独立して制御する。
    constexpr float MenuMoveFlashTime=0.32f;
    constexpr float MenuConfirmFlashTime=0.55f;
    constexpr float MenuBoltLength=120.0f;
    // タイトル開始時の1回限りの雷と文字の出現時間。
    constexpr float LogoDelay=0.18f;        // フェードイン終了後の待ち
    constexpr float LogoStrikeTime=0.62f;   // 雷が左から右へ走る時間
    constexpr float LogoRevealDelay=0.14f;  // 雷より文字を遅らせる時間
    constexpr float LogoAfterglow=0.28f;    // 雷の残光が消える時間
    constexpr float TitleExposure=1.05f;
    constexpr float BloomStrength=0.50f;
    constexpr int SegmentCount=12;

    float Clamp01(float x) { return (std::max)(0.0f,(std::min)(1.0f,x)); }
    float Smooth(float x) {x=Clamp01(x);return x*x*(3.0f-2.0f*x);}
    XMFLOAT4X4 Matrix(FXMMATRIX m)
    {
        XMFLOAT4X4 result;
        XMStoreFloat4x4(&result,XMMatrixTranspose(m));
        return result;
    }
    void RequestGameExit()
    {
        auto* chain=GetSwapChain();
        DXGI_SWAP_CHAIN_DESC desc={};
        if(chain&&SUCCEEDED(chain->GetDesc(&desc))&&desc.OutputWindow)
            PostMessage(desc.OutputWindow,WM_CLOSE,0,0);
    }

    // カメラを動かさず、限られた動きだけで落ち着いた画面を作る。
    struct Shot
    {
        XMFLOAT4X4 view,projection;
        XMFLOAT3 eye;
        void Configure(float aspect,float unit)
        {
            eye={0,CameraHeight*unit,CameraDistance*unit};
            view=Matrix(XMMatrixLookAtLH(XMLoadFloat3(&eye),
                XMVectorSet(0,CameraHeight*unit,0,1),XMVectorSet(0,1,0,0)));
            float half=XMConvertToRadians(CameraFov*0.5f);
            float fov=2*std::atan(std::tan(half)*(std::max)(1.0f,(16.0f/9.0f)/aspect));
            projection=Matrix(XMMatrixPerspectiveFovLH(fov,aspect,0.1f*unit,50.0f*unit));
        }
    };

    // FBXのバインド形状をタイトル専用に描く。本編のPlayerやアニメーションを変更しない。
    // hero.fbx (旧提供版) の黒い球体 blinn5 と赤いレンズ blinn6 を形状から識別する。
    class TitleHero
    {
        struct Vertex {XMFLOAT3 pos,normal;XMFLOAT2 uv;};
        struct Part
        {
            std::unique_ptr<MeshBuffer> mesh;
            std::unique_ptr<Texture> texture;
            Texture* fallback=nullptr;
            XMFLOAT4 color={0.20f,0.20f,0.20f,1};
            bool rotate=false;
            float kind=0; // 0: 外装、1: 黒い球体、2: レンズ、3: ガラス
        };
        struct Bounds
        {
            XMFLOAT3 lo={1e10f,1e10f,1e10f},hi={-1e10f,-1e10f,-1e10f};
            void Add(const XMFLOAT3& p)
            {
                lo.x=(std::min)(lo.x,p.x);lo.y=(std::min)(lo.y,p.y);lo.z=(std::min)(lo.z,p.z);
                hi.x=(std::max)(hi.x,p.x);hi.y=(std::max)(hi.y,p.y);hi.z=(std::max)(hi.z,p.z);
            }
        };
        Model source;
        VertexShader vs;
        PixelShader ps;
        std::vector<Part> parts;
        float unit=1;
        XMFLOAT3 pivot={0,11.6747f,-0.1618f};
        bool ready=false;
        bool hasOuterShell=false;

        static Bounds GetBounds(const Model::Mesh& mesh)
        {
            Bounds b;for(const auto& v:mesh.vertices)b.Add(v.pos);return b;
        }
        void AddPart(const Model::Mesh& original,const Bounds& b)
        {
            if(original.vertices.empty()||original.indices.empty()||b.hi.y<8.0f*unit)return;
            const float minY=b.lo.y/unit,maxY=b.hi.y/unit;
            const float spanX=(b.hi.x-b.lo.x)/unit,spanZ=(b.hi.z-b.lo.z)/unit;
            Part part;
            bool replaceHeadShell=false;
            const char* material="blinn2";
            // 元FBXの材質番号に依存しない。AIによるメッシュ結合後も範囲で判定。
            if(minY>11.2f && maxY<12.2f && spanX<0.9f && spanZ<0.35f && b.lo.z>1.1f*unit)
            {
                material="blinn6";part.rotate=true;part.kind=2;part.color={1,0.01f,0.02f,1};
            }
            else if(minY>9.8f && maxY>12.9f && spanX>2.6f && spanX<3.16f)
            {
                material="blinn5";part.rotate=true;part.kind=1;part.color={0.007f,0.007f,0.009f,1};
                pivot={(b.lo.x+b.hi.x)*0.5f,(b.lo.y+b.hi.y)*0.5f,(b.lo.z+b.hi.z)*0.5f};
            }
            else if(maxY>12.9f)
            {
                material="blinn1";part.color={0.50f,0.50f,0.50f,1};
                // 同じ材質の胸部分は残し、頭の外装だけ透明球に置換する。
                replaceHeadShell=true;hasOuterShell=true;
            }
            else if(minY>9.9f && maxY<11.8f && spanZ>4.0f)
            {
                material="lambert2";part.color={0.005f,0.70f,0.55f,1};
            }
            else if(maxY<9.6f && minY>8.0f && spanX<1.6f)
            {
                material=(spanX<0.65f)?"blinn4":"blinn3";
                part.color={0.28f,0.28f,0.30f,1};
            }
            else if(maxY<10.0f && minY<3.0f)
            {
                material="lambert3";part.color={0.018f,0.018f,0.020f,1};
            }
            else part.color={0.004f,0.025f,0.075f,1};

            // 既存の素材をタイトル側で使う。元データの材質は書き換えない。
            const std::string path=std::string("Assets/Model/texture_player/hero_robot3_blink_inplace (1)_")
                +material+"_BaseColor.png";
            part.texture.reset(new Texture());
            if(FAILED(part.texture->Create(path.c_str(),true)))part.texture.reset();
            if(const auto* mat=source.GetMaterial(original.materialID)) part.fallback=mat->pTexture;

            std::vector<Vertex> vertices;
            vertices.reserve(original.vertices.size());
            for(const auto& v:original.vertices)vertices.push_back({v.pos,v.normal,v.uv});
            // 画面外の下半身は描かない。頭・肩・マフラーなどは既存形状を使用。
            std::vector<unsigned long> indices;
            indices.reserve(original.indices.size());
            for(size_t i=0;i+2<original.indices.size();i+=3)
            {
                auto a=original.indices[i],b0=original.indices[i+1],c=original.indices[i+2];
                if(a>=vertices.size()||b0>=vertices.size()||c>=vertices.size())continue;
                float highest=(std::max)(vertices[a].pos.y,(std::max)(vertices[b0].pos.y,vertices[c].pos.y));
                if(highest<8.5f*unit)continue;
                if(replaceHeadShell&&highest>9.8f*unit)continue;
                indices.push_back(a);indices.push_back(b0);indices.push_back(c);
            }
            if(indices.empty())return;
            part.mesh.reset(new MeshBuffer());
            MeshBuffer::Description desc={vertices.data(),sizeof(Vertex),static_cast<UINT>(vertices.size()),
                false,indices.data(),sizeof(unsigned long),static_cast<UINT>(indices.size()),D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST};
            if(SUCCEEDED(part.mesh->Create(desc)))parts.push_back(std::move(part));
        }
        // 監視カメラの滑らかな保護ガラス。
        // 元の灰色外装と重ねず、下の内部ユニットが見える球体を別メッシュとして生成。
        bool AddGlass()
        {
            constexpr int stacks=40,slices=64;
            const float radius=GlassRadius*unit;
            std::vector<Vertex> vertices;
            std::vector<unsigned long> indices;
            vertices.reserve((stacks+1)*(slices+1));
            indices.reserve(stacks*slices*6);
            for(int i=0;i<=stacks;++i)
            {
                const float t=float(i)/stacks;
                const float phi=XM_PI*t;
                const float sinPhi=std::sin(phi);
                for(int j=0;j<=slices;++j)
                {
                    const float u=float(j)/slices;
                    const float theta=XM_2PI*u;
                    XMFLOAT3 n={sinPhi*std::cos(theta),std::cos(phi),sinPhi*std::sin(theta)};
                    vertices.push_back({{pivot.x+radius*n.x,pivot.y+radius*n.y,
                        pivot.z+radius*n.z},n,{u,t}});
                }
            }
            for(int i=0;i<stacks;++i)
                for(int j=0;j<slices;++j)
                {
                    unsigned long a=static_cast<unsigned long>(i*(slices+1)+j);
                    unsigned long b=a+slices+1;
                    if(i>0){indices.push_back(a);indices.push_back(b);indices.push_back(a+1);}
                    if(i<stacks-1){indices.push_back(a+1);indices.push_back(b);indices.push_back(b+1);}
                }
            Part glass;
            glass.kind=3;
            glass.color={GlassOpacity,GlassReflection,0,1};
            glass.mesh.reset(new MeshBuffer());
            MeshBuffer::Description desc={vertices.data(),sizeof(Vertex),static_cast<UINT>(vertices.size()),
                false,indices.data(),sizeof(unsigned long),static_cast<UINT>(indices.size()),D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST};
            if(FAILED(glass.mesh->Create(desc)))return false;
            parts.push_back(std::move(glass));
            return true;
        }
    public:
        float Unit() const{return unit;}
        bool Init()
        {
            if(!source.Load("Assets/Model/hero.fbx"))return false;
            const char* vcode=R"HLSL(
cbuffer Transforms:register(b0) {float4x4 world,view,projection;};
struct VIn {float3 p:POSITION;float3 n:NORMAL;float2 uv:TEXCOORD0;};
struct VOut {float4 p:SV_POSITION;float3 wp:TEXCOORD1;float3 n:NORMAL;float2 uv:TEXCOORD0;float3 local:TEXCOORD2;};
VOut main(VIn i)
{
    VOut o;float4 w=mul(float4(i.p,1),world);o.wp=w.xyz;
    o.p=mul(mul(w,view),projection);o.n=mul(i.n,(float3x3)world);o.uv=i.uv;o.local=i.p;return o;
}
)HLSL";
            const char* pcode=R"HLSL(
cbuffer Material:register(b0) {float4 baseColor;float4 param;};
cbuffer Lighting:register(b1) {float4 eyeUnit;float4 flash;};
Texture2D image:register(t0);SamplerState samp:register(s0);
struct VOut {float4 p:SV_POSITION;float3 wp:TEXCOORD1;float3 n:NORMAL;float2 uv:TEXCOORD0;float3 local:TEXCOORD2;};
float3 safeN(float3 n){return n*rsqrt(max(dot(n,n),1e-6));}
float3 gammaColor(float3 c){return pow(max(c,0),1.0/2.2);}
float4 main(VOut i):SV_TARGET
{
    float kind=param.y;
    float3 n=safeN(i.n),v=safeN(eyeUnit.xyz-i.wp);
    // ガラスは光を拡散させず、Fresnel反射と透過を別々に扱う。
    // 背面を描かないことで、半透明球が二重に暗くならない。
    if(kind>2.5)
    {
        float nv=dot(n,v);
        clip(nv-0.0001);
        float f=0.04+0.96*pow(1-saturate(nv),5);
        float3 r=reflect(-v,n);
        // 仮想の細長い照明と柔らかな環境光を反射させる。
        float stripX=(r.x+.48)/.105;
        float strip=exp(-stripX*stripX)
            *exp(-pow(abs((r.y-.43)/.47),4))*smoothstep(.08,.32,r.z);
        float soft=pow(saturate(dot(r,normalize(float3(.60,.58,.55)))),22);
        float rim=pow(1-saturate(nv),2.7);
        float3 fdir=safeN(float3(flash.x,flash.y,-.22));
        float bolt=flash.z*pow(saturate(dot(r,fdir)),30);
        float reflection=baseColor.y;
        float3 c=float3(.035,.075,.105)+reflection*(
            strip*float3(.92,1.16,1.36)+soft*float3(.24,.36,.48)
            +rim*float3(.12,.30,.43)+bolt*float3(.35,1.05,1.9));
        // 透過主体の中央、反射主体の縁。明るい反射のみ不透明度を増やす。
        float a=saturate(baseColor.x+f*.55+strip*.57*reflection
            +soft*.18+bolt*.42);
        return float4(c,a);
    }
    float3 b=param.x>.5?image.Sample(samp,i.uv).rgb:baseColor.rgb;
    // 内部の黒い球体とその他の外装は不透明。
    float3 key=safeN(float3(-.58,.8,.52)),rim=safeN(float3(.5,.16,-.84));
    float3 fill=safeN(float3(.8,-.16,.35));
    float ndk=saturate(dot(n,key)),ndr=saturate(dot(n,rim));
    float facing=saturate(dot(n,v)),edge=pow(1-facing,2.4);
    float3 color=b*(.018+ndk*.26);
    color+=b*float3(.10,.38,.56)*saturate(dot(n,fill))*.13;
    color+=float3(.18,.37,.55)*ndr*(.15+edge*.68);
    float sp=pow(saturate(dot(n,safeN(key+v))),kind>.5?76:35);
    color+=float3(.48,.69,.91)*sp*(kind>.5?.85:.16);
    color+=float3(.05,.12,.17)*edge*.17;
    float3 fdir=safeN(float3(flash.x,flash.y,-.22));
    float nf=saturate(dot(n,fdir));
    color+=flash.z*float3(.18,.58,1.0)*(b*nf*1.9+nf*edge*.55
        +pow(saturate(dot(n,safeN(fdir+v))),35)*.65);
    color=gammaColor(color);
    if(kind>1.5)
    {
        // レンズの発光中心と外周の暗さを分け、ベタ塗りの赤に見せない。
        float2 lens=(i.local.xy/eyeUnit.w-float2(0,11.675))/float2(.297,.263);
        float radius=length(lens);
        float inner=1-smoothstep(.26,.78,radius);
        float outer=1-smoothstep(.76,1.04,radius);
        float hot=exp(-dot(lens,lens)*19);
        float glint=exp(-dot(lens-float2(-.29,.36),lens-float2(-.29,.36))*55);
        color=float3(param.z,.13,.20)*(0.16+.84*outer)*(0.52+.48*facing);
        color+=float3(.46,.18,.09)*inner+float3(1.2,.72,.38)*hot;
        color+=float3(.80,.61,.60)*glint;
    }
    return float4(color,1);
}
)HLSL";
            if(FAILED(vs.Compile(vcode))||FAILED(ps.Compile(pcode)))return false;
            Bounds total;
            for(UINT i=0;i<source.GetMeshNum();++i)
            {
                const auto* mesh=source.GetMesh(i);
                if(mesh)for(const auto& v:mesh->vertices)total.Add(v.pos);
            }
            float span=total.hi.y-total.lo.y;
            if(!std::isfinite(span)||span<=0.001f)return false;
            unit=span/13.402f;
            pivot={0,11.6747f*unit,-0.1618f*unit};
            for(UINT i=0;i<source.GetMeshNum();++i)
            {
                const auto* mesh=source.GetMesh(i);
                if(mesh)AddPart(*mesh,GetBounds(*mesh));
            }
            if(hasOuterShell&&!AddGlass())OutputDebugStringA("Title: glass shell creation failed.\n");
            int lenses=0,domes=0;
            for(const auto& p:parts){if(p.kind==2)++lenses;if(p.kind==1)++domes;}
            if(lenses==0||domes==0)OutputDebugStringA("Title: hero eye/dome classification unavailable; check hero.fbx.\n");
            ready=!parts.empty();
            return ready;
        }
        void Draw(const Shot& shot,float yaw,float pitch,float flash,float side)
        {
            if(!ready)return;
            struct Matrices{XMFLOAT4X4 world,view,projection;};
            XMFLOAT4 lights[2]={{shot.eye.x,shot.eye.y,shot.eye.z,unit},{side,.35f,flash,0}};
            ps.WriteBuffer(1,lights);
            const auto scan=XMMatrixTranslation(-pivot.x,-pivot.y,-pivot.z)
                *XMMatrixRotationX(pitch)*XMMatrixRotationY(yaw)
                *XMMatrixTranslation(pivot.x,pivot.y,pivot.z);
            // 先に不透明物、その後に手前側のガラス。奥のレンズを隠さない。
            for(int pass=0;pass<2;++pass)
            {
                SetDepthTest(pass==0?DEPTH_ENABLE:DEPTH_READONLY);
                SetBlendMode(pass==0?BLEND_NONE:BLEND_ALPHA);
                for(auto& part:parts)
                {
                    if((part.kind==3)!=(pass==1))continue;
                    Matrices m={Matrix(part.rotate?scan:XMMatrixIdentity()),shot.view,shot.projection};
                    vs.WriteBuffer(0,&m);
                    Texture* texture=part.texture?part.texture.get():part.fallback;
                    XMFLOAT4 material[2]={part.color,{texture?1.0f:0.0f,part.kind,EyeBrightness,0}};
                    ps.WriteBuffer(0,material);ps.SetTexture(0,texture);
                    vs.Bind();ps.Bind();part.mesh->Draw();
                }
            }
            ps.SetTexture(0,nullptr);
            SetDepthTest(DEPTH_ENABLE);SetBlendMode(BLEND_NONE);
        }
    };

    // 画面奥と手前の煙を別々に描く。ノイズから生成し、外部煙画像や板の境界は不要。
    // 雷は背景パスだけに描くので、主人公の輪郭を遮らない。
    class Atmosphere
    {
        using MicrosoftBlob=Microsoft::WRL::ComPtr<ID3DBlob>;
        Microsoft::WRL::ComPtr<ID3D11VertexShader> vs;
        Microsoft::WRL::ComPtr<ID3D11PixelShader> ps;
        Microsoft::WRL::ComPtr<ID3D11Buffer> cb;
        Texture noiseTexture;
        bool ready=false;
        struct alignas(16) Params
        {
            XMFLOAT4 timing; // 時刻、密度、画面比、前景フラグ
            XMFLOAT4 light; // 雷の強さ、位置、速度
            XMFLOAT4 segments[SegmentCount];
        };
    public:
        bool Init()
        {
            auto* dev=GetDevice();if(!dev)return false;
            const char* v=R"HLSL(
struct VOut {float4 p:SV_POSITION;float2 uv:TEXCOORD0;};
VOut main(uint id:SV_VertexID)
{
    VOut o;o.uv=float2((id<<1)&2,id&2);o.p=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;
}
)HLSL";
            const char* p=R"HLSL(
cbuffer Atmosphere:register(b0)
{
    float4 timing,light;float4 segments[12];
};
struct VOut {float4 p:SV_POSITION;float2 uv:TEXCOORD0;};
Texture2D noiseImage:register(t0);
SamplerState noiseSampler:register(s0);
float noise(float2 p)
{
    float2 i=floor(p),f=frac(p);f=f*f*(3-2*f);
    return noiseImage.SampleLevel(noiseSampler,(i+f+.5)/128.0,0).r;
}
float fbm(float2 p)
{
    float v=0,a=.53;
    [unroll] for(int k=0;k<4;++k)
    {
        v+=a*noise(p);p=mul(p,float2x2(1.62,-1.15,1.15,1.62))+7.43;a*=.49;
    }
    return v;
}
float distSeg(float2 p,float2 a,float2 b)
{
    float2 d=b-a;return length(p-a-d*saturate(dot(p-a,d)/max(dot(d,d),1e-7)));
}
float4 main(VOut i):SV_TARGET
{
    float2 uv=i.uv;
    float2 p=(uv-.5)*float2(timing.z,1);
    float t=timing.x*light.w;
    float front=timing.w;
    float2 flow=float2(t*.74,-t*.34);
    float2 q=p*(front>.5?3.6:2.2)+flow+front*13;
    float warp=fbm(q*.62+float2(12,8));
    float n=fbm(q+float2(warp*1.8,warp*1.1));
    float detail=fbm(q*2.7-float2(t*.9,t*.25));
    float cloud=smoothstep(.30,.78,n*.82+detail*.18);
    float edge=length(p*float2(1,1.25));
    float nearFlash=light.x*exp(-dot((p-light.yz),(p-light.yz))*3.8);
    if(front>.5)
    {
        // 顔の中心は透けさせ、手前・左右・下から濃い煙を流す。
        float mask=smoothstep(.19,.60,edge)*.75+smoothstep(.50,.96,uv.y)*.40;
        float alpha=saturate(cloud*mask*timing.y*.58);
        float3 mist=float3(.085,.105,.132)*(.55+cloud*.75);
        mist+=float3(.10,.26,.42)*nearFlash*.8;
        return float4(mist,alpha);
    }
    float density=saturate(cloud*timing.y*.72);
    float3 color=float3(.004,.007,.011)+density*float3(.16,.19,.235);
    color*=1-smoothstep(.52,1.18,edge)*.52;
    color+=float3(.11,.31,.53)*nearFlash*(.21+.79*density);
    [branch] if(light.x>.002)
    {
        float d=100;
        [unroll] for(int k=0;k<12;++k)d=min(d,distSeg(p,segments[k].xy,segments[k].zw));
        float core=exp(-d*d/0.000005);
        float halo=exp(-d*d/0.00043);
        color+=light.x*(core*float3(1.50,3.05,4.2)+halo*float3(.06,.23,.65));
    }
    return float4(color,1);
}
)HLSL";
            MicrosoftBlob blob,errors;
            auto compile=[&](const char* src,const char* target,MicrosoftBlob& out)
            {
                errors.Reset();
                HRESULT hr=D3DCompile(src,std::strlen(src),nullptr,nullptr,nullptr,"main",target,
                    D3DCOMPILE_OPTIMIZATION_LEVEL3,0,out.ReleaseAndGetAddressOf(),errors.GetAddressOf());
                if(errors)OutputDebugStringA(static_cast<const char*>(errors->GetBufferPointer()));
                return SUCCEEDED(hr);
            };
            if(!compile(v,"vs_5_0",blob)||FAILED(dev->CreateVertexShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,vs.GetAddressOf())))return false;
            if(!compile(p,"ps_5_0",blob)||FAILED(dev->CreatePixelShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,ps.GetAddressOf())))return false;
            D3D11_BUFFER_DESC d={};d.ByteWidth=sizeof(Params);d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
            if(FAILED(dev->CreateBuffer(&d,nullptr,cb.GetAddressOf())))return false;
            // 乱数テクスチャは初期化時に一度だけ生成。GPUの補間を使って煙の計算を軽くする。
            std::mt19937 noiseRng(15261u);
            std::array<unsigned char,128*128*4> data={};
            for(size_t i=0;i<data.size();i+=4)
            {
                auto n=static_cast<unsigned char>(noiseRng()&255u);
                data[i]=data[i+1]=data[i+2]=n;data[i+3]=255;
            }
            ready=SUCCEEDED(noiseTexture.Create(DXGI_FORMAT_R8G8B8A8_UNORM,128,128,data.data()));
            return ready;
        }
        void Draw(float time,float aspect,bool foreground,float flash,XMFLOAT2 strike,
            const std::array<XMFLOAT4,SegmentCount>& lines)
        {
            if(!ready)return;
            Params p={};p.timing={time,SmokeDensity,aspect,foreground?1.0f:0.0f};
            p.light={flash,strike.x,strike.y,SmokeSpeed};
            for(int i=0;i<SegmentCount;++i)p.segments[i]=lines[i];
            auto* context=GetContext();
            context->UpdateSubresource(cb.Get(),0,nullptr,&p,0,0);
            ID3D11Buffer* buffer=cb.Get();
            SetDepthTest(DEPTH_DISABLE);SetBlendMode(foreground?BLEND_ALPHA:BLEND_NONE);SetCullingMode(D3D11_CULL_NONE);
            context->IASetInputLayout(nullptr);context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            context->VSSetShader(vs.Get(),nullptr,0);context->PSSetShader(ps.Get(),nullptr,0);
            context->PSSetConstantBuffers(0,1,&buffer);
            SetSamplerState(SAMPLER_LINEAR);
            ID3D11ShaderResourceView* srv=noiseTexture.GetResource();
            context->PSSetShaderResources(0,1,&srv);
            context->Draw(3,0);
            srv=nullptr;context->PSSetShaderResources(0,1,&srv);
        }
    };

    // Windows標準のフォント描画を使い、2倍解像度で文字を一度だけ生成する。
    // 自作フォントの字形・文字幅・ベースラインの問題から独立したタイトル専用処理。
    struct NativeLabel
    {
        std::unique_ptr<Texture> texture;
        float width=0,height=0;
        bool Init(const wchar_t* text,const wchar_t* face,int em,int weight,int spacing)
        {
            HDC dc=CreateCompatibleDC(nullptr);
            if(!dc)return false;
            HFONT hf=CreateFontW(-em*2,0,0,0,weight,FALSE,FALSE,FALSE,
                DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
                ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_DONTCARE,face);
            if(!hf){DeleteDC(dc);return false;}
            HGDIOBJ oldFont=SelectObject(dc,hf);
            const int count=static_cast<int>(std::wcslen(text));
            SetTextCharacterExtra(dc,spacing*2);
            SIZE extent={};TEXTMETRICW tm={};
            bool ok=GetTextExtentPoint32W(dc,text,count,&extent)&&GetTextMetricsW(dc,&tm);
            const int pad=8;
            int tw=ok?extent.cx+pad*2:0,th=ok?tm.tmHeight+pad*2:0;
            HBITMAP bmp=nullptr;HGDIOBJ oldBmp=nullptr;void* pixels=nullptr;
            if(tw>0&&th>0&&tw<=4096&&th<=512)
            {
                BITMAPINFO info={};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
                info.bmiHeader.biWidth=tw;info.bmiHeader.biHeight=-th;
                info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
                info.bmiHeader.biCompression=BI_RGB;
                bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
                if(bmp&&pixels)
                {
                    oldBmp=SelectObject(dc,bmp);
                    std::memset(pixels,0,static_cast<size_t>(tw)*th*4);
                    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
                    SetTextAlign(dc,TA_LEFT|TA_TOP|TA_NOUPDATECP);
                    ok=TextOutW(dc,pad,pad,text,count)!=FALSE;
                    GdiFlush();
                    if(ok)
                    {
                        // DIBはBGRA。白い文字の明るさをアルファへ変換する。
                        // 2倍でラスタライズ済みなので縮小時に輪郭を平滑化できる。
                        auto* src=static_cast<unsigned char*>(pixels);
                        std::vector<unsigned char> rgba(static_cast<size_t>(tw)*th*4);
                        for(size_t i=0;i<rgba.size();i+=4)
                        {
                            rgba[i]=rgba[i+1]=rgba[i+2]=255;
                            rgba[i+3]=static_cast<unsigned char>((int(src[i])+src[i+1]+src[i+2])/3);
                        }
                        texture.reset(new Texture());
                        if(FAILED(texture->Create(DXGI_FORMAT_R8G8B8A8_UNORM,tw,th,rgba.data())))texture.reset();
                        width=tw*.5f;height=th*.5f;
                    }
                }
            }
            if(oldBmp&&oldBmp!=HGDI_ERROR)SelectObject(dc,oldBmp);
            if(bmp)DeleteObject(bmp);
            if(oldFont&&oldFont!=HGDI_ERROR)SelectObject(dc,oldFont);
            DeleteObject(hf);DeleteDC(dc);
            return texture!=nullptr;
        }
    };

    // 文字とメニュー横の小さな雷を同じ2D描画基盤で扱う。
    // 雷は固定個数の線分から生成。Effekseerのインスタンスを増やさない。
    class TitleOverlay
    {
        using Blob=Microsoft::WRL::ComPtr<ID3DBlob>;
        Microsoft::WRL::ComPtr<ID3D11VertexShader> vs;
        Microsoft::WRL::ComPtr<ID3D11PixelShader> ps;
        Microsoft::WRL::ComPtr<ID3D11Buffer> cb;
        bool ready=false;
        struct alignas(16) Params
        {
            XMFLOAT4 rect;       // 左上、幅、高さ
            XMFLOAT4 viewport;   // 画面幅・高さ、描画モード、解像度倍率
            XMFLOAT4 tint;       // 文字色または雷の色・強さ
            XMFLOAT4 anim;       // 雷の先端、雷の末尾、文字の出現率、雷の移動フラグ
            XMFLOAT4 lines[10];  // 正規化された雷の線分
        };
        void Draw(Params p,ID3D11ShaderResourceView* srv,bool additive)
        {
            if(!ready||p.rect.z<=0||p.rect.w<=0)return;
            auto* c=GetContext();
            c->UpdateSubresource(cb.Get(),0,nullptr,&p,0,0);
            auto* b=cb.Get();
            SetDepthTest(DEPTH_DISABLE);SetCullingMode(D3D11_CULL_NONE);
            SetBlendMode(additive?BLEND_ADD:BLEND_ALPHA);SetSamplerState(SAMPLER_LINEAR);
            c->IASetInputLayout(nullptr);c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(ps.Get(),nullptr,0);
            c->VSSetConstantBuffers(0,1,&b);c->PSSetConstantBuffers(0,1,&b);
            c->PSSetShaderResources(0,1,&srv);c->Draw(4,0);
            srv=nullptr;c->PSSetShaderResources(0,1,&srv);
            SetBlendMode(BLEND_ALPHA);
        }
    public:
        bool Init()
        {
            const char* v=R"HLSL(
cbuffer UI:register(b0){float4 bounds,viewport,tint,anim;float4 lines[10];};
struct Out{float4 p:SV_POSITION;float2 uv:TEXCOORD0;};
Out main(uint id:SV_VertexID)
{
    Out o;o.uv=float2(id&1,id>>1);
    float2 p=bounds.xy+o.uv*bounds.zw;
    o.p=float4(p/viewport.xy*float2(2,-2)+float2(-1,1),0,1);
    return o;
}
)HLSL";
            const char* p=R"HLSL(
cbuffer UI:register(b0){float4 bounds,viewport,tint,anim;float4 lines[10];};
Texture2D image:register(t0);SamplerState samp:register(s0);
struct Out{float4 p:SV_POSITION;float2 uv:TEXCOORD0;};
float sd(float2 p,float2 a,float2 b)
{
    float2 ba=b-a;return length(p-a-ba*saturate(dot(p-a,ba)/max(dot(ba,ba),.0001)));
}
float4 main(Out i):SV_TARGET
{
    if(viewport.z<.5)
    {
        float a=image.SampleLevel(samp,i.uv,0).a;
        // 先端より左を表示する。完了時は元の文字を100%表示する。
        float reveal=anim.z>=.999?1.0:1-smoothstep(anim.z-.022,anim.z+.010,i.uv.x);
        float edge=(anim.z<.999)?exp(-abs(i.uv.x-anim.z)*65)*reveal:0;
        return float4(lerp(tint.rgb,float3(.48,.92,1),edge*.55),a*tint.a*reveal);
    }
    float2 scale=bounds.zw/max(viewport.w,.001);
    float2 p=i.uv*scale;
    float d=1000;
    [unroll]for(int j=0;j<10;++j)d=min(d,sd(p,lines[j].xy*scale,lines[j].zw*scale));
    // 細い白い芯と青い光のにじみ。加算合成なので四角い板は出ない。
    float core=exp(-d*d/1.1);
    float halo=exp(-d*d/15.0);
    float haze=exp(-d*d/67.0);
    // ロゴ用だけ、放電の先端を進めて後ろを消す。メニュー雷は従来の固定形状。
    float window=anim.w>.5?smoothstep(anim.y-.08,anim.y+.02,i.uv.x)
        *(1-smoothstep(anim.x-.005,anim.x+.035,i.uv.x)):1;
    float3 rgb=(core*float3(1,1,1)+halo*tint.rgb*.78+haze*tint.rgb*.13)*tint.a*window;
    return float4(rgb,1);
}
)HLSL";
            auto* d=GetDevice();if(!d)return false;
            Blob data,errors;
            auto compile=[&](const char* text,const char* target)
            {
                errors.Reset();
                HRESULT hr=D3DCompile(text,std::strlen(text),nullptr,nullptr,nullptr,"main",target,
                    D3DCOMPILE_OPTIMIZATION_LEVEL3,0,data.ReleaseAndGetAddressOf(),errors.GetAddressOf());
                if(errors)OutputDebugStringA(static_cast<const char*>(errors->GetBufferPointer()));
                return SUCCEEDED(hr);
            };
            if(!compile(v,"vs_5_0")||FAILED(d->CreateVertexShader(data->GetBufferPointer(),data->GetBufferSize(),nullptr,vs.GetAddressOf())))return false;
            if(!compile(p,"ps_5_0")||FAILED(d->CreatePixelShader(data->GetBufferPointer(),data->GetBufferSize(),nullptr,ps.GetAddressOf())))return false;
            D3D11_BUFFER_DESC desc={};desc.ByteWidth=sizeof(Params);desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
            ready=SUCCEEDED(d->CreateBuffer(&desc,nullptr,cb.GetAddressOf()));
            return ready;
        }
        void Text(const NativeLabel& label,float w,float h,float x,float y,float s,XMFLOAT4 color,float reveal=1)
        {
            if(!label.texture||reveal<=0)return;
            Params p={};p.rect={x,y-label.height*s*.5f,label.width*s,label.height*s};
            p.viewport={w,h,0,s};p.tint=color;p.anim={0,0,reveal,0};
            Draw(p,label.texture->GetResource(),false);
        }
        void Lightning(float w,float h,float x,float y,float s,float length,float intensity,
            const std::array<XMFLOAT4,10>& segments,float front=1,float tail=0,bool travelling=false)
        {
            if(intensity<=0)return;
            Params p={};p.rect={x,y-28*s,length*s,56*s};p.viewport={w,h,1,s};
            p.tint={.12f,.64f,1.0f,intensity};p.anim={front,tail,1,travelling?1.0f:0.0f};
            for(int i=0;i<10;++i)p.lines[i]=segments[i];
            Draw(p,nullptr,true);
        }
    };

    // フォント描画の代替経路。標準描画が使えない場合にのみ使用。
    struct Label
    {
        TextMesh original, mesh;
        float width=0;
        void Init(FontSystem& font,const char* text) { original=font.BuildTextMesh(text,0,0); }
        void Layout(float height,float maxWidth)
        {
            mesh=original; width=0;
            if(mesh.vertices.empty()) return;
            float loX=mesh.vertices[0].x, hiX=loX,loY=mesh.vertices[0].y,hiY=loY;
            for(const auto& v:mesh.vertices)
            {
                loX=(std::min)(loX,v.x); hiX=(std::max)(hiX,v.x);
                loY=(std::min)(loY,v.y); hiY=(std::max)(hiY,v.y);
            }
            float s=(std::min)(height/(std::max)(1.0f,hiY-loY),maxWidth/(std::max)(1.0f,hiX-loX));
            width=(hiX-loX)*s;
            for(auto& v:mesh.vertices)
            {
                v.x=(v.x-loX)*s; v.y=(v.y-(loY+hiY)*0.5f)*s;
            }
        }
        void Draw(FontSystem& font,float screenWidth,float x,float y,XMFLOAT4 color)
        {
            // DrawMesh は画面中央基準なので、左寄せ位置から中心へ変換する。
            font.DrawMesh(mesh,x+width*0.5f-screenWidth*0.5f,y,color.x,color.y,color.z,color.w);
        }
    };
}

struct SceneTitle::Presentation
{
    TitleHero hero;
    Shot shot;
    Atmosphere air;
    BloomEffect bloom;
    FontSystem font;
    TitleOverlay overlay;
    Rect2DRenderer rect;
    bool heroOK=false,airOK=false,fontOK=false,rectOK=false,bloomOK=false,overlayOK=false,nativeOK=false;
    UINT width=0,height=0;
    std::mt19937 rng{std::random_device{}()};
    float time=0,untilFlash=3.8f,flashAge=FlashDuration;
    float gazeAge=0,gazeDuration=.35f,gazeWait=1.0f;
    float yaw=0,pitch=0,oldYaw=0,oldPitch=0,targetYaw=0,targetPitch=0;
    XMFLOAT2 strike={.65f,-.1f};
    std::array<XMFLOAT4,SegmentCount> lines={};
    int selected=0,pendingAction=0,stickLatch=0;
    WORD oldButtons=0;
    float confirmAge=0;
    std::array<float,2> panelLevel={{1,0}};
    enum TextID{Title,Start,Exit,Controls,TextCount};
    std::array<Label,TextCount> labels;
    std::array<NativeLabel,TextCount> nativeLabels;
    std::array<XMFLOAT4,10> menuBolt={};
    std::array<XMFLOAT4,10> logoBolt={};
    float logoAge=0;
    void InitLogoBolt()
    {
        // 入場時だけ線分を生成。画面全体ではなく、文字が出る範囲に限定。
        std::array<XMFLOAT2,9> p={};
        p[0]={.015f,.50f};
        for(int i=1;i<8;++i)p[i]={.015f+.97f*i/8.0f,Rand(.28f,.72f)};
        p[8]={.985f,.50f};
        for(int i=0;i<8;++i)logoBolt[i]={p[i].x,p[i].y,p[i+1].x,p[i+1].y};
        logoBolt[8]={p[2].x,p[2].y,p[2].x+.13f,.12f};
        logoBolt[9]={p[5].x,p[5].y,p[5].x+.15f,.89f};
    }
    void AdvanceLogo(float dt,bool fadeFinished)
    {
        if(!fadeFinished)return;
        const float end=LogoDelay+LogoStrikeTime+(std::max)(LogoAfterglow,LogoRevealDelay);
        logoAge=(std::min)(end,logoAge+dt);
    }
    float uiFlashAge=1.0f,uiFlashDuration=MenuMoveFlashTime;
    bool uiConfirmed=false;
    int uiFlashRow=0;

    // 一回の入力につき一回だけ形状を生成。長押し/毎フレーム生成はしない。
    void TriggerMenuLightning(bool confirm)
    {
        uiFlashRow=selected;uiConfirmed=confirm;
        uiFlashAge=0;uiFlashDuration=confirm?MenuConfirmFlashTime:MenuMoveFlashTime;
        std::array<XMFLOAT2,9> p={};
        p[0]={.07f,.50f};
        for(int i=1;i<8;++i)p[i]={.07f+.86f*i/8.0f,Rand(.30f,.70f)};
        p[8]={.93f,.50f};
        for(int i=0;i<8;++i)menuBolt[i]={p[i].x,p[i].y,p[i+1].x,p[i+1].y};
        menuBolt[8]={p[3].x,p[3].y,p[3].x+.15f,.16f};
        menuBolt[9]={p[5].x,p[5].y,p[5].x+.14f,.85f};
    }

    float TextWidth(int id,float s) const
    {
        return nativeOK?nativeLabels[id].width*s:labels[id].width;
    }
    void DrawText(int id,float w,float h,float x,float y,float s,XMFLOAT4 c,float reveal=1)
    {
        if(reveal<=0)return;
        if(nativeOK)overlay.Text(nativeLabels[id],w,h,x,y,s,c,reveal);
        else if(fontOK){c.w*=reveal;labels[id].Draw(font,w,x,y,c);}
    }

    float Rand(float lo,float hi){return std::uniform_real_distribution<float>(lo,hi)(rng);}
    float Flash() const
    {
        // 1回だけ発光して減衰。画面全体を白くする点滅は使わない。
        float t=Clamp01(flashAge/FlashDuration);
        return LightningIntensity*(1-t)*(1-t);
    }
    void Strike()
    {
        float aspect=height?float(width)/height:16.0f/9.0f;
        float side=Rand(0,1)>.5f?1.0f:-1.0f;
        strike={side*aspect*Rand(.30f,.44f),Rand(-.20f,.12f)};
        XMFLOAT2 a={side*aspect*Rand(.42f,.55f),-.54f};
        std::array<XMFLOAT2,9> points={};
        points[0]=a;
        // 主線を8本、枝を4本。一本の放電中は形状を変えない。
        for(int i=1;i<=8;++i)
        {
            float k=float(i)/8;
            points[i]={a.x+(strike.x-a.x)*k+side*Rand(-.07f,.07f),
                a.y+(strike.y-a.y)*k+Rand(-.025f,.025f)};
            lines[i-1]={points[i-1].x,points[i-1].y,points[i].x,points[i].y};
        }
        for(int j=0;j<2;++j)
        {
            XMFLOAT2 from=points[2+j*3];
            XMFLOAT2 mid={from.x+side*Rand(.07f,.15f),from.y+Rand(.02f,.12f)};
            XMFLOAT2 end={mid.x+side*Rand(.08f,.22f),mid.y+Rand(.04f,.15f)};
            lines[8+j*2]={from.x,from.y,mid.x,mid.y};
            lines[9+j*2]={mid.x,mid.y,end.x,end.y};
        }
        flashAge=0;untilFlash=Rand(FlashIntervalMin,FlashIntervalMax);
    }

    bool LoadJapaneseFont(const std::string& path)
    {
        if(!font.Initialize(GetDevice(),GetContext(),path,96))return false;
        const auto& parser=font.GetFont().GetParser();
        for(char32_t c:std::u32string(U"ゲームスタート終了"))
            if(!parser.GetGlyphIndex(static_cast<uint32_t>(c))){font.Finalize();return false;}
        return true;
    }
    Presentation()
    {
        heroOK=hero.Init();
        airOK=air.Init();
        if(!heroOK)OutputDebugStringA("Title: hero mesh unavailable.\n");
        if(!airOK)OutputDebugStringA("Title: atmosphere shader unavailable.\n");
        rectOK=rect.Initialize(GetDevice());
        overlayOK=overlay.Init();
        InitLogoBolt();
        // 本体メニューは「Yu Gothic UI」の標準描画。タイトルはやや字間を広げた技術的な書体。
        nativeOK=overlayOK
            &&nativeLabels[Title].Init(L"SPARK BERSERK",L"Bahnschrift SemiCondensed",46,FW_SEMIBOLD,2)
            &&nativeLabels[Start].Init(L"ゲームスタート",L"Yu Gothic UI",35,FW_SEMIBOLD,0)
            &&nativeLabels[Exit].Init(L"ゲーム終了",L"Yu Gothic UI",35,FW_SEMIBOLD,0)
            &&nativeLabels[Controls].Init(L"L STICK / D-PAD   A / ENTER",L"Segoe UI",17,FW_NORMAL,0);
        if(!nativeOK)
        {
            char windows[MAX_PATH]={};
            UINT len=GetWindowsDirectoryA(windows,MAX_PATH);
            if(len&&len<MAX_PATH)
            {
                std::string dir=std::string(windows)+"\\Fonts\\";
                fontOK=LoadJapaneseFont(dir+"YuGothB.ttc");
                if(!fontOK)fontOK=LoadJapaneseFont(dir+"meiryo.ttc");
                if(!fontOK)fontOK=LoadJapaneseFont(dir+"msgothic.ttc");
            }
            if(!fontOK)fontOK=LoadJapaneseFont("Assets/Fonts/APJapanesefont.ttf");
            if(!fontOK)fontOK=LoadJapaneseFont("Assets/Fonts/AbashiriMincho.ttf");
            bool japanese=fontOK;
            if(!fontOK)fontOK=font.Initialize(GetDevice(),GetContext(),ASSETFONT,96);
            if(fontOK)
            {
                const char* names[TextCount]={"SPARK BERSERK",japanese?u8"ゲームスタート":"GAME START",
                    japanese?u8"ゲーム終了":"EXIT GAME","L STICK / D-PAD   A / ENTER"};
                for(int i=0;i<TextCount;++i)labels[i].Init(font,names[i]);
            }
            OutputDebugStringA("Title: native text unavailable; original font fallback.\n");
        }
        bloom.SetThreshold(.72f);bloom.SetStrength(BloomStrength);bloom.SetToneMapping(true);bloom.SetExposure(TitleExposure);
        XINPUT_STATE pad={};
        if(XInputGetState(0,&pad)==ERROR_SUCCESS)
        {
            oldButtons=pad.Gamepad.wButtons;
            if(pad.Gamepad.sThumbLY>18000)stickLatch=-1;
            if(pad.Gamepad.sThumbLY<-18000)stickLatch=1;
        }
    }
    ~Presentation(){rect.Finalize();}
    float ConfirmProgress() const{return pendingAction?Clamp01(confirmAge/ConfirmSeconds):0;}
    void BeginCommit(int action){pendingAction=action;confirmAge=0;TriggerMenuLightning(true);}
    void UpdateAnimation(float dt)
    {
        time+=dt;
        uiFlashAge=(std::min)(uiFlashDuration,uiFlashAge+dt);
        flashAge=(std::min)(FlashDuration,flashAge+dt);
        untilFlash-=dt;
        if(untilFlash<=0&&!pendingAction)Strike();
        // 監視カメラ風：次の視線をランダムに決定し、静止と短い旋回を交互に繰り返す。
        if(gazeAge<gazeDuration)
        {
            gazeAge=(std::min)(gazeDuration,gazeAge+dt);
            float k=Smooth(gazeAge/gazeDuration);
            yaw=oldYaw+(targetYaw-oldYaw)*k;pitch=oldPitch+(targetPitch-oldPitch)*k;
        }
        else
        {
            gazeWait-=dt;
            if(gazeWait<=0)
            {
                oldYaw=yaw;oldPitch=pitch;
                targetYaw=XMConvertToRadians(Rand(-EyeYawDegrees,EyeYawDegrees));
                targetPitch=XMConvertToRadians(Rand(-EyePitchDegrees,EyePitchDegrees));
                gazeDuration=Rand(.24f,.50f);gazeAge=0;gazeWait=Rand(.55f,2.0f);
            }
        }
        for(int i=0;i<2;++i)
        {
            float target=i==selected?1.0f:0.0f,step=5*dt;
            panelLevel[i]+=(std::max)(-step,(std::min)(step,target-panelLevel[i]));
        }
        if(pendingAction)confirmAge=(std::min)(ConfirmSeconds,confirmAge+dt);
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
            TriggerMenuLightning(false);
            g_sound.PlaySe(SeCue::Button);
            return 0;
        }
        if (!(pressed & XINPUT_GAMEPAD_A) && !IsKeyTrigger(VK_RETURN)) return 0;
        g_sound.PlaySe(SeCue::Button);
        return selected==0?1:2;
    }

    void Resize(UINT w,UINT h)
    {
        if(w==width&&h==height)return;
        width=w;height=h;shot.Configure(float(w)/h,hero.Unit());
        bloomOK=bloom.Resize(w,h);
        float s=(std::min)(w/1920.0f,h/1080.0f);
        if(nativeOK)return;
        labels[Title].Layout(46*s,w*.48f);
        labels[Start].Layout(34*s,w*.30f);
        labels[Exit].Layout(34*s,w*.30f);
        labels[Controls].Layout(16*s,w*.40f);
    }
    void Rect(float x,float y,float w,float h,XMFLOAT4 c)
    {
        if(rectOK&&w>0&&h>0)rect.Draw(GetContext(),x,y,w,h,c.x,c.y,c.z,c.w);
    }
    void DrawUI()
    {
        float w=float(width),h=float(height),s=(std::min)(w/1920.0f,h/1080.0f);
        SetDepthTest(DEPTH_DISABLE);SetBlendMode(BLEND_ALPHA);SetCullingMode(D3D11_CULL_NONE);
        // 顔を塞がないようにタイトルと操作を左側へ。ロゴ画像は残して表示だけ切替。
        const float left=w*.065f;
        // 選択文字は同じフォントサイズのまま色だけ変える。
        // 日本語の字形を縦横に引き延ばさない。
        // 雷が先行し、少し遅れて同じ位置の文字が左から現れる。
        // 雷を先に描くことで、ロゴの文字はその上に重なる。
        const float age=logoAge-LogoDelay;
        const float front=Clamp01(age/LogoStrikeTime);
        const float reveal=Clamp01((age-LogoRevealDelay)/LogoStrikeTime);
        const float fade=1-Clamp01((age-LogoStrikeTime)/LogoAfterglow);
        const float tail=front-.43f+.43f*Clamp01((age-LogoStrikeTime)/LogoAfterglow);
        const float logoWidth=TextWidth(Title,s);
        if(overlayOK&&age>0&&fade>0&&logoWidth>0)
        {
            float intensity=1.25f*fade*Smooth(front*12);
            overlay.Lightning(w,h,left-4*s,h*.09f,s,logoWidth/(std::max)(s,.001f),
                intensity,logoBolt,front,tail,true);
        }
        DrawText(Title,w,h,left-4*s,h*.09f,s,{.88f,.92f,.94f,1},reveal);
        Rect(left,h*.13f,(std::max)(0.0f,logoWidth-8*s)*reveal,1.5f*s,{.33f,.44f,.48f,.65f});
        for(int i=0;i<2;++i)
        {
            float y=h*(.74f+i*.071f),a=panelLevel[i];
            Rect(left,y-17*s,3*s,34*s,{.89f,.12f,.15f,.12f+.88f*a});
            DrawText(Start+i,w,h,left+15*s,y,s,
                {.49f+.46f*a,.56f+.39f*a,.60f+.38f*a,1});
            if(pendingAction==i+1)
                Rect(left+17*s,y+25*s,TextWidth(Start+i,s)*ConfirmProgress(),2*s,{.95f,.20f,.20f,1});
        }
        DrawText(Controls,w,h,left-4*s,h*.93f,s,{.61f,.69f,.73f,1});
        if(overlayOK&&uiFlashAge<uiFlashDuration)
        {
            float k=1-Clamp01(uiFlashAge/uiFlashDuration);
            // 決定のほうが少し長く、強い。顔や他のUIまで光らせない。
            float strength=std::pow(k,.65f)*(uiConfirmed?1.3f:1.0f);
            float x=left+15*s+TextWidth(Start+uiFlashRow,s)+12*s;
            float y=h*(.74f+uiFlashRow*.071f);
            overlay.Lightning(w,h,x,y,s,MenuBoltLength*(uiConfirmed?1.18f:1.0f),strength,menuBolt);
        }
        if(pendingAction)Rect(0,0,w,h,{0,0,0,ConfirmProgress()*ConfirmProgress()});
        // 次に呼ばれるFadeBlackの描画ステートを元に戻しておく。
        Sprite::SetVertexShader(nullptr);Sprite::SetPixelShader(nullptr);
        Sprite::SetOffset({0,0});Sprite::SetUVPos({0,0});Sprite::SetUVScale({1,1});
        Sprite::SetColor({1,1,1,1});Sprite::SetTexture(nullptr);
        SetDepthTest(DEPTH_DISABLE);SetBlendMode(BLEND_ALPHA);
        SetCullingMode(D3D11_CULL_NONE);SetSamplerState(SAMPLER_LINEAR);
    }
    void Draw()
    {
        auto* rtv=GetDefaultRTV();auto* dsv=GetDefaultDSV();
        if(!rtv||!dsv||!rtv->GetWidth()||!rtv->GetHeight())return;
        SetRenderTargets(1,&rtv,dsv);
        Resize(rtv->GetWidth(),rtv->GetHeight());
        bool hdr=bloomOK&&bloom.BeginScene(dsv->GetView());
        if(!hdr)SetRenderTargets(1,&rtv,dsv);
        const float bg[4]={.005f,.008f,.012f,1};
        GetContext()->ClearRenderTargetView(hdr?bloom.GetSceneRTV():rtv->GetView(),bg);
        GetContext()->ClearDepthStencilView(dsv->GetView(),D3D11_CLEAR_DEPTH,1,0);
        float aspect=float(width)/height,f=Flash();
        if(airOK)air.Draw(time,aspect,false,f,strike,lines);
        SetDepthTest(DEPTH_ENABLE);SetBlendMode(BLEND_NONE);SetCullingMode(D3D11_CULL_NONE);SetSamplerState(SAMPLER_ANISOTROPIC);
        if(heroOK)hero.Draw(shot,yaw,pitch,f,strike.x>0?-1.0f:1.0f);
        if(airOK)air.Draw(time,aspect,true,f,strike,lines);
        if(hdr)bloom.EndScene(rtv->GetView());
        SetRenderTargets(1,&rtv,dsv);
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
    m_presentation->UpdateAnimation(dt);
    // RootDrawの黒フェードに隠れないよう、フェードインが終わってから開始。
    m_presentation->AdvanceLogo(dt,!m_pFade||m_pFade->IsFinish()||m_pFade->IsFadeOut());
    if (m_committed || NextScene()!=-1) return;
    if (!m_presentation->pendingAction)
    {
        const int action=m_presentation->Input();
        if (action) m_presentation->BeginCommit(action);
        return;
    }
    if (m_presentation->ConfirmProgress()<1.0f) return;
    m_committed=true;
    if (m_presentation->pendingAction==1) SetNext(1);
    else RequestGameExit();
}
void SceneTitle::Draw()
{
    m_presentation->Draw();
}
