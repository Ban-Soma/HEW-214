#include "Bullet.h"
#include "Geometory.h"
#include "GameTime.h"
#include "Defines.h"
#include "BulletModelShared.h"
#include "Model.h"
#include "ShaderList.h"
#include "Camera.h"
#include <memory>
#include <cmath>
namespace
{
    // One asset for all bullets. No per-bullet FBX loading or Model allocation.
    std::unique_ptr<Model> g_bulletModel;
    Camera* g_bulletCamera = nullptr; // non-owning
}

bool InitializeBulletModel(const char* fbxPath)
{
    if (g_bulletModel) return true;
    if (!fbxPath || !*fbxPath) return false;

    std::unique_ptr<Model> model(new Model());
    if (!model->Load(fbxPath))
        return false;

    g_bulletModel = std::move(model);
    return true;
}

void SetBulletModelCamera(Camera* camera)
{
    g_bulletCamera = camera;
}

void FinalizeBulletModel()
{
    g_bulletModel.reset();
    g_bulletCamera = nullptr;
}

Bullet::Bullet()
    : m_pos{ 0.0f,0.0f,0.0f }
    , m_scale{ BULLET_SCALE,BULLET_SCALE,BULLET_SCALE }
    , m_direction{ 0.0f,0.0f,0.0f }
    , m_speed(BULLET_SPEED)
    , m_life(BULLET_LIFETIME)
    , m_active(false)
{
}

Bullet::Bullet(DirectX::XMFLOAT3 pos,
    DirectX::XMFLOAT3 direction)
    : Bullet()
{
    Reset(pos, direction);
}

Bullet::~Bullet()
{

}

void Bullet::Reset(DirectX::XMFLOAT3 pos, DirectX::XMFLOAT3 direction)
{
    m_pos = pos;
    m_direction = direction;
    m_scale = { BULLET_SCALE,BULLET_SCALE,BULLET_SCALE };
    m_speed = BULLET_SPEED;
    m_life = BULLET_LIFETIME;
    m_active = true;
}

void Bullet::Update()
{
    if (!m_active)return;
    float dt = GameTime::DeltaTime();
    m_pos.x += m_direction.x * m_speed * dt;
    m_pos.y += m_direction.y * m_speed * dt;
    m_pos.z += m_direction.z * m_speed * dt;

    // ê∂ë∂éûä‘å∏è≠
    m_life -= dt;

    if (m_life <= 0)m_active = false;
}

void Bullet::Draw()
{
    if (!m_active) return;

    using namespace DirectX;
    const XMMATRIX t = XMMatrixTranslation(m_pos.x, m_pos.y, m_pos.z);
    const XMMATRIX s = XMMatrixScaling(m_scale.x, m_scale.y, m_scale.z);
    const float yaw = std::atan2(m_direction.x, m_direction.z);
    const XMMATRIX r = XMMatrixRotationY(yaw);

    XMFLOAT4X4 world;
    XMStoreFloat4x4(&world, XMMatrixTranspose(s * r * t));

    if (g_bulletModel && g_bulletCamera)
    {
        ShaderList::SetWorld(world);
        ShaderList::SetView(g_bulletCamera->GetViewMatrix());
        ShaderList::SetProjection(g_bulletCamera->GetProjectionMatrix());

        g_bulletModel->SetVertexShader(ShaderList::GetVS(ShaderList::VS_WORLD));
        g_bulletModel->SetPixelShader(ShaderList::GetPS(ShaderList::PS_UNLIT));

        for (unsigned int i = 0; i < g_bulletModel->GetMeshNum(); ++i)
        {
            const Model::Mesh* mesh = g_bulletModel->GetMesh(i);
            if (!mesh) continue;
            const Model::Material* material = g_bulletModel->GetMaterial(mesh->materialID);
            if (!material) continue;
            ShaderList::SetMaterial(*material);
            g_bulletModel->Draw(static_cast<int>(i));
        }
        return;
    }

    // Fallback when FBX is missing. Retain legacy debug box.
    Geometory::SetWorld(world);
    Geometory::DrawBox();
}

void Bullet::SetActive(bool active)
{
    m_active = active;
}
bool Bullet::IsAlive() const
{
    return m_active && m_life > 0;
}
bool Bullet::IsActive()const
{
    return m_active;
}
DirectX::XMFLOAT3 Bullet::GetPos()const
{
    return m_pos;
}
