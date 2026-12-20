#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "SimpleMath.h"         // Vector3・Color
#include "ItemType.h"           // アイテムの種類（ITEM・ITEM_KIND_COUNT）

class Texture2D;                // 画像（ポインタで持つだけなので、中身を知らなくてよい）

// =============================================================================================================================================
// C_ItemIcons
// アイテムのアイコンの画像を、種類ごとに 1 枚ずつ読み込んで持つ
//
// 使い方
// ｜C_GameScene が 1 つだけ持ち、バー（C_InventoryBar）と演出（C_ItemPresentation）に描くときだけ渡す
// ｜（同じ画像を 2 か所で読み込むと、メモリも読み込みの時間も 2 倍になるので、1 か所にまとめる）
//
// このクラスのやること
// ｜画像を読み込む・片付ける
// ｜決めた四角の中に、縦横の比を保ったまま収めて描く（画像は正方形とは限らない）
//
// やらないこと
// ｜どこに・どの大きさで描くかを決めること（バーと演出が決める）
// =============================================================================================================================================
class C_ItemIcons
{
	private:
	Texture2D * textures[ITEM_KIND_COUNT] = {};     // 種類ごとの画像（番号は ITEM と同じ）

	public:
	void Init( );       // 画像を読み込む
	void Uninit( );     // 画像を片付ける

	// アイコンを描く（center を中心に、一辺 boxSize の四角の中に収める。color をかける。w が透明度）
	void Draw( ITEM item,const DirectX::SimpleMath::Vector3 & center,float boxSize,const DirectX::SimpleMath::Color & color ) const;
};
