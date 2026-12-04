#pragma once

#include "Rect2DRenderer.h"

#include <DirectXMath.h>
#include <d3d11.h>

class Player;
class Camera;

class AutoDashGauge
{
public:
    bool Initialize(ID3D11Device* device);

    void Draw(
        ID3D11DeviceContext* context,
        Player& player,
        Camera& camera
    );

    void Finalize();

private:
    Rect2DRenderer m_rect;
};
