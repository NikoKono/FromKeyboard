#include "C_InventoryBar.h"     // このクラスの宣言
#include "C_Inventory.h"        // 個数を読む
#include "C_Item.h"             // アイテムの名前
#include "C_ItemIcons.h"        // アイテムのアイコン
#include "C_TextRenderer.h"     // 文字の描画
#include "Texture2D.h"          // 白い画像
#include "C_GameTime.h"         // 1 フレームの時間
#include "input.h"              // キー入力
#include "sound.h"              // 効果音
#include <string>               // std::to_string

using namespace DirectX::SimpleMath;

const int C_InventoryBar::TOGGLE_KEY = VK_OEM_5;      // ¥ キー（日本語キーボードで、Shift と押すと ｜ が出るキー。ステージのキーには使っていない）

namespace
{
	// 奥行き（小さいほど手前。セリフのウィンドウより手前、ポーズメニュー（-5）より奥）
	const float Z_BAR = -4.0f;          // バーの塗り
	const float Z_SLOT = -4.2f;         // スロットの塗り・アイコン
	const float Z_FRAME = -4.4f;        // 枠線・選んでいる枠
	const float Z_TEXT = -4.6f;         // 文字

	// 大きさ・位置（画面は 1280 × 720。中心が 0、上が +）
	const float SCREEN_TOP = 360.0f;    // 画面の上端の Y
	const float BAR_W = 760.0f;         // バーの横幅
	const float BAR_H = 170.0f;         // バーの高さ（下にスライム（カーソル）が乗る場所をとっている）
	const float BAR_MARGIN = 12.0f;     // 下りきったときの、画面の上端との隙間
	const float SLOT_W = 180.0f;        // スロットの横幅
	const float SLOT_H = 90.0f;         // スロットの高さ
	const float SLOT_Y = 15.0f;         // スロットの中心の、バーの中心からの高さ
	const float SLOT_SPACING = 220.0f;  // スロットの中心どうしの間隔
	const float ICON_SIZE = 46.0f;      // アイコンを収める四角の一辺（画像の縦横の比は保つ）
	const float ICON_Y = 35.0f;         // アイコンの中心の、バーの中心からの高さ
	const float NAME_Y = -10.0f;        // 名前の中心の、バーの中心からの高さ
	const float CURSOR_Y = -52.0f;      // カーソル（スライム）の中心の、バーの中心からの高さ（スロットのすぐ下）

	const float WIPE_TIME = 0.25f;      // ワイプにかける時間（秒）

	// 右上の目印（｜）。世界観に合わせて配線の画像にする予定（段階 7）。今は線と四角
	const float MARK_X = 610.0f;        // 線の X
	const float MARK_LENGTH = 60.0f;    // 線の長さ
	const float MARK_WIDTH = 4.0f;      // 線の太さ
	const float MARK_KNOB = 14.0f;      // 線の先の四角の大きさ

	const Color COLOR_BAR( 0.0f,0.0f,0.0f,0.85f );        // バーの塗り
	const Color COLOR_LINE( 1.0f,1.0f,1.0f,1.0f );        // 枠線
	const Color COLOR_SLOT( 1.0f,1.0f,1.0f,0.12f );       // スロットの塗り
	const Color COLOR_SLOT_SELECT( 1.0f,1.0f,1.0f,0.32f );    // 選んでいるスロットの塗り（少し明るくする）

	// 文字の画像は上側に余白があり、そのまま中心に置くと少し上に見えるので、そのぶん下げて置く（ポーズメニューと同じ）
	const float TEXT_DROP = 6.0f;

	// 文字を作る（ポーズメニューの MakeText と同じ作り方）
	C_TextRenderer * MakeText( int fontSize,const std::string & text )
	{
		C_TextRenderer * t = new C_TextRenderer( );     // 作る
		t->Init( );                                     // 初期化
		t->SetFontSize( fontSize );                     // 大きさ
		t->SetFontColor( 1.0f,1.0f,1.0f );              // 白
		t->SetText( text );                             // 文字の絵を作る
		return t;
	}

	// 文字を片付ける
	void ReleaseText( C_TextRenderer *& t )
	{
		// 作ってあれば
		if(t != nullptr)
		{
			t->Uninit( );       // 文字の画像を解放
			delete t;           // 消す
			t = nullptr;        // 消したことが分かるように
		}
	}
}

