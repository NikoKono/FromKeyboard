#include "C_InputActions.h"     // このファイルで中身を書くクラスの宣言
#include "input.h"              // キーの状態（Input::GetKeyTrigger）と仮想キーコード（VK_W など）

// =============================================================================================================
// キーを足す（action が押されたとみなすキーを 1 つ増やす）
// =============================================================================================================
void C_InputActions::Bind(InputAction action, int key)
{
	keys[static_cast<int>(action)].push_back(key);      // そのアクションの一覧の最後に加える（static_cast<int>：enum class を番号にする）
}

// =============================================================================================================
// そのアクションのキーをすべて外す
// =============================================================================================================
void C_InputActions::Unbind(InputAction action)
{
	keys[static_cast<int>(action)].clear();     // 一覧を空にする
}

// =============================================================================================================
// どれかのキーが、押された瞬間か（押しっぱなしは false）
// =============================================================================================================
bool C_InputActions::IsTriggered(InputAction action) const
{
	// そのアクションのキーを 1 つずつ
	for (int key : keys[static_cast<int>(action)])
	{
		// 押された瞬間なら
		if (Input::GetKeyTrigger(key))
		{
			return true;    // 押された
		}
	}
	return false;       // どのキーも押されていない
}

// =============================================================================================================
// メニュー操作の標準の割り当てを作って返す
// =============================================================================================================
C_InputActions C_InputActions::MakeMenuDefaults()
{
	C_InputActions actions;                             // 空の表
	actions.Bind(InputAction::Up, VK_UP);               // 上：↑
	actions.Bind(InputAction::Up, VK_W);                // 上：W
	actions.Bind(InputAction::Down, VK_DOWN);           // 下：↓
	actions.Bind(InputAction::Down, VK_S);              // 下：S
	actions.Bind(InputAction::Left, VK_LEFT);           // 左：←
	actions.Bind(InputAction::Left, VK_A);              // 左：A
	actions.Bind(InputAction::Right, VK_RIGHT);         // 右：→
	actions.Bind(InputAction::Right, VK_D);             // 右：D
	actions.Bind(InputAction::Decide, VK_RETURN);       // 決定：Enter
	actions.Bind(InputAction::Back, VK_BACK);           // 戻る：Backspace
	return actions;                                     // 表を返す（コピーして渡す）
}
