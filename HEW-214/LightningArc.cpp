#include "LightningArc.h"
#include "ElectricBoltStyle.h"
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
    m_settings.refreshInterval = settings.refreshInterval>0.f ? (std::max)(1.f/18.f,settings.refreshInterval) : 0.f;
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
    using namespace ElectricBoltStyle;
    const auto axis=Unit(Sub(m_end,m_start));
    auto side=Unit(Cross(axis,{0,1,0}));
    if(Len(side)<.01f)side=Unit(Cross(axis,{1,0,0}));
    if(Len(axis)<.01f){m_points.clear();m_branches.clear();return;}
    XMFLOAT3 p[65];
    const uint32_t seed=m_random();
    int n=ElectricBoltStyle::Path(p,m_start,m_end,side,m_settings.jitter,m_settings.segments,seed);
    m_points.assign(p,p+n+1);
    int used=0;
    const int maxBranches=(std::min)(m_settings.maxBranches,4);
    if(m_settings.branchLength>0)
    for(int i=1;i<n&&used<maxBranches;++i)
    {
        uint32_t k=seed+uint32_t(i)*371u;
        if(Rnd(k)>m_settings.branchProbability)continue;
        float sign=Rnd(k+1)>.5f?1.f:-1.f;
        float length=m_settings.branchLength*(.6f+.7f*Rnd(k+2));
        auto dir=Unit(Add(Mul(axis,.65f),Add(Mul(side,sign),Mul(Cross(axis,side),Signed(k+3)*.6f))));
        XMFLOAT3 twig[65];
        int sub=ElectricBoltStyle::Path(twig,p[i],Add(p[i],Mul(dir,length)),side,length*.23f,4,k);
        if(used>=int(m_branches.size()))m_branches.emplace_back();
        m_branches[used++].assign(twig,twig+sub+1);
    }
    m_branches.resize(used);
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