// =============================================================================================================================================
// 部品を作り、並べるアイテムを決める
// 最初の個数が 0 のアイテムは並べない（例：紙吹雪 2・雨雲 1・目覚まし 0 なら、紙吹雪と雨雲だけ）
// すべて 0 ならスロットは空になり、IsShown が false になる（バーも右上の目印も出さない）
// =============================================================================================================================================
void C_InventoryBar::Init( const C_Inventory & inventory )
{
	whiteTex = new Texture2D( );                                    // 白い画像
	whiteTex->SetTexture( "assets/texture/Common/White.png" );      // 読み込む
	whiteTex->Init( );                                              // 初期化

	messageText = MakeText( 22," " );       // 使えなかった理由（最初は空白。空の文字だと絵が作れないことがあるため）
	hasMessage = false;                     // まだ出さない

	ReleaseSlots( );        // 前のステージのスロットが残っていれば片付ける

	// アイテムの種類の数だけ
	for(int i = 0; i < ITEM_KIND_COUNT; i++)
	{
		ITEM item = static_cast<ITEM>(i);       // このアイテム

		// 最初の個数が 0 なら
		if(inventory.GetInitialCount( item ) <= 0)
		{
			continue;       // 並べない
		}

		Slot slot;                                                  // 1 つ分
		slot.item = item;                                           // どのアイテムか
		slot.nameText = MakeText( 22,C_Item::GetName( item ) );     // 名前
		slot.shownCount = inventory.GetCount( item );               // 今の個数
		slot.countText = MakeText( 20,"×" + std::to_string( slot.shownCount ) );     // 個数の文字
		slots.push_back( slot );                                    // 並べる
	}

	phase = Phase::CLOSED;      // 閉じた状態から始める
	cursor = 0;                 // 先頭を選んでおく
}

// =============================================================================================================================================
// 部品を片付ける
// =============================================================================================================================================
void C_InventoryBar::Uninit( )
{
	ReleaseSlots( );                // スロットの文字
	ReleaseText( messageText );     // 理由の文字

	// 白い画像を作ってあれば
	if(whiteTex != nullptr)
	{
		whiteTex->Uninit( );    // 解放
		delete whiteTex;        // 消す
		whiteTex = nullptr;     // 消したことが分かるように
	}
}

// =============================================================================================================================================
// スロットの文字を片付けて、スロットを空にする
// =============================================================================================================================================
void C_InventoryBar::ReleaseSlots( )
{
	// スロットの数だけ
	for(Slot & slot : slots)
	{
		ReleaseText( slot.nameText );       // 名前
		ReleaseText( slot.countText );      // 個数
	}
	slots.clear( );     // 空にする
}

// =============================================================================================================================================
// 開き始める（上から下りてくる）
// 開いてよい場面か（移動中でないか など）は、ゲームシーンが確かめてから呼ぶ
// =============================================================================================================================================
void C_InventoryBar::Open( const C_Inventory & inventory )
{
	// 並べるアイテムが無いか、もう開いていれば
	if(slots.empty( ) || phase != Phase::CLOSED)
	{
		return;     // 何もしない
	}

	phase = Phase::OPENING;         // 下りてくる途中にする
	wipeTimer = 0.0f;               // ワイプの時間を最初から
	cursor = 0;                     // 先頭を選んでおく
	SetMessage( nullptr );          // 前の理由は消す
	RefreshCountTexts( inventory ); // 個数の文字を今の個数に合わせる
	g_Sound.Play( SOUND_LABEL_SE017 );      // SE：開く（ポーズメニューを開く音と同じ）
}

// =============================================================================================================================================
// 閉じ始める（上へ戻っていく）
// =============================================================================================================================================
void C_InventoryBar::Close( )
{
	// 開ききっていなければ（ワイプの途中・閉じているとき）
	if(phase != Phase::OPEN)
	{
		return;     // 何もしない
	}

	phase = Phase::CLOSING;     // 戻っていく途中にする
	wipeTimer = 0.0f;           // ワイプの時間を最初から
}

