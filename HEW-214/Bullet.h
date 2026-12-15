#pragma once

#include <DirectXMath.h>
#include "ShockWave.h"
#include "Model.h"
#include "Camera.h"


class Bullet
{
private:
    DirectX::XMFLOAT3 m_pos;
    DirectX::XMFLOAT3 m_scale;
    DirectX::XMFLOAT3 m_direction;

    float m_speed; // 弾の速度
    float m_life; // 弾の生存時間

    bool m_active;
public:
    // コンストラクタ
    Bullet();
    // 引数付きコンストラクタ
    Bullet(DirectX::XMFLOAT3 pos,
        DirectX::XMFLOAT3 direction);
    // デストラクタ
    ~Bullet();

    void Reset(DirectX::XMFLOAT3 pos, DirectX::XMFLOAT3 direction);
    // 更新処理
    void Update();
    // 描画処理
    void Draw();
    void SetActive(bool active);
    bool IsActive()const;
    bool IsAlive() const;
    
    DirectX::XMFLOAT3 GetPos()const;

    //モデル関係
    Model* m_pModel;
    Camera* m_pCamera;
    void SetCamera(Camera* m_pCamera);
    bool LoadBulletFbx(const char* file);
};
