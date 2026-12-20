#pragma once                    // このヘッダーを 1 回だけ読み込む
#include <vector>               // std::vector（降っているつぶの一覧）
#include <random>               // std::mt19937（つぶの位置・色をばらつかせる）
#include "SimpleMath.h"         // Vector3・Color
#include "ItemType.h"           // アイテムの種類（ITEM）
#include "CharaEmotions.h"      // 感情の種類（EmotionType）

class Texture2D;                // 画像（ポインタで持つだけなので、中身を知らなくてよい）

// =============================================================================================================================================
// C_ItemScreenEffect
// アイテムを使った後の、画面全体の演出（C_ItemPresentation のズームアウトが終わってから始まる）
//
// 流れ
// ｜1. つぶが画面を流れる（雨雲：しずくが斜めに降る　目覚まし：矢印が下から上へ　紙吹雪：七色の四角が降る）
// ｜2. ひときわ大きな 1 つが画面を通り過ぎる。そのまん中で、画面を同じ色で覆って、ゲームの画面を見えなくする
// ｜3. 見えない間に、スライムの感情を変える（TakeSwap が 1 回だけ true になる。変えるのはゲームシーン）
// ｜4. 覆いが晴れると、スライムの顔が変わっていて、画面に感情の色が重なっている（紙吹雪は明るく、雨雲は暗く、目覚ましは赤く。DrawTint）
//
// 状態と出来事を分けている（C_ItemPresentation と同じ）
// ｜IsPlaying … 演出の途中か（クリアタイムと操作を止める）
// ｜TakeSwap  … 画面が隠れた瞬間だけ 1 回 true（受け取ったら false に戻る）
//
// やらないこと
// ｜スライムの感情を変えること（TakeSwap を受け取ったゲームシーンが変える）
// =============================================================================================================================================
class C_ItemScreenEffect
{
	private:
	// 画面を流れるつぶ 1 つ
	struct Particle
	{
		DirectX::SimpleMath::Vector3 pos;       // 位置（画面の中央が 0,0。上が +）
		DirectX::SimpleMath::Vector3 vel;       // 1 秒に進む量
		float width;                            // 幅（高さは画像の縦横の比で決める）
		float rot;                              // 傾き（ラジアン）
		float spin;                             // 1 秒に回る量（紙吹雪だけ）
		DirectX::SimpleMath::Color color;       // 色（画像の色にかける）
	};

	bool playing = false;           // 演出の途中か
	bool swapEvent = false;         // 画面が隠れた出来事（TakeSwap で受け取ると false に戻る）
	bool swapped = false;           // もう隠れたか（2 回目を出さないため。隠れた後は、つぶを増やさない）
	ITEM item = CONFETTI;           // 使ったアイテム
	float timer = 0.0f;             // 演出が始まってからの時間（秒）
	float spawnTimer = 0.0f;        // 次のつぶを出すまでの時間をためる

	std::vector<Particle> particles;                // 流れているつぶ
	DirectX::SimpleMath::Color bigColor = {1,1,1,1};    // 大きな 1 つの色（紙吹雪のとき）

	Texture2D * rainTex = nullptr;      // しずく（effect_rain.png）
	Texture2D * speedTex = nullptr;     // 矢印（effect_speed.png）
	Texture2D * squareTex = nullptr;    // 紙吹雪の四角（Item_01.png。白いので、色をかけて使う）
	Texture2D * whiteTex = nullptr;     // 画面を覆う板・暗くする板

	std::mt19937 rng;                   // 乱数

	float Random( float min,float max );            // min 〜 max の乱数
	Texture2D * GetTexture( ) const;                // 使ったアイテムのつぶの画像
	float GetAspect( ) const;                       // その画像の 高さ ÷ 幅
	void SpawnParticle( );                          // つぶを 1 つ出す
	void GetBigPath( float & startY,float & endY,float & swapY,float & width ) const;    // 大きな 1 つの通り道（始まり・終わり・隠れるときの Y）と幅
	float GetSwapTime( ) const;                     // 画面が隠れる時刻（秒）
	DirectX::SimpleMath::Color GetCoverColor( ) const;      // 画面を覆う色

	public:
	void Init( );       // 画像を読み込む
	void Uninit( );     // 画像を片付ける

	void Start( ITEM usedItem );        // 演出を始める（ズームアウトが終わったとき）
	void Update( );                     // 毎フレーム呼ぶ

	bool IsPlaying( ) const { return playing; }     // 演出の途中か
	bool TakeSwap( );                               // 画面が隠れた瞬間だけ true（受け取ったら false に戻る）
	ITEM GetItem( ) const { return item; }          // 使ったアイテム

	void Draw( );                                                   // 画面の部品として描く（バーより手前）
	void DrawTint( bool hasEmotion,EmotionType emotion ) const;     // 感情に合わせて画面に色を重ねる（にっこりは明るく・しょんぼりは暗く・せっかちは赤く。ゲームの画面の上、バーの下）
};