// =============================================================================================================================================
// 毎フレーム呼ぶ
// ｜ワイプの途中：時間を進めるだけ（操作は効かない）
// ｜開いている　：acceptInput が true なら、¥ で「やめたい」、左右で選ぶ、Enter で「使いたい」を返す
// ｜　　　　　　　（スライムがバーに吸い込まれている途中は、ゲームシーンが false を渡して操作を止める）
// 閉じるかどうか・使ってよいかの判断と、本当に使うのはゲームシーン（戻り値を見て、Close や TryUseItem を呼ぶ）
// =============================================================================================================================================
C_InventoryBar::Result C_InventoryBar::Update( const C_Inventory & inventory,bool acceptInput )
{
	// 段階で分ける
	switch(phase)
	{
		// 下りてくる途中なら
		case Phase::OPENING:
			wipeTimer += C_GameTime::RealDelta( );      // 時間を進める（ゲームの速さの設定に関係なく、同じ時間で下りる）
			// 下りきったら
			if(wipeTimer >= WIPE_TIME)
			{
				phase = Phase::OPEN;        // 操作を受け付ける
			}
			return Result::NONE;

		// 戻っていく途中なら
		case Phase::CLOSING:
			wipeTimer += C_GameTime::RealDelta( );      // 時間を進める
			// 戻りきったら
			if(wipeTimer >= WIPE_TIME)
			{
				phase = Phase::CLOSED;      // 閉じた
				SetMessage( nullptr );      // 理由は消す
			}
			return Result::NONE;

		// 開いているなら
		case Phase::OPEN:
			RefreshCountTexts( inventory );     // 個数が変わっていれば文字を作り直す

			// 操作を受け付けないなら（スライムが吸い込まれている途中）
			if(!acceptInput)
			{
				return Result::NONE;        // 何もしない
			}

			// ¥ が押されたら（使わずにやめる）
			if(Input::GetKeyTrigger( TOGGLE_KEY ))
			{
				g_Sound.Play( SOUND_LABEL_SE001 );      // SE：戻る
				return Result::CANCEL_REQUESTED;        // やめたいことを知らせる（閉じるのはゲームシーン。スライムを戻す演出と一緒に始めるため）
			}

			// 左が押されて、左端でなければ（端で止まる。スライムが歩いて選ぶので、反対の端へは飛ばない）
			if(input.IsTriggered( InputAction::Left ) && cursor > 0)
			{
				cursor--;                               // 1 つ左へ
				SetMessage( nullptr );                  // 前の理由は消す
				g_Sound.Play( SOUND_LABEL_SE011 );      // SE：選択
			}

			// 右が押されて、右端でなければ
			if(input.IsTriggered( InputAction::Right ) && cursor < static_cast<int>(slots.size( )) - 1)
			{
				cursor++;                               // 1 つ右へ
				SetMessage( nullptr );                  // 前の理由は消す
				g_Sound.Play( SOUND_LABEL_SE011 );      // SE：選択
			}

			// Enter が押されたら
			if(input.IsTriggered( InputAction::Decide ))
			{
				g_Sound.Play( SOUND_LABEL_SE012 );      // SE：決定
				return Result::USE_REQUESTED;           // 使いたいことを知らせる（使えるかはゲームシーンが決める）
			}
			return Result::NONE;

		// 閉じているなら
		default:
			return Result::NONE;        // 何もしない
	}
}

// =============================================================================================================================================
// 選んでいるアイテムを返す
// =============================================================================================================================================
ITEM C_InventoryBar::GetSelectedItem( ) const
{
	// スロットが無ければ（このステージではバーを使わない）
	if(slots.empty( ))
	{
		return CONFETTI;        // ここには来ない（バーを使わないステージでは開かないため）
	}
	return slots[cursor].item;  // 選んでいるスロットのアイテム
}

// =============================================================================================================================================
// 使えなかった理由などを出す（nullptr で消す）
// =============================================================================================================================================
void C_InventoryBar::SetMessage( const char * text )
{
	// 消すなら
	if(text == nullptr)
	{
		hasMessage = false;     // 出さない
		return;
	}

	messageText->SetText( text );   // 文字の絵を作り直す
	hasMessage = true;              // 出す
}

// =============================================================================================================================================
// 個数の文字を、今の個数に合わせる
// 文字の絵を作り直すのは重いので、数が変わったときだけ作り直す
// =============================================================================================================================================
void C_InventoryBar::RefreshCountTexts( const C_Inventory & inventory )
{
	// スロットの数だけ
	for(Slot & slot : slots)
	{
		int now = inventory.GetCount( slot.item );     // 今の個数

		// 文字に書いてある数と違えば
		if(now != slot.shownCount)
		{
			slot.shownCount = now;                                      // 覚えておく
			slot.countText->SetText( "×" + std::to_string( now ) );    // 作り直す
		}
	}
}

