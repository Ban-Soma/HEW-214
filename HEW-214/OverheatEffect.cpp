#include "OverheatEffect.h"
#include <algorithm>

float OverheatEffect::m_amount = 0.0f;

void OverheatEffect::Update(bool isOverheated, float dt)
{
    const float target = isOverheated ? 1.0f : 0.0f;
    const float speed = isOverheated ? FADE_IN_SPEED : FADE_OUT_SPEED;
    const float step = (std::max)(0.0f, dt) * speed;

    if (m_amount < target)
        m_amount = (std::min)(target, m_amount + step);
    else
        m_amount = (std::max)(target, m_amount - step);
}

float OverheatEffect::GetAmount() { return m_amount; }
void OverheatEffect::Reset() { m_amount = 0.0f; }
