#include "Bullet.h"
#include "Geometory.h"
#include "GameTime.h"
#include "Defines.h"
#include "ShaderList.h"

Bullet::Bullet()
    : m_pos{ 0.0f, 0.0f, 0.0f }
    , m_scale{ BULLET_SCALE, BULLET_SCALE, BULLET_SCALE }
    , m_direction{ 0.0f, 0.0f, 0.0f }
    , m_speed(BULLET_SPEED)
    , m_life(BULLET_LIFETIME)
    , m_active(false)
    , m_pModel(nullptr)
{
   /* m_pModel = new Model();
    LoadBulletFbx("Assets/Model/ball_emissive 1.fbx");*/
}

Bullet::Bullet(DirectX::XMFLOAT3 pos, DirectX::XMFLOAT3 direction)
    : Bullet()
{
    Reset(pos, direction);
}

Bullet::~Bullet()
{
   /* SAFE_DELETE(m_pModel);*/
}

void Bullet::Reset(DirectX::XMFLOAT3 pos, DirectX::XMFLOAT3 direction)
{
    m_pos = pos;
    m_direction = direction;
    m_scale = { BULLET_SCALE, BULLET_SCALE, BULLET_SCALE };
    m_speed = BULLET_SPEED;
    m_life = BULLET_LIFETIME;
    m_active = true;
}

void Bullet::Update()
{
    if (!m_active)
        return;

    const float dt = GameTime::DeltaTime();

    m_pos.x += m_direction.x * m_speed * dt;
    m_pos.y += m_direction.y * m_speed * dt;
    m_pos.z += m_direction.z * m_speed * dt;

    m_life -= dt;

    if (m_life <= 0.0f)
        m_active = false;
}

void Bullet::Draw()
{
    if (!m_active || m_pModel == nullptr || m_pCamera == nullptr)
        return;

    // ワールド行列を作成してシェーダーに渡す
    const DirectX::XMMATRIX world =
        DirectX::XMMatrixScaling(m_scale.x, m_scale.y, m_scale.z) *
        DirectX::XMMatrixTranslation(m_pos.x, m_pos.y, m_pos.z);

    DirectX::XMFLOAT4X4 fWorld;
    DirectX::XMStoreFloat4x4(&fWorld, world);

    ShaderList::SetWorld(fWorld);
    ShaderList::SetView(m_pCamera->GetViewMatrix());
    ShaderList::SetProjection(m_pCamera->GetProjectionMatrix());

    m_pModel->SetVertexShader(ShaderList::GetVS(ShaderList::VS_ANIME));
    m_pModel->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

    SetDepthTest(DEPTH_ENABLE);

    if (m_pModel->UsesGlobalBones())
        m_pModel->SetGlobalBones();

    for (int i = 0; i < m_pModel->GetMeshNum(); ++i)
    {
        const Model::Mesh* mesh = m_pModel->GetMesh(i);
        if (mesh == nullptr)
            continue;

        Model::Material material = *m_pModel->GetMaterial(mesh->materialID);
        material.ambient = { 0.7f, 0.7f, 0.7f, 1.0f };

        ShaderList::SetMaterial(material);
        m_pModel->Draw(i);
    }
}

void Bullet::SetActive(bool active)
{
    m_active = active;
}

bool Bullet::IsAlive() const
{
    return m_active && m_life > 0.0f;
}

bool Bullet::IsActive() const
{
    return m_active;
}

DirectX::XMFLOAT3 Bullet::GetPos() const
{
    return m_pos;
}

void Bullet::SetCamera(Camera* camera)
{
    m_pCamera = camera;
}

bool Bullet::LoadBulletFbx(const char* file)
{
   /* if (m_pModel == nullptr)
        m_pModel = new Model();

    if (!m_pModel->Load(file))
        return false;*/

    return true;
}