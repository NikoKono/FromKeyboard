#pragma once
#include "C_ConversationScene.h"
#include "C_SelectScene.h"      // 会話が無いステージは、リザルトのあとセレクトシーンへ直接戻る
#include <fstream>              // std::ifstream（台本にそのステージの会話があるか調べる）
#include <string>               // std::string・std::to_string

// =================================================================
// C_ResultTalkScene
// リザルト後の会話シーン
// 会話シーンの土台（C_ConversationScene）に、リザルト後の会話の台本・背景・トランジションを設定する
//
// 流れ
//   リザルト画面（一定時間たつと終了トランジション）
//   → この会話シーン（開始トランジション中は背景とキャラクターだけ。明るくなったらウィンドウ・セリフを表示）
//   → Enter でセリフを進める
//   → 最後のセリフのあと終了トランジション → セレクトシーンへ（土台の初期設定どおり）
//
// 会話はステージごとに分ける
// ｜台本は save/result_talk.txt の 1 つ。各行の先頭に「STAGE1-1 : 」のように目印を付けて、ステージごとに書き分ける
// ｜そのステージの行があるときだけ会話シーンへ移る。無いステージは、リザルトのあとセレクトシーンへ直接戻る（CreateAfterResult）
// =================================================================
class C_ResultTalkScene :public C_ConversationScene
{
	private:
		int stageNum = 0;		// クリアしたステージの番号（0 から数える。0 が 1-1）

	public:
		static constexpr const char* SCRIPT_PATH = "save/result_talk.txt";		// リザルト後の会話の台本（全ステージ分）

		explicit C_ResultTalkScene(int clearedStageNum)
			: stageNum(clearedStageNum)
		{
			config.scriptPath = SCRIPT_PATH;									// リザルト後の会話の台本
			config.scriptTag = GetStageTag(clearedStageNum);					// このステージの行だけを読む（例：STAGE1-1）
			config.backgroundPath = "assets/texture/Select/BG_Select_1.png";	// 背景
			config.useTransitionIn = true;		// 暗い状態から明るくして始める（リザルトの終了トランジションの続き）
			config.useTransitionOut = true;		// 最後は暗くしてからセレクトシーンへ
			config.transitionTime = 0.6f;
		}

		int GetStageNum()const { return stageNum; }

		// =================================================================
		// ステージの番号を、台本の目印にする（0 → "STAGE1-1"、7 → "STAGE2-3"。1 つのワールドは 5 ステージ）
		// =================================================================
		static std::string GetStageTag(int num)
		{
			return "STAGE" + std::to_string(num / 5 + 1) + "-" + std::to_string(num % 5 + 1);
		}

		// =================================================================
		// そのステージに、リザルト後の会話があるか（台本にそのステージの行が 1 つでもあるか）
		// =================================================================
		static bool HasTalk(int num)
		{
			std::ifstream ifs(SCRIPT_PATH);			// 台本
			const std::string tag = GetStageTag(num);	// 探す目印
			std::string raw;						// 読んだ 1 行
			std::string body;						// 目印を外したセリフ

			// 1 行ずつ
			while (std::getline(ifs, raw))
			{
				// そのステージの行で、セリフが空でなければ
				if (MatchScriptTag(raw, tag, body) && !body.empty())
				{
					return true;		// 会話がある
				}
			}
			return false;		// 会話が無い（台本が無いときも）
		}

		// =================================================================
		// リザルトのあとに移るシーンを作る
		// 会話があるステージなら会話シーン、無いステージならセレクトシーン
		// =================================================================
		static Scene* CreateAfterResult(int num)
		{
			// 会話があれば
			if (HasTalk(num))
			{
				return new C_ResultTalkScene(num);		// 会話シーンへ
			}
			return new C_SelectScene;					// 会話を飛ばしてセレクトシーンへ
		}
};
