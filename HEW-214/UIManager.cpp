
#include "UIManager.h"

#include "Player.h"
#include "Energy.h"
#include "Profiler.h"
bool UIManager::Initialize(ID3D11Device* device,const Player& player,FontSystem& fontsystem)
{
    if (!device || !player.GetEnergy())
        return false;

    if (m_initialized)
        return true;

    if (!m_rectRenderer.Initialize(device))
        return false;

    if (!m_lifeUI.Initialize(device))
    {
        m_rectRenderer.Finalize();
        return false;
    }

    if (!m_energyUI.Initialize(*player.GetEnergy()))
    {
        return false;
    }
    m_comboUI.Init(fontsystem);
    m_initialized = true;
    return true;
}

void UIManager::Update(Player& player,float deltaTime)
{
    
    if (!m_initialized)
        return;

    m_lifeUI.Update(player.GetLife(),deltaTime);

    const Energy* energy = player.GetEnergy();

    if (energy)
    {
        m_energyUI.Update(*energy,deltaTime);
    }
    m_comboUI.Update(player.GetCombo()->GetCombo(),player.GetCombo()->GetComboTimeRatio(), deltaTime);
    m_feverUI.Update(*player.GetFever());
}

void UIManager::Draw(ID3D11DeviceContext* context)
{
    if (!m_initialized || !context)
        return;

    // エネルギーゲージ
    m_energyUI.Draw(context, m_rectRenderer);
    // ライフコア
    m_lifeUI.Draw(context);

    

    m_comboUI.Draw(context, m_rectRenderer);
    m_feverUI.Draw(context, m_rectRenderer);
}

bool UIManager::ConsumeLifeDamageEvent()
{
    return m_lifeUI.ConsumeDamageEvent();
}

void UIManager::Finalize()
{
    if (!m_initialized)return;
    m_lifeUI.Finalize();
    m_rectRenderer.Finalize();
    
    m_initialized = false;
}
