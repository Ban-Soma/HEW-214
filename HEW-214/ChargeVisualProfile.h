#pragma once
namespace ChargeVisual
{
    struct Profile
    {
        int tier;
        int arcs;
        int streaks;
        float radiusScale;
        float widthScale;
        float lightRadius;
        float lightPower;
        bool active;
    };

    inline Profile GetProfile(int combo, bool moving, bool dashing,
        bool fever, bool overheated)
    {
        const int tier = combo >= 20 ? 3 : combo >= 10 ? 2 : combo >= 5 ? 1 : 0;
        const float radius[] = { 1.0f,1.10f,1.24f,1.40f };
        const float width[] = { 1.0f,1.12f,1.32f,1.58f };
        const float lightRadius[] = { 2.8f,3.2f,3.7f,4.4f };
        const float lightPower[] = { 4.0f,6.0f,8.5f,12.0f };
        const int base = fever ? 6 : dashing ? 5 : moving ? 3 : 2;
        const bool intense = dashing || fever;
        return { tier,overheated ? 0 : base + tier,overheated || !dashing ? 0 : 3 + tier / 2,
            radius[tier] * (intense ? 1.30f : 1.0f),
            width[tier] * (intense ? 1.40f : 1.0f),
            lightRadius[tier] * (intense ? 1.20f : 1.0f),
            overheated ? 0.0f : lightPower[tier] * (intense ? 1.35f : 1.0f),!overheated };
    }
}
