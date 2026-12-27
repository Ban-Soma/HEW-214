#ifndef __GEOMETORY_H__
#define __GEOMETORY_H__

#include <DirectXMath.h>
#include "Shader.h"
#include "MeshBuffer.h"
#include <cstddef>
class SceneLightManager;
struct ElectricLightGPU;

class Geometory
{
private:
	struct LineVertex
	{
		float pos[3];
		float color[4];
	};
	struct Vertex
	{
		float pos[3];
		float uv[2];
	};
public:
	static void Init();
	static void Uninit();

	static void SetWorld(DirectX::XMFLOAT4X4 world);
	static void SetView(DirectX::XMFLOAT4X4 view);
	static void SetProjection(DirectX::XMFLOAT4X4 proj);

	static void AddLine(DirectX::XMFLOAT3 start, DirectX::XMFLOAT3 end,
		DirectX::XMFLOAT4 color = DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f));
	static void DrawLines();
    static void AddTriangle(DirectX::XMFLOAT3 a, DirectX::XMFLOAT3 b,
        DirectX::XMFLOAT3 c, DirectX::XMFLOAT4 color);
    static void AddRibbon(DirectX::XMFLOAT3 a, DirectX::XMFLOAT3 b,
        float width, DirectX::XMFLOAT4 color);
    static void AddRing(DirectX::XMFLOAT3 center, float radius, float width,
        DirectX::XMFLOAT4 color, int segments = 32);
    static void DrawEffectTriangles(DirectX::XMFLOAT4X4 view, DirectX::XMFLOAT4X4 projection,
        bool additive = true);
    static void SetWallLighting(const SceneLightManager& scene, const ElectricLightGPU* lights,
        std::size_t count, bool enabled, float albedoTint, float ambientStrength);
    static void DrawWall();
    static void AddContactShadow(DirectX::XMFLOAT3 center,
        float radiusX, float radiusZ, float yaw, float opacity);
    static void DrawContactShadows(DirectX::XMFLOAT4X4 view, DirectX::XMFLOAT4X4 projection);
    static void DrawBox();
	static void DrawCylinder();
	static void DrawSphere();

	static void SetTexture(ID3D11ShaderResourceView* texture);
private:
	static void MakeVS();
	static void MakePS();
	static void MakeLineShader();
	static void MakeLine();
	static void MakeTexturePS();
    static void MakeWallPS();
    static void MakeContactShadowPS();
private:
	static void MakeBox();
	static void MakeCylinder();
	static void MakeSphere();

private:
	static const int MAX_LINE_NUM = 1000;
	static const int CIRCLE_DETAIL = 16;
private:
	static MeshBuffer* m_pBox;
	static MeshBuffer* m_pCylinder;
	static MeshBuffer* m_pSphere;
	static MeshBuffer* m_pLines;
	static Shader* m_pVS;
	static Shader* m_pPS;
	static Shader* m_pLineShader[2];
	static DirectX::XMFLOAT4X4 m_WVP[3];
	static void* m_pLineVtx;
	static int m_lineCnt;

	//’Ç
	static Shader* m_pTexturePS;
    static Shader* m_pWallPS;
    static Shader* m_pContactShadowPS;
	static ID3D11SamplerState* m_pSampler;
	static ID3D11ShaderResourceView* m_pCurrentTexture;
	
};

#endif // __GEOMETORY_H__