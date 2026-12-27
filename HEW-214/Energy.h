#pragma once
#include "Defines.h"
#include <array>
class Energy
{
public:
	
	void Update(float deltaTime);

	void ConsumeDash();
	void OnDashEnd();

	void OnEnemyKilled(int count = 1);

	float GetEnergy()const;
	float GetEnergyRatio()const;

	bool IsOverheated()const;
	// DASH_COSTを1回分として換算した表示用データ
	int GetLampCapacity() const;
	int GetLitLampCount() const;
	// オーバーヒート中の共通点滅強度（0～1）
	float GetOverheatBlink() const;
    unsigned int GetSpendSerial(int i) const;
    unsigned int GetGainSerial(int i) const;
private:
	static constexpr int VisualSlots = static_cast<int>(MAX_ENERGY/DASH_COST);
    std::array<unsigned int,VisualSlots> m_spendSerial{},m_gainSerial{};
    void RecordLampChange(int before);
    float m_energy=100.0f;
	bool m_isOverheated=false;
	bool m_DashPending = false;
	float m_overheatBlinkPhase = 0.0f;
};