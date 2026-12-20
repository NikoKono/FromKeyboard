#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "SimpleMath.h"         // Vector3
#include "ItemType.h"           // アイテムの種類（ITEM）

class C_ItemIcons;             // アイテムのアイコン（描くときに受け取る）

// =============================================================================================================================================
// C_ItemPresentation
// アイテムを使うときの演出（ゲームシーンがメンバとして持つ。ふれあいシーンでも使い回せるように、キーやクリアタイムには頼らない）
//
// 流れ（どこから使ったかで、始まる場所が変わる）
// ｜画面上部のバーから（StartFromInventory）
// ｜　吸い込み → 選ぶ（スライムがカーソルになる）→ 元の位置に戻る → ズームイン → 見せびらかし → アイテムが上へ消える → ズームアウト
// ｜　選ぶところで Cancel されたら、元の位置に戻って終わり（アイテムは使わない）
// ｜デバッグモードから（StartFromDebug）
// ｜　ズームイン → 見せびらかし → アイテムが上へ消える → ズームアウト（吸い込み・選ぶ・戻るは無い）
//
// 状態と出来事を分けている（C_StageIntro と同じ）
// ｜IsPlaying    … 演出の途中か（途中の間は毎フレーム true。クリアタイムを止める・操作を止めるのに使う）
// ｜TakeFinished … アイテムを使った演出が終わった瞬間だけ 1 回 true（受け取ったら false に戻る。スライムの感情を変えるのに使う）
//
// このクラスのやること
// ｜スライムを描く位置を決める（画面の部品の手前に描く間は IsSlimeInUi が true。描くのはゲームシーン）
// ｜カメラの位置と倍率を決める（ApplyCamera）
// ｜見せびらかしているアイテムを描く（DrawWorld。画像は C_GameScene が持つ C_ItemIcons を借りる）
//
// やらないこと
// ｜アイテムを使えるかの判断と、個数を減らすこと（ゲームシーンの TryUseItem）
// ｜スライムの感情を変えること（TakeFinished を受け取ったゲームシーンが変える）
// ｜画面端の演出（紙吹雪が降るなど）と、感情の色を重ねること（段階 7 で作る）
// =============================================================================================================================================
class C_ItemPresentation
{
	private:
	// 演出の段階
	enum class Phase
	{
		NONE,           // 何もしていない
		SUCK,           // スライムがバーに吸い込まれている
		SELECT,         // スライムがカーソルになって、アイテムを選んでいる（クリアタイムは進む）
		THROW_BACK,     // スライムがバーから投げ出されて、元の位置に戻っている
		ZOOM_IN,        // カメラがスライムに寄っている
		SHOW_OFF,       // スライムがアイテムを頭の上に掲げて見せびらかしている
		ITEM_UP,        // アイテムが上へ滑って消えていく
		ZOOM_OUT,       // カメラが元に戻っている
	};

	Phase phase = Phase::NONE;          // 今の段階
	float timer = 0.0f;                 // 今の段階が始まってからの時間（秒）

	ITEM item = CONFETTI;               // 使ったアイテム
	bool hasItem = false;               // アイテムを使ったか（Cancel でやめたときは false。戻ったら終わる）
	bool finished = false;              // アイテムを使った演出が終わったか（TakeFinished で受け取ると false に戻る）

	DirectX::SimpleMath::Vector3 homePos = {0,0,0};     // スライムの元の位置（立っていたキー）
	DirectX::SimpleMath::Vector3 slimePos = {0,0,0};    // スライムを描く位置（吸い込み・選ぶ・戻る の間）
	DirectX::SimpleMath::Vector3 throwStart = {0,0,0};  // 投げ出されたときの位置

	DirectX::SimpleMath::Vector3 cameraOffset = {0,0,0};    // カメラの位置（0,0,0 が全体の表示）
	float cameraZoom = 1.0f;                                // ズームの倍率（1.0 が等倍）

	void ChangePhase( Phase next );     // 段階を変えて、時間を 0 に戻す

	public:
	void Init( );       // 状態を最初に戻す
	void Uninit( );     // 片付ける（今は片付ける部品が無い）

	void StartFromInventory( const DirectX::SimpleMath::Vector3 & slimeHome );     // バーから使うとき：吸い込みから始める
	void StartFromDebug( ITEM usedItem,const DirectX::SimpleMath::Vector3 & slimeHome );   // デバッグモードから使うとき：ズームインから始める
	void Decide( ITEM usedItem );       // 選ぶところで、アイテムを使うと決まった（元の位置に戻ってから、見せびらかしへ）
	void Cancel( );                     // 選ぶところで、やめた（元の位置に戻って終わり）

	void Update( const DirectX::SimpleMath::Vector3 & cursorPos );     // 毎フレーム呼ぶ（cursorPos：バーのカーソルの位置。吸い込み・選ぶ の間、スライムが向かう先）

	bool IsActive( ) const { return phase != Phase::NONE; }                             // 演出の途中か（選んでいる間も含む）
	bool IsPlaying( ) const { return phase != Phase::NONE && phase != Phase::SELECT; }  // 演出が動いている途中か（選んでいる間は含まない。クリアタイムを止める）
	bool IsSelecting( ) const { return phase == Phase::SELECT; }                        // スライムがカーソルになって、選んでいる途中か
	bool TakeFinished( );                                                               // アイテムを使った演出が終わった瞬間だけ true（受け取ったら false に戻る）
	ITEM GetItem( ) const { return item; }                                              // 使ったアイテム

	bool IsSlimeInUi( ) const;          // スライムを画面の部品（バー）の手前に描く段階か（吸い込み・選ぶ・戻る）
	DirectX::SimpleMath::Vector3 GetSlimePos( ) const;                                 // そのときにスライムを描く位置（奥行きはバーより手前）

	void ApplyCamera( ) const;          // ゲームの画面を描く前に呼ぶ（スライムへのズーム）
	void DrawWorld( const C_ItemIcons & icons ) const;     // ゲームの画面の中に描く（見せびらかすアイテム）
};