// =============================================================================================================================================
// バーがどれだけ下りているかを返す（0：画面の上に隠れている 〜 1：下りきった）
// はじめは速く、最後はゆっくり止まるようにする（1 −（1 − 進み具合）²）
// =============================================================================================================================================
float C_InventoryBar::GetOpenRate( ) const
{
	float t = wipeTimer / WIPE_TIME;            // ワイプの進み具合（0 〜 1）
	// 1 を超えていれば
	if(t > 1.0f)
	{
		t = 1.0f;       // 1 で止める
	}

	float eased = 1.0f - (1.0f - t) * (1.0f - t);   // 最後をゆっくりにする

	// 段階で分ける
	switch(phase)
	{
		// 下りてくる途中なら
		case Phase::OPENING: return eased;              // 0 → 1
		// 開いているなら
		case Phase::OPEN:    return 1.0f;               // 下りきっている
		// 戻っていく途中なら
		case Phase::CLOSING: return 1.0f - eased;       // 1 → 0
		// 閉じているなら
		default:             return 0.0f;               // 隠れている
	}
}

// =============================================================================================================================================
// バーの今の中心の Y 座標を返す（ワイプの途中は、下りている割合に合わせた高さ）
// =============================================================================================================================================
float C_InventoryBar::GetBarY( ) const
{
	float hiddenY = SCREEN_TOP + BAR_H * 0.5f;                  // 隠れているときの中心（画面の上端のすぐ外）
	float openY = SCREEN_TOP - BAR_MARGIN - BAR_H * 0.5f;       // 下りきったときの中心
	return hiddenY + (openY - hiddenY) * GetOpenRate( );        // 今の中心（下りている割合で、2 つの間をとる）
}

// =============================================================================================================================================
// カーソル（スライム）を置く位置を返す（選んでいるスロットのすぐ下）
// 画面の部品の座標（カメラが等倍・中央のときは、ゲームの画面の座標と同じ）
// スライムを描くのはこのクラスではなく、アイテムの演出（C_ItemPresentation）がこの位置に向かって動かす
// =============================================================================================================================================
Vector3 C_InventoryBar::GetCursorPos( ) const
{
	return {GetSlotX( cursor ),GetBarY( ) + CURSOR_Y,0.0f};    // 選んでいるスロットの X、スロットの下の Y
}

// =============================================================================================================================================
// そのスロットの中心の X 座標を返す（スロットの数に関係なく、まん中にそろえる）
// 例：2 つなら -110・110、3 つなら -220・0・220
// =============================================================================================================================================
float C_InventoryBar::GetSlotX( int index ) const
{
	float center = (static_cast<float>(slots.size( )) - 1.0f) * 0.5f;     // まん中の番号（2 つなら 0.5）
	return (static_cast<float>(index) - center) * SLOT_SPACING;           // まん中からの距離 × 間隔
}

