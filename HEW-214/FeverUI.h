#pragma once
#include <d3d11.h>
#include <memory>
#include "Font/TextObject.h"
class Fever; class FontSystem; class Rect2DRenderer;
class FeverUI
{
public:
    void Init(FontSystem& font);
    void Update(const Fever& fever,float dt);
    void Draw(ID3D11DeviceContext* context,Rect2DRenderer& renderer);
private:
    float m_ratio=0,m_phase=0; bool m_isActive=false,m_canActive=false;
    std::unique_ptr<TextObject> m_label;
};
