#pragma once
#include <DirectXMath.h>
#include <vector>
#include <random>

struct LightningSettings
{
    float width = 0.007f;
    float jitter = 0.22f;
    float lifetime = 0.15f;
    int segments = 12;
    DirectX::XMFLOAT3 color = { 0.25f, 0.85f, 1.0f };

    float refreshInterval = 0.04f;
    float branchProbability = 0.25f;
    float branchLength = 0.45f;
    int maxBranches = 8;
    float branchWidthScale = 0.55f;
};

class LightningArc
{
public:
    LightningArc();
    void Start(const DirectX::XMFLOAT3& start,
        const DirectX::XMFLOAT3& end,
        const LightningSettings& settings = LightningSettings());
    void Update(float dt);
    bool IsActive() const { return m_active; }
    float GetAlpha() const;
    float GetWidth() const { return m_settings.width; }
    float GetBranchWidthScale() const { return m_settings.branchWidthScale; }
    DirectX::XMFLOAT3 GetColor() const { return m_settings.color; }
    const std::vector<DirectX::XMFLOAT3>& GetPoints() const { return m_points; }
    const std::vector<std::vector<DirectX::XMFLOAT3>>& GetBranches()const { return m_branches; }

private:
    void RegenerateShape();
    std::mt19937 m_random;
    LightningSettings m_settings;
    DirectX::XMFLOAT3 m_start = { 0,0,0 };
    DirectX::XMFLOAT3 m_end = { 0,0,0 };
    std::vector<DirectX::XMFLOAT3> m_points;
    std::vector<std::vector<DirectX::XMFLOAT3>>m_branches;
    float m_age = 0.0f;
    float m_refreshTimer = 0.0f;
    bool m_active = false;
};
