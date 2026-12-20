#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "ItemType.h"           // アイテムの種類（ITEM・ITEM_KIND_COUNT）

// =============================================================================================================================================
// C_Inventory
// アイテムの個数の計算（ゲームシーンで使う）
//
// このクラスのやること
// ｜最初の個数（ステージごとの初期値。save/stage_data.txt の ItemCounts）と、今の個数を持つ
// ｜アイテムを 1 個使う（今の個数が 0 なら使えない）
// ｜使った数を返す（変数としては持たず、「最初の個数 − 今の個数」を聞かれたときに計算する。リセットし忘れが起きない）
//
// やらないこと
// ｜ポーズ中・移動中・演出中などの「使えない場面」の判断（すべてを知っているゲームシーンが、Use を呼ぶ前に確かめる）
// ｜アイテムの効果（どの感情になるかは C_Item が返す）
// =============================================================================================================================================
class C_Inventory
{
	private:
	int initialCounts[ITEM_KIND_COUNT] = {};    // 最初の個数（ステージの初期値。{} ですべて 0 から始める）
	int nowCounts[ITEM_KIND_COUNT] = {};        // 今の個数

	public:
	void SetInitialCounts(const int counts[ITEM_KIND_COUNT]);   // 最初の個数を受け取り、今の個数もそれに合わせる（0 未満は 0 にする）
	void Reset();                                                // 今の個数を最初の個数に戻す（リトライのとき）

	bool Use(ITEM item);        // 1 個使う（今の個数が 0 なら使わずに false、1 以上なら 1 減らして true）

	int GetCount(ITEM item) const;              // 今の個数
	int GetInitialCount(ITEM item) const;       // 最初の個数
	int GetUsedCount(ITEM item) const;          // 使った数（最初の個数 − 今の個数）
	int GetTotalUsedCount() const;              // すべてのアイテムの使った数の合計（アイテムを使わずにクリアしたかに使う）
	bool HasAnyItemAtStart() const;             // 最初の個数が 1 つでもあるか（すべて 0 のステージでは、画面上部のバーを出さない）

	void DrawDebugTable();                      // ImGui の表に個数を出す（ウィンドウはゲームシーンのデバッグ画面が作る）
};
