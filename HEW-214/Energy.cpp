#include "Energy.h"
#include "ResultData.h"
#include <algorithm>
#include <cmath>


void Energy::Update(float deltaTime)
{
	if (!m_isOverheated)return;
    const int before=GetLitLampCount();
	// 回復が近づくほど点滅周期を短くする（0.8秒→0.22秒）
	const float progress = (std::max)(0.0f, (std::min)(1.0f, m_energy / MAX_ENERGY));
	const float period = 0.8f - 0.58f * progress;
	m_overheatBlinkPhase += 6.28318530718f * (std::max)(0.0f, deltaTime) / period;
	//回復
	const float recoverySpeed = MAX_ENERGY / OVERHEAT_TIME;

	m_energy += recoverySpeed * deltaTime;
	m_energy = (std::min)(m_energy, MAX_ENERGY);
	if (m_energy >= MAX_ENERGY)
	{
		m_energy = MAX_ENERGY;
		m_isOverheated = false;
	}
    RecordLampChange(before);
}

void Energy::ConsumeDash()
{
	
    const int before=GetLitLampCount();
	m_energy = (std::max)(0.0f,m_energy-DASH_COST);
    RecordLampChange(before);
	m_DashPending = true;
	
}


void Energy::OnDashEnd()
{
	if (!m_DashPending)
		return;

	// ダッシュ終了を確定
	m_DashPending = false;

	// エネルギーが0ならオーバーヒート
	if (m_energy <= 0.0f)
	{
		m_energy = 0.0f;
		if (!m_isOverheated)
			++ResultStorage::Get().overheatCount;
		m_isOverheated = true;
		m_overheatBlinkPhase = 0.0f;
	}
}


void Energy::OnEnemyKilled(int count)
{
	if (count <= 0)return;

    int before=GetLitLampCount();
	m_energy += KILL_RECOVERY * count;
	m_energy = (std::min)(m_energy, MAX_ENERGY);
    RecordLampChange(before);

	//オーバーヒート中でも満タンになれば復帰
	if (m_isOverheated && m_energy >= MAX_ENERGY)
	{
		m_isOverheated = false;
	}

	
}

float Energy::GetEnergy() const
{
	return m_energy;
}

float Energy::GetEnergyRatio() const
{
	return m_energy/MAX_ENERGY;
}

bool Energy::IsOverheated() const
{
	return m_isOverheated;
}

int Energy::GetLampCapacity() const
{
	if (DASH_COST <= 0.0f) return 0;
	return (std::max)(0, static_cast<int>(std::floor(MAX_ENERGY / DASH_COST + 0.0001f)));
}

int Energy::GetLitLampCount() const
{
	if (DASH_COST <= 0.0f) return 0;
	const int count = static_cast<int>(std::floor((std::max)(0.0f, m_energy) / DASH_COST + 0.0001f));
	return (std::max)(0, (std::min)(GetLampCapacity(), count));
}

float Energy::GetOverheatBlink() const
{
	if (!m_isOverheated) return 0.0f;
	return 0.5f + 0.5f * std::sin(m_overheatBlinkPhase);
}


void Energy::RecordLampChange(int before)
{
    int after=GetLitLampCount();
    for(int i=after;i<before && i<VisualSlots;++i)++m_spendSerial[i];
    for(int i=before;i<after && i<VisualSlots;++i)++m_gainSerial[i];
}
unsigned int Energy::GetSpendSerial(int i) const
{ return i>=0 && i<VisualSlots?m_spendSerial[i]:0; }
unsigned int Energy::GetGainSerial(int i) const
{ return i>=0 && i<VisualSlots?m_gainSerial[i]:0; }
