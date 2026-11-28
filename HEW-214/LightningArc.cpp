#include "LightningArc.h"
#include <algorithm>
#include <cmath>
#include <random>
using namespace DirectX;

LightningArc::LightningArc() : m_random(std::random_device{}()) {}

void LightningArc::Start(const XMFLOAT3& start, const XMFLOAT3& end,
    const LightningSettings& settings)
{
    m_settings = settings;
    m_settings.segments = (std::max)(1, (std::min)(settings.segments, 64));
    m_settings.lifetime = (std::max)(0.001f, settings.lifetime);
    m_settings.width = (std::max)(0.0001f, settings.width);
    m_settings.jitter = (std::max)(0.0f, settings.jitter);
    m_settings.refreshInterval = (std::max)(0.0f, settings.refreshInterval);
    m_settings.branchProbability = (std::max)(0.0f, (std::min)(settings.branchProbability, 1.0f));
    m_settings.branchLength = (std::max)(0.0f, settings.branchLength);
    m_settings.maxBranches = (std::max)(0, (std::min)(settings.maxBranches, 32));
    m_settings.branchWidthScale = (std::max)(0.01f, settings.branchWidthScale);
    m_start = start;
    m_end = end;
    m_age = 0.0f;
    m_refreshTimer = 0.0f;
    m_active = true;
    RegenerateShape();
}

void LightningArc::RegenerateShape()
{
    m_points.clear();
    m_branches.clear();
    const int segments = m_settings.segments;
    m_points.reserve(static_cast<size_t>(segments) + 1);
    XMVECTOR a = XMLoadFloat3(&m_start);
    XMVECTOR b = XMLoadFloat3(&m_end);
    XMVECTOR axis = XMVectorSubtract(b, a);
    const float length = XMVectorGetX(XMVector3Length(axis));
    if (length < 0.0001f)
    {
        m_points.push_back(m_start);
        m_points.push_back(m_end);
        return;
    }
    axis = XMVectorScale(axis, 1.0f / length);
    XMVECTOR ref = std::abs(XMVectorGetY(axis)) < 0.9f
        ? XMVectorSet(0, 1, 0, 0) : XMVectorSet(1, 0, 0, 0);
    XMVECTOR side1 = XMVector3Normalize(XMVector3Cross(axis, ref));
    XMVECTOR side2 = XMVector3Normalize(XMVector3Cross(axis, side1));
    std::uniform_real_distribution<float> rnd(-1.0f, 1.0f);
    std::uniform_real_distribution<float> chance(0.0f, 1.0f);

    for (int i = 0; i <= segments; ++i)
    {
        float t = static_cast<float>(i) / segments;
        XMVECTOR p = XMVectorLerp(a, b, t);
        if (i > 0 && i < segments)
        {
            float amount = m_settings.jitter * std::sin(t * XM_PI);
            p = XMVectorAdd(p, XMVectorScale(side1, rnd(m_random) * amount));
            p = XMVectorAdd(p, XMVectorScale(side2, rnd(m_random) * amount));
        }
        XMFLOAT3 result;
        XMStoreFloat3(&result, p);
        m_points.push_back(result);
    }

    if (m_settings.branchLength <= 0 || m_settings.maxBranches == 0)
        return;

    for (int i = 1; i < segments &&
        static_cast<int>(m_branches.size()) < m_settings.maxBranches; ++i)
    {
        if (chance(m_random) > m_settings.branchProbability)
            continue;

        XMVECTOR start = XMLoadFloat3(&m_points[i]);
        XMVECTOR dir = XMVectorAdd(
            XMVectorScale(axis, 0.25f),
            XMVectorAdd(XMVectorScale(side1, rnd(m_random)),
                XMVectorScale(side2, rnd(m_random))));
        float dirLen = XMVectorGetX(XMVector3Length(dir));
        if (dirLen < 0.001f) dir = side1;
        dir = XMVector3Normalize(dir);
        float branchLen = m_settings.branchLength * (0.45f + chance(m_random) * 0.75f);

        const int branchSegments = 3;
        std::vector<XMFLOAT3> branch;
        branch.reserve(branchSegments + 1);
        branch.push_back(m_points[i]);
        for (int j = 1; j <= branchSegments; ++j)
        {
            float t = static_cast<float>(j) / branchSegments;
            XMVECTOR point = XMVectorAdd(start, XMVectorScale(dir, branchLen * t));
            if (j < branchSegments)
            {
                float deviation = branchLen * 0.18f * std::sin(t * XM_PI);
                point = XMVectorAdd(point, XMVectorScale(side1, rnd(m_random) * deviation));
                point = XMVectorAdd(point, XMVectorScale(side2, rnd(m_random) * deviation));
            }
            XMFLOAT3 out;
            XMStoreFloat3(&out, point);
            branch.push_back(out);
        }
        m_branches.push_back(std::move(branch));
    }
}

void LightningArc::Update(float dt)
{
    if (!m_active) return;
    dt = (std::max)(0.0f, dt);
    m_age += dt;
    if (m_age >= m_settings.lifetime)
    {
        m_active = false;
        return;
    }
    if (m_settings.refreshInterval > 0.0f)
    {
        m_refreshTimer += dt;
        if (m_refreshTimer >= m_settings.refreshInterval)
        {
            m_refreshTimer = std::fmod(m_refreshTimer, m_settings.refreshInterval);
            RegenerateShape();
        }
    }
}

float LightningArc::GetAlpha() const
{
    if (!m_active) return 0.0f;
    float t = (std::min)(1.0f, m_age / m_settings.lifetime);
    float remain = 1.0f - t;
    return remain * remain;
}