// =============================================================================================================================================
// 画面の部品として描く
// ｜右上の目印（｜）は、このステージでバーを使うならいつも描く
// ｜バーは、閉じきっていなければ描く（ワイプの途中は、下りている割合に合わせた高さに描く）
// =============================================================================================================================================
void C_InventoryBar::Draw( const C_ItemIcons & icons )
{
	// このステージでバーを使わなければ
	if(!IsShown( ))
	{
		return;     // 何も描かない
	}

	// ---------- 右上の目印（ブラインドの紐のように、画面の上端から下がっている） ----------
	DrawRect( {MARK_X,SCREEN_TOP - MARK_LENGTH * 0.5f,Z_BAR},MARK_WIDTH,MARK_LENGTH,COLOR_LINE );       // 線
	DrawRect( {MARK_X,SCREEN_TOP - MARK_LENGTH,Z_BAR},MARK_KNOB,MARK_KNOB,COLOR_LINE );                 // 先の四角

	// 閉じきっていれば
	if(phase == Phase::CLOSED)
	{
		return;     // バーは描かない
	}

	// ---------- バー ----------
	float barY = GetBarY( );        // 今の中心（ワイプの途中は、下りている割合に合わせた高さ）

	DrawRect( {0.0f,barY,Z_BAR},BAR_W,BAR_H,COLOR_BAR );                 // 塗り
	DrawFrame( {0.0f,barY,Z_FRAME},BAR_W,BAR_H,3.0f,COLOR_LINE );        // 枠線

	// スロットの数だけ（先に塗りとアイコンを全部描く）
	// 文字の板は透明な所も奥行きを書くので、文字の後に隣のスロットを塗ると、文字の板と重なった所だけ塗られずに欠ける
	for(int i = 0; i < static_cast<int>(slots.size( )); i++)
	{
		const Slot & slot = slots[i];       // このスロット
		float x = GetSlotX( i );            // 中心の X
		bool isEmpty = slot.shownCount <= 0;            // 使い切ったか

		// 選んでいるスロットは少し明るく塗る（カーソルのスライムは、アイテムの演出がこのスロットの下に描く）
		DrawRect( {x,barY + SLOT_Y,Z_SLOT},SLOT_W,SLOT_H,(i == cursor) ? COLOR_SLOT_SELECT : COLOR_SLOT );     // スロットの塗り

		Color iconColor = isEmpty ? Color( 0.4f,0.4f,0.4f,1.0f ) : Color( 1.0f,1.0f,1.0f,1.0f );    // 使い切っていれば暗くする（画像の色に、この色をかける）
		icons.Draw( slot.item,{x,barY + ICON_Y,Z_SLOT - 0.05f},ICON_SIZE,iconColor );             // アイコン
	}

	// スロットの数だけ（文字は最後にまとめて描く）
	for(int i = 0; i < static_cast<int>(slots.size( )); i++)
	{
		Slot & slot = slots[i];             // このスロット
		float x = GetSlotX( i );            // 中心の X
		bool isEmpty = slot.shownCount <= 0;            // 使い切ったか
		float alpha = isEmpty ? 0.35f : 1.0f;           // 使い切ったら暗くする

		slot.nameText->pos = {x,barY + NAME_Y - TEXT_DROP,Z_TEXT};                  // 名前はアイコンの下
		slot.nameText->color = {1,1,1,alpha};                                       // 使い切ったら暗く
		slot.nameText->Draw( );                                                     // 描く

		slot.countText->pos = {x + SLOT_W * 0.5f + 10.0f,barY + NAME_Y - TEXT_DROP,Z_TEXT};               // 個数は名前と同じ行の、スロットの右端（アイコンに重ねると、白いアイコンの上で読めない）
		slot.countText->color = {1,1,1,alpha};                                                            // 使い切ったら暗く
		slot.countText->Draw( );                                                                          // 描く
	}

	// 理由を出すなら
	if(hasMessage)
	{
		float messageY = barY - BAR_H * 0.5f - 26.0f;                               // バーのすぐ下
		DrawRect( {0.0f,messageY,Z_BAR},BAR_W,40.0f,COLOR_BAR );                    // 明るい背景でも読めるように、黒い帯を敷く
		messageText->pos = {0.0f,messageY - TEXT_DROP,Z_TEXT};                      // 帯のまん中
		messageText->color = {1,1,1,1};                                             // はっきり見せる
		messageText->Draw( );                                                       // 描く
	}
}

// =============================================================================================================================================
// 四角を塗る（ポーズメニューの DrawRect と同じ）
// =============================================================================================================================================
void C_InventoryBar::DrawRect( const Vector3 & center,float w,float h,const Color & color )
{
	whiteTex->SetUV( 0.0f,0.0f,1.0f,1.0f );                     // 画像の全体を使う
	whiteTex->Draw( center,{0,0,0},{w,h,1.0f},color );          // 色をかけて描く
}

// =============================================================================================================================================
// 四角の枠線を描く（上下左右の 4 本の細い四角。ポーズメニューの DrawFrame と同じ）
// =============================================================================================================================================
void C_InventoryBar::DrawFrame( const Vector3 & center,float w,float h,float thickness,const Color & color )
{
	const float hw = w * 0.5f;      // 横幅の半分
	const float hh = h * 0.5f;      // 高さの半分
	DrawRect( {center.x,center.y + hh - thickness * 0.5f,center.z},w,thickness,color );     // 上
	DrawRect( {center.x,center.y - hh + thickness * 0.5f,center.z},w,thickness,color );     // 下
	DrawRect( {center.x - hw + thickness * 0.5f,center.y,center.z},thickness,h,color );     // 左
	DrawRect( {center.x + hw - thickness * 0.5f,center.y,center.z},thickness,h,color );     // 右
}
