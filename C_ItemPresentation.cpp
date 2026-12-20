#include "C_ItemPresentation.h"     // このクラスの宣言
#include "C_GameTime.h"             // 1 フレームの時間
#include "Camera.h"                 // カメラ（ズーム）
#include "C_ItemIcons.h"            // アイテムのアイコン（頭の上に出す）
#include <cmath>                    // sinf（山なり）

using namespace DirectX::SimpleMath;

namespace
{
	// 段階ごとの長さ（秒）
	const float SUCK_TIME = 0.45f;          // 吸い込み
	const float THROW_TIME = 0.5f;          // 元の位置に戻る
	const float ZOOM_IN_TIME = 0.6f;        // ズームイン
	const float SHOW_OFF_TIME = 1.2f;       // 見せびらかし
	const float ITEM_UP_TIME = 0.45f;       // アイテムが上へ消える
	const float ZOOM_OUT_TIME = 0.6f;       // ズームアウト

	const float ZOOM_IN = 2.0f;             // 寄ったときのズームの倍率（リザルトと同じ）
	const float THROW_HEIGHT = 120.0f;      // 戻るときの山の高さ
	const float FOLLOW_SPEED = 15.0f;       // 選んでいる間、スライムがカーソルに追いつく速さ（大きいほどすぐ追いつく）

	const float Z_SLIME_UI = -4.9f;         // 画面の部品の手前に描くときのスライムの奥行き（バーより手前、ポーズメニュー（-5）より奥）
	const float Z_ITEM = -1.5f;             // 見せびらかすアイテムの奥行き（スライムより手前）

	const float ITEM_SIZE = 40.0f;          // 見せびらかすアイテム（今は仮の四角）の大きさ
	const float ITEM_HEAD_Y = 55.0f;        // アイテムを掲げる高さ（スライムの中心から）
	const float ITEM_UP_DISTANCE = 220.0f;  // アイテムが上へ滑っていく距離

	// はじめと終わりをゆっくりにする（0 〜 1 を受け取り、0 〜 1 を返す。リザルトの Smooth と同じ）
	float Smooth( float t )
	{
		// 0 より小さければ
		if(t < 0.0f)
		{
			t = 0.0f;       // 0 で止める
		}
		// 1 より大きければ
		if(t > 1.0f)
		{
			t = 1.0f;       // 1 で止める
		}
		return t * t * (3.0f - 2.0f * t);      // ゆっくり → 速く → ゆっくり
	}
}

// =============================================================================================================================================
// 状態を最初に戻す（画像は持たない。アイテムの画像は C_ItemIcons が持つ）
// =============================================================================================================================================
void C_ItemPresentation::Init( )
{
	phase = Phase::NONE;        // 何もしていない状態から始める
	finished = false;           // 終わった出来事も無し
	cameraOffset = {0,0,0};     // カメラは全体の表示
	cameraZoom = 1.0f;          // 等倍
}

// =============================================================================================================================================
// 片付ける
// 今は new した部品が無いので、何もしない（ゲームシーンの Init・Uninit と対にして呼べるように残している）
// =============================================================================================================================================
void C_ItemPresentation::Uninit( )
{
}

// =============================================================================================================================================
// 段階を変えて、時間を 0 に戻す
// =============================================================================================================================================
void C_ItemPresentation::ChangePhase( Phase next )
{
	phase = next;       // 次の段階へ
	timer = 0.0f;       // 時間を最初から
}

// =============================================================================================================================================
// バーから使うとき：吸い込みから始める
// slimeHome … スライムが今立っている位置（戻るときの行き先にもなる）
// =============================================================================================================================================
void C_ItemPresentation::StartFromInventory( const Vector3 & slimeHome )
{
	homePos = slimeHome;            // 元の位置を覚えておく
	slimePos = slimeHome;           // 元の位置から吸い込まれ始める
	hasItem = false;                // まだ使っていない
	finished = false;               // 前の出来事は消す
	ChangePhase( Phase::SUCK );     // 吸い込みから
}

// =============================================================================================================================================
// デバッグモードから使うとき：ズームインから始める（吸い込み・選ぶ・戻るは無い）
// =============================================================================================================================================
void C_ItemPresentation::StartFromDebug( ITEM usedItem,const Vector3 & slimeHome )
{
	homePos = slimeHome;            // スライムの位置（ズームの行き先）
	slimePos = slimeHome;           // スライムはそのまま
	item = usedItem;                // 使ったアイテム
	hasItem = true;                 // 使った
	finished = false;               // 前の出来事は消す
	ChangePhase( Phase::ZOOM_IN );  // ズームインから
}

