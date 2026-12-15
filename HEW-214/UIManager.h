#pragma once

#include <d3d11.h>
#include <memory>

#include "LifeCoreUI.h"
#include "EnergyUI.h"
#include "Rect2DRenderer.h"
#include "ComboUI.h"
#include "FeverUI.h"
class Player;
class FontSystem;
class UIManager
{
public:
    bool Initialize(ID3D11Device* device,const Player& player,FontSystem& fontsystem);

    void Update(Player& player,float deltaTime);

    void Draw(ID3D11DeviceContext* context);

    void Finalize();

    // GameScene‘¤‚ÅSE‚ð–Â‚ç‚·‚½‚ß‚Ì’Ê’m
    bool ConsumeLifeDamageEvent();

private:
    LifeCoreUI m_lifeUI;
    EnergyUI m_energyUI;
    ComboUI m_comboUI;
    Rect2DRenderer m_rectRenderer;
    FeverUI m_feverUI;

    bool m_initialized = false;
};
