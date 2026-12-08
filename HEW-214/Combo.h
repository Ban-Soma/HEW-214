#pragma once
class Combo {
private:
	int m_CountCombo;
	static constexpr float COMBO_DURATION = 3.0f;
	float m_comboTimer = 0.0f;


public:
	Combo();
	~Combo();

	void UpdateCombo(float deltaTime);
	void DrawCombo();

	void AddCombo(int num);
	void ResetCombo();

	int GetCombo() const;

	float GetComboTimer()const;
	float GetComboTimeRatio()const;
};
