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

#define ASSETFONT "Assets/Fonts/AbashiriMincho.ttf"
// 3D空間定義
#define CMETER(value) (value * 0.01f)
#define METER(value) (value * 1.0f)
#define MSEC(value) (value / fFPS)
#define CMSEC(value) MSEC(CMETER(value))
static const float GRAVITY = 0.98f;

// タイトル
static const char* APP_TITLE = "スパークバーサーク";

// 画面サイズ
static const int SCREEN_WIDTH	= 1920;
static const int SCREEN_HEIGHT	= 1080;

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
#define MAX_ENEMY (100) //最大敵数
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

// フィーバータイム
constexpr float MAX_FEVER       = 50.0f;
constexpr float FEVER_KILL_GAIN = 1.0f;
constexpr float FEVER_TIME      = 10.0f;

//グラウンド
static constexpr float GROUND_SCALE = 80.0f;//フィールド大きさ

//壁
constexpr float WALL_REFLECT_BONUS = 2.5f; //反射
constexpr int MAX_REFLECTIONS_PER_FRAME = 6;
constexpr float WALL_POS_Y = 15.0f;//高さ

//カメラ
static constexpr float CAMERA_FOLLOW_SPEED_DASH = 5.0f;
static constexpr float CAMERA_FOLLOW_SPEED_IDLE = 15.0f;
static constexpr float CAMERA_RADY = 19.8f;
static constexpr float CAMERA_m_POS_x = 0.0f;
static constexpr float CAMERA_m_POS_y = 0.0f;
static constexpr float CAMERA_m_POS_z = -2.0f;
static constexpr float CAMERA_m_LOOK_x = 0.0f;
static constexpr float CAMERA_m_LOOK_y = 0.0f;
static constexpr float CAMERA_m_LOOK_z = 0.0f;
static constexpr float CAMERA_m_UP_x = 0.0f;
static constexpr float CAMERA_m_UP_y = 3.0f;
static constexpr float CAMERA_m_UP_z = 0.0f;
static constexpr float CAMERA_RADIANS = 60.0f;


//汎用
static constexpr float EPSILON = 0.0001f;//誤差の許容値


//光のエフェクト
constexpr float BLOOM_THRESHOLD = 1.3f;
constexpr float BLOOM_STRENGTH = 0.65f;
constexpr float BLOOM_EXPOSURE = 1.0f;

//影
constexpr int SHADOW_RESOLUTION = 1024;

//フォント
constexpr int GAME_FONT_SIZE = 24;

// プレイヤー初期位置
constexpr float PLAYER_START_X = 0.0f;
constexpr float PLAYER_START_Y = 0.2f;
constexpr float PLAYER_START_Z = 0.0f;

// プレイヤーサイズ
constexpr float PLAYER_SCALE = 0.2f;

// ゴール初期位置
constexpr float GOAL_POS_X = 0.0f;
constexpr float GOAL_POS_Y = 1.0f;
constexpr float GOAL_POS_Z = 0.0f;

// ゴールサイズ
constexpr float GOAL_SCALE = 0.2f;

// スポットライト設定
constexpr float LIGHT_RADIUS = 120.0f;
constexpr float LIGHT_POWER = 100.0f;
constexpr float LIGHT_INNER_ANGLE = 18.0f;
constexpr float LIGHT_OUTER_ANGLE = 80.0f;

// スポットライトの色
constexpr float LIGHT_COLOR_R = 1.0f;
constexpr float LIGHT_COLOR_G = 0.96f;
constexpr float LIGHT_COLOR_B = 0.88f;

// 床
constexpr float GROUND_TILE_SIZE = 1.5f;
constexpr float FLOOR_SCALE = 3.0f;
constexpr float FLOOR_HEIGHT = 0.2f;

// 反射
constexpr int PROBE_IBL_STRENGTH = 1.0f;
constexpr int PROBE_RESOLUTION = 128;
constexpr float PROBE_CENTER_Y = 3.0f;
constexpr float PROBE_SIZE_X = 25.0f;
constexpr float PROBE_SIZE_Y = 6.0f;
constexpr float PROBE_SIZE_Z = 25.0f;

// 床の反射設定
constexpr float FLOOR_REFLECTION = 0.0f;
constexpr float FLOOR_MATERIAL = 1.0f;

//部屋
constexpr int ROOM_PRODE = 128;

//タイトル
constexpr float TITLE_SIZE = 1.5;

//リフレクション
constexpr float REFLECTION_SIZE_X = 0.0f;
constexpr float REFLECTION_SIZE_Y = 0.0f;

//マテリアル
constexpr float MATERIAL_SIZE_X = 1.0f;
constexpr float MATERIAL_SIZE_Y = 1.0f;




#endif // __DEFINES_H__