// =============================================================================================================================================
// 選ぶところで、アイテムを使うと決まった
// 個数を減らすのはゲームシーン（TryUseItem）。ここでは「どのアイテムを見せびらかすか」を覚えて、元の位置に戻り始める
// =============================================================================================================================================
void C_ItemPresentation::Decide( ITEM usedItem )
{
	// 選んでいる途中でなければ
	if(phase != Phase::SELECT)
	{
		return;     // 何もしない
	}

	item = usedItem;                    // 使ったアイテム
	hasItem = true;                     // 使った（戻ったら見せびらかしへ）
	throwStart = slimePos;              // 投げ出される位置
	ChangePhase( Phase::THROW_BACK );   // 元の位置に戻る
}

// =============================================================================================================================================
// 選ぶところで、やめた（元の位置に戻って終わり。アイテムは使っていないので、TakeFinished は true にならない）
// =============================================================================================================================================
void C_ItemPresentation::Cancel( )
{
	// 選んでいる途中でなければ
	if(phase != Phase::SELECT)
	{
		return;     // 何もしない
	}

	hasItem = false;                    // 使っていない
	throwStart = slimePos;              // 投げ出される位置
	ChangePhase( Phase::THROW_BACK );   // 元の位置に戻る
}

// =============================================================================================================================================
// 毎フレーム呼ぶ
// 段階ごとに、スライムの位置・カメラ・時間を進め、時間が来たら次の段階へ進める
// cursorPos … バーのカーソルの位置（吸い込み・選ぶ の間、スライムが向かう先。バーのワイプで動くので毎フレーム受け取る）
// =============================================================================================================================================
void C_ItemPresentation::Update( const Vector3 & cursorPos )
{
	// 何もしていなければ
	if(phase == Phase::NONE)
	{
		return;     // 何もしない
	}

	float dt = C_GameTime::RealDelta( );    // 1 フレームの時間（ゲームの速さの設定に関係なく、同じ時間で進める）
	timer += dt;                            // 時間を進める

	// 段階で分ける
	switch(phase)
	{
		// 吸い込まれている途中なら（元の位置 → カーソル）
		case Phase::SUCK:
		{
			float t = Smooth( timer / SUCK_TIME );                  // 進み具合
			slimePos = Vector3::Lerp( homePos,cursorPos,t );         // 2 つの位置の間をとる
			// 吸い込み終わったら
			if(timer >= SUCK_TIME)
			{
				ChangePhase( Phase::SELECT );       // 選ぶ
			}
			break;
		}

		// 選んでいる途中なら（カーソルに追いつくように動く）
		case Phase::SELECT:
		{
			float rate = dt * FOLLOW_SPEED;     // このフレームで、残りの距離のどれだけ進むか
			// 1 を超えていれば（とても重いフレーム）
			if(rate > 1.0f)
			{
				rate = 1.0f;        // 行き過ぎないように 1 で止める
			}
			slimePos = slimePos + (cursorPos - slimePos) * rate;    // 残りの距離の rate 倍だけ近づく
			break;
		}

		// 元の位置に戻っている途中なら（投げ出された位置 → 元の位置。山なりに）
		case Phase::THROW_BACK:
		{
			float t = Smooth( timer / THROW_TIME );                 // 進み具合
			slimePos = Vector3::Lerp( throwStart,homePos,t );        // 2 つの位置の間をとる
			slimePos.y += sinf( t * 3.14159265f ) * THROW_HEIGHT;    // 山なりの高さを足す
			// 戻りきったら
			if(timer >= THROW_TIME)
			{
				slimePos = homePos;     // ぴったり元の位置に

				// アイテムを使っていれば
				if(hasItem)
				{
					ChangePhase( Phase::ZOOM_IN );      // 見せびらかしへ向かう
				}
				// やめていれば
				else
				{
					ChangePhase( Phase::NONE );         // 終わり（使っていないので、TakeFinished は true にしない）
				}
			}
			break;
		}

		// ズームインの途中なら
		case Phase::ZOOM_IN:
		{
			float t = Smooth( timer / ZOOM_IN_TIME );                                   // 進み具合
			cameraOffset = Vector3::Lerp( {0,0,0},{homePos.x,homePos.y,0.0f},t );       // スライムに寄る（x と y だけ動かす）
			cameraZoom = 1.0f + (ZOOM_IN - 1.0f) * t;                                   // 倍率を上げる
			// 寄りきったら
			if(timer >= ZOOM_IN_TIME)
			{
				ChangePhase( Phase::SHOW_OFF );     // 見せびらかし
			}
			break;
		}

		// 見せびらかしている途中なら（カメラは寄ったまま）
		case Phase::SHOW_OFF:
			// 時間が来たら
			if(timer >= SHOW_OFF_TIME)
			{
				ChangePhase( Phase::ITEM_UP );      // アイテムが上へ消える
			}
			break;

		// アイテムが上へ消えている途中なら
		case Phase::ITEM_UP:
			// 時間が来たら
			if(timer >= ITEM_UP_TIME)
			{
				ChangePhase( Phase::ZOOM_OUT );     // ズームアウト
			}
			break;

		// ズームアウトの途中なら
		case Phase::ZOOM_OUT:
		{
			float t = Smooth( timer / ZOOM_OUT_TIME );                                  // 進み具合
			cameraOffset = Vector3::Lerp( {homePos.x,homePos.y,0.0f},{0,0,0},t );       // 全体の表示に戻る
			cameraZoom = ZOOM_IN + (1.0f - ZOOM_IN) * t;                                // 倍率を戻す
			// 戻りきったら
			if(timer >= ZOOM_OUT_TIME)
			{
				cameraOffset = {0,0,0};         // ぴったり全体の表示に
				cameraZoom = 1.0f;              // ぴったり等倍に
				finished = true;                // 終わった出来事（ゲームシーンが TakeFinished で受け取り、感情を変える）
				ChangePhase( Phase::NONE );     // 終わり
			}
			break;
		}

		// それ以外なら
		default:
			break;      // 何もしない
	}
}

