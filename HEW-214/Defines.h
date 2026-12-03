#ifndef __DEFINES_H__
#define __DEFINES_H__

#include <assert.h>
#include <Windows.h>
#include <stdarg.h>
#include <stdio.h>

static const int FPS = 60;
static const float fFPS = static_cast<float>(FPS);

// リソースパス
#define ASSET(path)	"Assets/"path

// 3D空間定義
#define CMETER(value) (value * 0.01f)
#define METER(value) (value * 1.0f)
#define MSEC(value) (value / fFPS)
#define CMSEC(value) MSEC(CMETER(value))
static const float GRAVITY = 0.98f;

// タイトル
static const char* APP_TITLE = "スパークバーサーク";

// 画面サイズ
static const int SCREEN_WIDTH	= 1280;
static const int SCREEN_HEIGHT	= 720;

// グリッドサイズ(デバッグ用
static const int	DEBUG_GRID_NUM		= 10;			// グリッド中心から端までの線の本数
static const float	DEBUG_GRID_MARGIN	= METER(1.0f);	// グリッド配置幅

#define SAFE_DELETE(p) {if(p){delete (p);(p) = nullptr;}}//メモリの開放

//プレイヤー
static constexpr float PLAYER_COLLISION = 0.3f;
//敵
#define MAX_ENEMY (20) //最大敵数
static constexpr float MAX_DISTANCE = 5.0f;
static constexpr float MIN_DISTANCE = 0.5f;
static constexpr float ENEMY_COLLISON = 0.5f;

//エネルギー
static constexpr float MAX_ENERGY = 100.0f;
static constexpr float DASH_COST = 50.0f;
static constexpr float KILL_RECOVERY = 100.0f;
static constexpr float OVERHEAT_TIME = 3.0f;
#endif // __DEFINES_H__