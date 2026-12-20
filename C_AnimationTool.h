#pragma once
#include "C_Player.h"
#include "C_FrameAnimation.h"
#include <string>

// ================================================================================================================================================
// Animation Tool（ゲームシーンで F2）
// プレイヤーのコマ割りアニメーションの「再生のしかた」を、ゲームを動かしたまま編集する ImGui のツール
//コマの一覧から範囲を選び（クリ
// ・ックで始点、Shift + クリックで終点）、その範囲にルールを付ける
// 　　範囲ループ … 選んだ範囲を指定回数くり返す
// 　　一時停止   … 選んだ最初のコマで指定秒数止まる
// 　　速度変更   … 選んだ範囲を指定倍の速さで再生する
// ・プレビューで再生・一時停止・コマ送りしながら確認できる
// ・「ゲーム画面に表示」でゲーム中のプレイヤーをそのアニメーションに固定して確認できる
// ・保存すると save/player_animation.txt に書き出し、次回からゲームでもその設定で再生される
// ================================================================================================================================================
class C_AnimationTool
{
	private:
	bool isOpen = false;

	int editState = 0;					// 編集しているアニメーション（C_Player::AnimState）
	int selectStart = 0;				// 選んでいる範囲の始点（コマ番号）
	int selectEnd = 0;					// 選んでいる範囲の終点（コマ番号）

	C_FrameAnimPlayer preview;			// プレビュー用の再生部品
	float previewSpeed = 1.0f;			// プレビューの再生速度
	bool previewFlip = false;			// プレビューを左右反転するか
	bool previewLoop = true;			// プレビューをくり返すか
	bool needRebuild = true;			// プレビューを作り直す必要があるか

	std::string statusMessage;			// 保存・読み込みの結果
	float statusTimer = 0.0f;

	void DrawSettings(C_Player* player, C_FrameAnimData& data, bool& changed);
	void DrawPreview(C_Player* player, C_FrameAnimData& data);
	void DrawFrameStrip(C_Player* player, C_FrameAnimData& data);
	void DrawRuleButtons(C_FrameAnimData& data, bool& changed);
	void DrawRules(C_FrameAnimData& data, bool& changed);
	void DrawTimeline(C_FrameAnimData& data);
	void DrawFileButtons(C_Player* player);

	void SetStatus(const std::string& message);

	public:
	void Toggle() { isOpen = !isOpen; }
	bool IsOpen() const { return isOpen; }

	// 毎フレーム呼ぶ（開いているときだけウィンドウを描く）
	void Update(C_Player* player);
};
