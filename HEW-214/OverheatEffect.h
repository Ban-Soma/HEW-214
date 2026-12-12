
#pragma once

class OverheatEffect
{
public:
    // 状態に応じて演出を更新
    static void Update(bool isOverheated, float dt);

    // 演出の強さ（0.0～1.0）
    static float GetAmount();

    // リセット
    static void Reset();

private:
    static float m_amount;

    static constexpr float FADE_IN_SPEED = 5.0f;
    static constexpr float FADE_OUT_SPEED = 4.0f;
};
