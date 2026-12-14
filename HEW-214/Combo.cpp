#include "Combo.h"
#include "Player.h"
Combo::Combo(Player* pPlayer)
	:m_CountCombo(0)
	,m_comboTimer(0.0f)
	,m_pPlayer(nullptr)
{
	m_pPlayer = pPlayer;
}

Combo::~Combo()
{
}


void Combo::UpdateCombo(float deltaTime)
{
	if (m_CountCombo <= 0)return;

	m_comboTimer -= (std::max)(0.0f, deltaTime);

	if (m_comboTimer <= 0.0f) {
		ResetCombo();
	}
}

void Combo::DrawCombo()
{
}


void Combo::AddCombo(int num)
{
	if (num <= 0)return;

	m_CountCombo += (std::min)(num,999-m_CountCombo);
	m_comboTimer = COMBO_DURATION;

	if (m_pPlayer->GetCombo()->GetCombo() <= 30) {
		//スピードの加算
		m_pPlayer->GetAddDishSpeed(0.2f);
	}
}

void Combo:: ResetCombo()
{
	m_CountCombo = 0;
	m_comboTimer = 0.0f;
	m_pPlayer->ResetDashSpeed();
}

int Combo::GetCombo() const {
	return  m_CountCombo;
}

float Combo::GetComboTimer() const
{
	return m_comboTimer;
}

float Combo::GetComboTimeRatio() const
{
	return (std::max)(0.0f,(std::min)(1.0f,m_comboTimer / COMBO_DURATION));
}
