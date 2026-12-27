#pragma once
#include <string>
#include <memory>
#include "Font/FontSystem.h"
#include "Font/TextObject.h"
#include "Rect2DRenderer.h"
class WaveManager;
class WaveUI
{
public:
    bool Initialize(ID3D11Device* device,ID3D11DeviceContext* context,FontSystem& fontsystem);
    void Update(const WaveManager& waveManager);
    void Draw();
    void Finalize();
private:
    std::unique_ptr<TextObject> m_waveText,m_timeText,m_killText;
    Rect2DRenderer m_rect;
    ID3D11DeviceContext* m_context=nullptr;
    float m_ratio=0.0f,m_remaining=60.0f;
};
