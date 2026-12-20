#pragma once                    // このヘッダーを 1 回だけ読み込む
#include <vector>               // std::vector（バーに並べるアイテムの一覧）
#include "SimpleMath.h"         // Vector3・Color
#include "ItemType.h"           // アイテムの種類（ITEM・ITEM_KIND_COUNT）
#include "C_InputActions.h"     // 左右・決定のキー

class Texture2D;
class C_TextRenderer;
class C_Inventory;
class C_ItemIcons;             // アイテムのアイコン（描くときに受け取る）

// =============================================================================================================================================
// C_InventoryBar
// 画面上部のアイテムのバー（ゲームシーンで使う）
//
// このクラスのやること
// ｜右上に、バーを開く目印（｜）を描く
// ｜Open で、バーが画面上部からワイプで下りてくる。Close で、上へ戻っていく
// ｜左右キーで、選んでいるアイテム（カーソル）を動かす
// ｜Enter で「このアイテムを使いたい」、¥ キーで「やめたい」とゲームシーンに知らせる（Update の戻り値）
//
// やらないこと
// ｜開いてよい場面かの判断（ゲームシーンが確かめてから Open を呼ぶ）
// ｜閉じること（ゲームシーンが、スライムを戻す演出と一緒に Close を呼ぶ）
// ｜アイテムを本当に使うこと（ゲームシーンの TryUseItem が行う。このクラスは個数を読むだけ）
//
// カーソルの考え方（タイトルの C_TitleMenu と C_Frame の分け方と同じ）
// ｜「何番目を選んでいるか」（cursor）と「そこに何を描くか」を分けている
// ｜このクラスは、カーソルを置く位置（GetCursorPos）を返すだけ。そこにスライムを描くのは、アイテムの演出（C_ItemPresentation）
// =============================================================================================================================================
class C_InventoryBar
{
	public:
	// Update の結果
	enum class Result
	{
		NONE,               // 何もなし
		USE_REQUESTED,      // Enter が押された（GetSelectedItem のアイテムを使いたい）
		CANCEL_REQUESTED,   // ¥ が押された（使わずにやめたい）
	};

	private:
	// バーの段階
	enum class Phase
	{
		CLOSED,     // 閉じている（右上の目印だけ）
		OPENING,    // 上から下りてきている途中（操作は効かない）
		OPEN,       // 開いている（左右・Enter・¥ が効く）
		CLOSING,    // 上へ戻っている途中（操作は効かない）
	};

	// バーに並べる 1 つ分
	struct Slot
	{
		ITEM item;                          // どのアイテムか
		C_TextRenderer * nameText;          // 名前の文字
		C_TextRenderer * countText;         // 個数の文字（×2 など）
		int shownCount;                     // 個数の文字に今書いてある数（変わったときだけ文字を作り直す）
	};

	Phase phase = Phase::CLOSED;            // 今の段階
	float wipeTimer = 0.0f;                 // ワイプが始まってからの時間（秒）
	int cursor = 0;                         // 何番目のスロットを選んでいるか
	std::vector<Slot> slots;                // 並べるアイテム（最初の個数が 0 のアイテムは入れない）

	C_InputActions input = C_InputActions::MakeMenuDefaults( );    // 左右・決定のキー

	Texture2D * whiteTex = nullptr;         // 四角を塗るための白い画像
	C_TextRenderer * messageText = nullptr; // 使えなかった理由などの文字
	bool hasMessage = false;                // 文字を出すか

	float GetOpenRate( ) const;             // バーがどれだけ下りているか（0：隠れている 〜 1：下りきった）
	float GetBarY( ) const;                 // バーの今の中心の Y 座標
	float GetSlotX( int index ) const;      // そのスロットの中心の X 座標
	void RefreshCountTexts( const C_Inventory & inventory );   // 個数の文字を、今の個数に合わせる
	void DrawRect( const DirectX::SimpleMath::Vector3 & center,float w,float h,const DirectX::SimpleMath::Color & color );     // 四角を塗る
	void DrawFrame( const DirectX::SimpleMath::Vector3 & center,float w,float h,float thickness,const DirectX::SimpleMath::Color & color );    // 四角の枠線を描く
	void ReleaseSlots( );                   // スロットの文字を片付ける

	public:
	static const int TOGGLE_KEY;            // 開く / 閉じるのキー（¥ キー）

	void Init( const C_Inventory & inventory );     // 部品を作り、並べるアイテムを決める（ステージの最初の個数から）
	void Uninit( );                                 // 部品を片付ける

	bool IsShown( ) const { return !slots.empty( ); }         // このステージでバーを使うか（最初の個数がすべて 0 なら使わない）
	bool IsActive( ) const { return phase != Phase::CLOSED; } // 閉じきっていないか（開いている・ワイプの途中）
	bool IsWiping( ) const { return phase == Phase::OPENING || phase == Phase::CLOSING; }  // ワイプの途中か（クリアタイムを止める）

	void Open( const C_Inventory & inventory );     // 開き始める（開いてよいかはゲームシーンが確かめてから呼ぶ）
	void Close( );                                  // 閉じ始める
	Result Update( const C_Inventory & inventory,bool acceptInput );   // 毎フレーム呼ぶ（ワイプを進め、開いていて acceptInput が true なら操作を受け付ける）
	void Draw( const C_ItemIcons & icons );// 画面の部品として描く（アイコンは C_GameScene が持つものを借りる）

	ITEM GetSelectedItem( ) const;                  // 選んでいるアイテム
	DirectX::SimpleMath::Vector3 GetCursorPos( ) const;    // カーソル（スライム）を置く位置（選んでいるスロットのすぐ下）
	void SetMessage( const char * text );           // 使えなかった理由などを出す（nullptr で消す）
};
