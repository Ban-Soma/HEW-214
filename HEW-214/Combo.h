#pragma once
class Player;
class Combo {
private:
	int m_CountCombo;
	static constexpr float COMBO_DURATION = 3.0f;
	float m_comboTimer = 0.0f;
	Player* m_pPlayer;

public:
	Combo(Player*);
	~Combo();

	void UpdateCombo(float deltaTime);
	void DrawCombo();

	void AddCombo(int num);
	void ResetCombo();

	int GetCombo() const;

	float GetComboTimer()const;
	float GetComboTimeRatio()const;
};
