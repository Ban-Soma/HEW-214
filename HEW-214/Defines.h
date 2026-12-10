#ifndef __DEFINES_H__
#define __DEFINES_H__

#include <assert.h>
#include <Windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <Xinput.h>

static const int FPS = 60;
static const float fFPS = static_cast<float>(FPS);

// リソースパス
#define ASSET(path)	"Assets/"path

#define ASSETFONT "Assets/Fonts/851Gkktt_005.ttf"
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
static constexpr float PLAYER_COLLISION = 0.3f;//プレイヤーの当たり判定半径
static constexpr float DASH_SPEED = 20.0f;//ダッシュの速度
static constexpr float DASH_DISTANCE = 5.0f;//ダッシュの距離
static constexpr int PLAYER_LIFE = 3;//プレイヤーのライフ

static constexpr float SLOW_LEAD_TIME = 0.06f;//壁に接近する時間の目安

constexpr float BASE_INTERVAL = 2.0f;//コンボが0の時の自動ダッシュ間隔
constexpr float MIN_INTERVAL = 0.1f;//自動ダッシュ間隔の最小値
constexpr int COMBO_STEP = 10;//コンボが何回ごとに自動ダッシュ間隔を短縮するか
constexpr float REDUCTION_PER_STEP = 0.2f;//自動ダッシュ間隔の短縮量

static constexpr float DAMAGE_INVINCIBLE_TIME = 2.0f;//被弾後の無敵時間
//矢印
static constexpr float ARROW_SCALE_Z = 1.0f;

//敵
#define MAX_ENEMY (20) //最大敵数
static constexpr float MAX_DISTANCE = 20.0f;//生成範囲の最大距離
static constexpr float MIN_DISTANCE = 0.5f;//生成範囲の最小距離
static constexpr float ENEMY_COLLISON = 0.5f;//当たり判定

//弾
static constexpr float BULLET_SPEED = 5.0f;
static constexpr float BULLET_SCALE = 0.2f;
static constexpr float BULLET_LIFETIME = 300.0f;
//エネルギー
static constexpr float MAX_ENERGY = 100.0f;
static constexpr float DASH_COST = 50.0f;
static constexpr float KILL_RECOVERY = 100.0f;
static constexpr float OVERHEAT_TIME = 1.0f;

//グラウンド
static constexpr float GROUND_SCALE = 100.0f;//フィールド大きさ

//壁
constexpr float WALL_REFLECT_BONUS = 2.5f; //反射
constexpr int MAX_REFLECTIONS_PER_FRAME = 6;
constexpr float WALL_POS_Y = 15.0f;//高さ

//カメラ
static constexpr float CAMERA_FOLLOW_SPEED_DASH = 5.0f;
static constexpr float CAMERA_FOLLOW_SPEED_IDLE = 15.0f;
static constexpr float CAMERA_RADY = 19.8f;
//汎用
static constexpr float EPSILON = 0.0001f;//誤差の許容値
#endif // __DEFINES_H__