#pragma once
#include "Scene.h"
#include "Texture.h"

class SceneResult :public Scene {
private:
	Texture* m_pLogo;//リザルト画面に表示する画像

public:
	SceneResult();
	~SceneResult();
	//更新処理
	void Update() final;
	//描画処理
	void Draw() final;

private:
	bool m_IsKeyPut; //キーが押されていない
};
