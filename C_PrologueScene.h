#pragma once                        // このヘッダーを 1 回だけ読み込む
#include "C_ConversationScene.h"    // 親クラス（会話シーンの土台）

// =================================================================
// C_PrologueScene
// プロローグ
// 会話シーンの土台（C_ConversationScene）に、プロローグの台本と背景を設定するだけ
// 会話が終わったら、土台の初期設定どおりセレクトシーンへ進む
// =================================================================
class C_PrologueScene :public C_ConversationScene
{
	public:
		// コンストラクタ（new したときに、Init より先に呼ばれる。config は親クラスの Init で使われる）
		C_PrologueScene()
		{
			config.scriptPath = "save/prologue.txt";                            // プロローグの台本
			config.backgroundPath = "assets/texture/Select/BG_Select_1.png";    // 背景
			config.useTransitionIn = false;                                     // トランジションは入れない（今までどおり）
			config.useTransitionOut = false;                                    // 終わるときの暗転も入れない

			// キャラクターは、会話シーンの初期設定どおり Live2D のモデルで表示する（自動でまばたきする。C_ConversationConfig を参照）
		}
};