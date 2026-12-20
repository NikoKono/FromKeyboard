#pragma once            // このヘッダーを 1 回だけ読み込む
#include <vector>       // std::vector（並んでいる項目の一覧）

// =============================================================================================================
// C_TitleMenu
// タイトルメニューの「選択状態」と「選び方のルール」だけを持つ
//
// 担当すること
// ｜メニューに並ぶ項目（はじめから・つづきから）と、今どれを選んでいるか
// ｜上下で選ぶときのルール（一番下の次は一番上に戻る＝循環）
// ｜セーブデータが無いときは「つづきから」を並べない
//
// 担当しないこと
// ｜キー入力（C_TitleScene が C_InputActions で調べて、MovePrev / MoveNext を呼ぶ）
// ｜描画・音（DirectX にも Sound にも依存しない）
// ｜決定したあとに何をするか（C_TitleScene が GetSelected を見て決める）
// =============================================================================================================

// メニューの項目の種類
enum class TitleMenuItem
{
	Begin,          // はじめから
	Continue,       // つづきから
};

// メニューの選択状態と選び方のルール（説明は上を参照）
class C_TitleMenu
{
	private:
		std::vector<TitleMenuItem> items;       // 上から順に並ぶ項目
		int index = 0;                          // 今選んでいる項目の番号（items の何番目か。0 から）

	public:
		// 項目を並べ直す（continueAvailable が false なら「つづきから」を並べない）
		// 選んでいた項目がまだあれば、そのまま選んでおく
		void Setup(bool continueAvailable);

		bool MovePrev();    // 1 つ上へ（一番上なら一番下へ）。動いたら true
		bool MoveNext();    // 1 つ下へ（一番下なら一番上へ）。動いたら true

		TitleMenuItem GetSelected() const;                                  // 今選んでいる項目
		int GetCount() const { return static_cast<int>(items.size()); }     // 並んでいる項目の数
		bool Contains(TitleMenuItem item) const;                            // その項目が並んでいるか
};
