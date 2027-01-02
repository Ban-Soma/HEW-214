#pragma once
#include "Scene.h"
#include <memory>

// タイトルシーン。3D背景とメニューを管理する。
class SceneTitle : public Scene
{
public:
    SceneTitle();
    ~SceneTitle() override;
    void Update() final;
    void Draw() final;

private:
    // 描画・演出・入力の実装を cpp 内部にまとめる。
    struct Presentation;
    std::unique_ptr<Presentation> m_presentation;
    bool m_committed = false; // 決定後の二重入力を防ぐ
};
