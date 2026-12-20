#pragma once            // このヘッダーを 1 回だけ読み込む
#include <vector>       // std::vector（アクションごとのキーの一覧）

// =============================================================================================================
// C_InputActions
// 「上へ」「決定」などの操作（アクション）ごとに、反応するキーの一覧を持つ表
//
// なぜ使うか
// ｜画面のコードは「W が押されたか」ではなく「上へ が押されたか」を調べるだけにする
// ｜キーを増やす・変えるときは、この表に Bind を 1 行足すだけで済む（画面のコードは変えなくてよい）
//
// 担当しないこと
// ｜押されたあとに何をするか（それは画面側が決める）
// ｜キーの状態の取得そのもの（Input クラスに任せる）
// =============================================================================================================

// 操作の種類
enum class InputAction
{
	Up,         // 上へ
	Down,       // 下へ
	Left,       // 左へ
	Right,      // 右へ
	Decide,     // 決定
	Back,       // 戻る
	Count,      // アクションの数（配列の大きさに使う。アクションとしては使わない）
};

// 操作とキーの対応表（説明は上を参照）
class C_InputActions
{
	private:
		std::vector<int> keys[static_cast<int>(InputAction::Count)];    // アクションごとの、反応するキー（仮想キーコード）

	public:
		void Bind(InputAction action, int key);         // キーを足す
		void Unbind(InputAction action);                // そのアクションのキーをすべて外す
		bool IsTriggered(InputAction action) const;     // どれかのキーが、押された瞬間か

		// メニュー操作の標準の割り当て
		// 上：↑ / W　下：↓ / S　左：← / A　右：→ / D　決定：Enter　戻る：Backspace
		static C_InputActions MakeMenuDefaults();
};
