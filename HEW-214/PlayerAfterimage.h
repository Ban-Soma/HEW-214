#pragma once
#include <DirectXMath.h>
#include <deque>
#include <memory>
#include "Shader.h"

class Model;
class Camera;

class PlayerAfterimage
{
public:
    bool Initialize();
    void Shutdown();
    void Clear();
    void Update(float dt);
    void RecordSegment(const DirectX::XMFLOAT3& from,
        const DirectX::XMFLOAT3& to,
        const DirectX::XMFLOAT3& rotation);
    void Draw(Model* model, Camera* camera, const DirectX::XMFLOAT3& scale);
    void DrawPreview(Model* model, Camera* camera,
        const DirectX::XMFLOAT3& scale,
        const DirectX::XMFLOAT3& pos,
        const DirectX::XMFLOAT3& rotation);

private:
    struct Ghost
    {
        DirectX::XMFLOAT3 pos;
        DirectX::XMFLOAT3 rotation;
        float age = 0.0f;
    };
    static constexpr float LIFE = 0.12f;
    static constexpr float SPACING = 0.8f;
    static constexpr size_t MAX_GHOSTS = 24;

    std::deque<Ghost> m_ghosts;
    float m_carryDistance = 0.0f;
    std::unique_ptr<PixelShader> m_pixelShader;
    ID3D11BlendState* m_blend = nullptr;
    ID3D11DepthStencilState* m_depthState = nullptr;
};
