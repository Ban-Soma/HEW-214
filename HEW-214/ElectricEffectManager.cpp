#include "ElectricEffectManager.h"
#include <algorithm>
#include <cmath>

using namespace DirectX;

ElectricEffectManager::ElectricEffectManager()
    : m_random(std::random_device{}())
{
}

ElectricEffectManager::~ElectricEffectManager()
{
    Uninit();
}

bool ElectricEffectManager::Init()
{
    if (m_initialized)
        return true;

    m_initialized = m_renderer.Init();
    return m_initialized;
}

void ElectricEffectManager::Uninit()
{
    if (!m_initialized)
        return;
    Clear();
    m_renderer.Uninit();
    m_initialized = false;
}

void ElectricEffectManager::Clear()
{
    for (auto& arc : m_arcs)
    {
        if (arc.IsActive())
            arc.Update(1000000.0f);
    }
}

bool ElectricEffectManager::SpawnArc(const XMFLOAT3& start, const XMFLOAT3& end, const LightningSettings& settings)
{
    if (!m_initialized)
        return false;

    for (auto& arc : m_arcs)
    {
        if (!arc.IsActive())
        {
            arc.Start(start, end, settings);
            return true;
        }
    }
    return false;
}

int ElectricEffectManager::SpawnRadial(const XMFLOAT3& center,
    int count,
    float minLength,
    float maxLength,
    const LightningSettings& settings,
    float heightOffset)
{
    if (!m_initialized || count <= 0)
        return 0;

    count = (std::min)(count, static_cast<int>(MAX_ARCS));
    minLength = (std::max)(0.0f, minLength);
    maxLength = (std::max)(minLength, maxLength);
    heightOffset = (std::max)(0.0f, heightOffset);

    std::uniform_real_distribution<float> random01(0.0f, 1.0f);
    std::uniform_real_distribution<float> randomLength(minLength, maxLength);

    const float fullTurn = XM_2PI;
 
    const float sector = fullTurn / static_cast<float>(count);
    const float angleStart = random01(m_random) * fullTurn;

    XMFLOAT3 start = center;
    start.y += heightOffset;

    int spawned = 0;
    for (int i = 0; i < count; ++i)
    {
        float angle = angleStart + (static_cast<float>(i) +
            (random01(m_random) - 0.5f) * 0.8f) * sector;
        const float length = randomLength(m_random);

        XMFLOAT3 end = {
            start.x + std::cos(angle) * length,
            start.y,
            start.z + std::sin(angle) * length
        };


        LightningSettings radialSettings = settings;
        radialSettings.jitter = (std::min)(settings.jitter, 0.08f);
        radialSettings.branchLength = (std::min)(settings.branchLength, 0.30f);

        if (SpawnArc(start, end, radialSettings))
            ++spawned;
        else
            break; 
    }
    return spawned;
}

void ElectricEffectManager::Update(float unscaledDt)
{
    if (!m_initialized)
        return;

    unscaledDt = (std::max)(0.0f, unscaledDt);
    for (auto& arc : m_arcs)
    {
        if (arc.IsActive())
            arc.Update(unscaledDt);
    }
}

void ElectricEffectManager::Draw(const XMFLOAT3& cameraPos,
    const XMFLOAT4X4& view,
    const XMFLOAT4X4& projection)
{
    if (!m_initialized)
        return;

    for (const auto& arc : m_arcs)
    {
        if (arc.IsActive())
            m_renderer.Add(arc, cameraPos);
    }
    m_renderer.Flush(view, projection);
}

std::size_t ElectricEffectManager::ActiveCount() const
{
    std::size_t active = 0;
    for (const auto& arc : m_arcs)
        if (arc.IsActive()) ++active;
    return active;
}
