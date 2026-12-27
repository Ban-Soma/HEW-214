#pragma once
#include <algorithm>

struct KillVisualBudget
{
    enum : int {
        MaxFullEffects = 4, MaxSounds = 3,
        MaxArcsPerFrame = 36, MaxActiveArcs = 72
    };
    void BeginFrame() { m_events = 0; m_arcs = 0; }
    int NextKill() { return m_events++; }
    int AllowedArcs(int wanted, int active) const
    {
        const int frameRoom = MaxArcsPerFrame - m_arcs;
        const int activeRoom = MaxActiveArcs - active;
        return (std::max)(0, (std::min)(wanted, (std::min)(frameRoom, activeRoom)));
    }
    void RecordArcs(int actual) { if (actual > 0) m_arcs += actual; }
private:
    int m_events = 0;
    int m_arcs = 0;
};
