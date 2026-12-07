#pragma once
class Fade {
private:
	bool m_isFadeIn;//フェードインフラグ
	float m_time;//現在のフェード経過時間
	float m_maxTime;//フェードの最大時間
public:
	Fade();
	virtual ~Fade();
	//更新処理
	void Update();
	//描画処理
	void Draw();

	//フェードの初期設定
	void SetFade(float time, bool isIn);
	// 設定内容のまま再スタート 
	void Start(bool isIn);
	// フェード終了判定 
	bool IsFinish();
	// フェードイン判定 
	bool IsFadeIn();
	// フェードアウト判定 
	bool IsFadeOut();
	// フェードの経過割合を取得（開始時点で１、終了時点で0） 
	float GetRate();
	// フェードの透明度を取得 
	float GetAlpha();

protected:
	// フェードイン/アウトはそれぞれ継承先で実装 
	virtual void DrawFadeIn(float alpha);
	virtual void DrawFadeOut(float alpha);
};