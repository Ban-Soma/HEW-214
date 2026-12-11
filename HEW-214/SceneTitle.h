#pragma once
#include "Scene.h"
#include "Texture.h"

class SceneTitle:public Scene {
private:
	Texture* m_pLogo;//タイトル画面に表示する画像

public:
	SceneTitle();
	~SceneTitle();
	//更新処理
	void Update() final;
	//描画処理
	void Draw() final;


private:
	bool m_IsKeyPut; //キーが押されていない
};