// =============================================================================================================================================
// アイテムを使った演出が終わった瞬間だけ true を返す
// 受け取ったら false に戻すので、1 回の演出につき 1 回だけ受け取れる（C_StageIntro::TakeFinished と同じ）
// =============================================================================================================================================
bool C_ItemPresentation::TakeFinished( )
{
	bool result = finished;     // 今の値を写す
	finished = false;           // 戻す
	return result;              // 写した値を返す
}

// =============================================================================================================================================
// スライムを画面の部品（バー）の手前に描く段階かを返す
// バーは画面の部品として、ゲームの画面より後に描くので、この間はゲームシーンがバーの後にスライムを描く
// =============================================================================================================================================
bool C_ItemPresentation::IsSlimeInUi( ) const
{
	return phase == Phase::SUCK || phase == Phase::SELECT || phase == Phase::THROW_BACK;     // 吸い込み・選ぶ・戻る
}

// =============================================================================================================================================
// ゲームの画面を描く前に呼ぶ（ズームイン〜ズームアウトの間だけ、カメラを動かす）
// =============================================================================================================================================
void C_ItemPresentation::ApplyCamera( ) const
{
	// カメラを動かす段階でなければ
	if(phase != Phase::ZOOM_IN && phase != Phase::SHOW_OFF && phase != Phase::ITEM_UP && phase != Phase::ZOOM_OUT)
	{
		return;     // 何もしない（ほかの演出のカメラをじゃましない）
	}

	g_Camera.SetOffset2D( cameraOffset );   // カメラの位置
	g_Camera.SetZoom2D( cameraZoom );       // ズームの倍率
}

// =============================================================================================================================================
// ゲームの画面の中に描く（見せびらかし・上へ消える の間だけ、スライムの頭の上にアイテムを描く）
// =============================================================================================================================================
void C_ItemPresentation::DrawWorld( const C_ItemIcons & icons ) const
{
	// アイテムを描く段階でなければ
	if(phase != Phase::SHOW_OFF && phase != Phase::ITEM_UP)
	{
		return;     // 描かない
	}

	float size = ITEM_SIZE;         // 大きさ
	float rise = 0.0f;              // 上へ滑った距離
	float alpha = 1.0f;             // 透明度

	// 見せびらかしているなら
	if(phase == Phase::SHOW_OFF)
	{
		size = ITEM_SIZE * Smooth( timer / 0.2f );      // 最初の 0.2 秒で、0 から大きくなって出てくる
	}
	// 上へ消えているなら
	else
	{
		float t = Smooth( timer / ITEM_UP_TIME );       // 進み具合
		rise = ITEM_UP_DISTANCE * t;                    // 上へ滑る
		alpha = 1.0f - t;                               // だんだん透明に
	}

	icons.Draw( item,{homePos.x,homePos.y + ITEM_HEAD_Y + rise,Z_ITEM},size,{1.0f,1.0f,1.0f,alpha} );     // 頭の上に描く（画像の色のまま、透明度だけ変える）
}

// =============================================================================================================================================
// スライムを描く位置を返す（吸い込み・選ぶ・戻る の間）
// 奥行きは、バーより手前にする（画面の部品の手前に描くため）
// =============================================================================================================================================
Vector3 C_ItemPresentation::GetSlimePos( ) const
{
	return {slimePos.x,slimePos.y,Z_SLIME_UI};     // 位置はそのまま、奥行きだけバーより手前
}
