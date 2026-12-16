#pragma once
#include "Scene.h"
#include "Texture.h"
#include "Rect2DRenderer.h"
#include "Font/FontSystem.h"
#include "Font/TextMesh.h"
#include <array>

class SceneResult : public Scene
{
public:
    SceneResult();
    ~SceneResult() override;
    void Update() override;
    void Draw() override;

private:
    void BuildText();
    void DrawText(const TextMesh& mesh, float centerX, float y, float r, float g, float b, float a);
    void DrawPanel(float x, float y, float w, float h,
                   float r, float g, float b, float a);

    Texture* m_pBackground = nullptr;
    Rect2DRenderer m_rect;
    FontSystem m_font;
    TextMesh m_title;
    TextMesh m_rank;
    TextMesh m_control;
    std::array<TextMesh, 6> m_labels;
    std::array<TextMesh, 6> m_values;
    bool m_isClear = false;
    bool m_IsKeyPut = false;
    float m_intro = 0.0f;
};
