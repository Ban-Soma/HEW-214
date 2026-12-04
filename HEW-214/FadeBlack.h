#pragma once
#include "Fade.h"
class FadeBlack : public Fade {
public:
	// 基本処理 
	FadeBlack() {}
	~FadeBlack() final {}

protected:
	// 今回はフェードイン・フェードアウト共に同じ処理で実装 
	void DrawFadeIn(float alpha) final;
	void DrawFadeOut(float alpha) final;
	// 共通フェード処理 
	void DrawFade(float alpha);
};