#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "CharaEmotions.h"      // 感情の種類

#include <map>          // std::map（感情 → 設定、アニメーション名 → 秒数 の表）
#include <string>       // std::string

// ================================================================================================================================================
// C_VoiceAnimationSettings
// 会話SEの再生速度とキャラクターのアニメーションの設定（デバッグ画面から自由に変更・保存できる）
//
// ｜素材（スプライトシート・SE）ごとに見え方・聞こえ方が変わるため、個性の曲線とは切り離して管理する
// ｜アニメーションの速度は「素材ごとの基本の 1 コマの秒数」×「感情ごとの速度倍率」で決まる
// 　→ 素材を差し替えたときは基本の秒数だけ直せば、感情ごとの設定はそのまま使える
// ================================================================================================================================================

// 感情 1 つ分の設定
struct C_VoiceAnimSetting
{
	float voiceSpeed = 1.0f;            // 会話SEの再生速度（1.0 = 等速、0.25 〜 2.0）
	std::string animation = "Idle";     // キャラクターが再生するアニメーション名（C_Speaker に登録した名前）
	float animSpeed = 1.0f;             // アニメーションの速度倍率（1.0 = 素材の基本の速さ）
};

// 感情ごとの声とアニメーションの設定（説明は上を参照）
class C_VoiceAnimationSettings
{
	private:
		C_VoiceAnimSetting neutral;                             // 感情が設定されていないセリフ
		std::map<EmotionType, C_VoiceAnimSetting> emotions;     // 感情ごとの設定
		std::map<std::string, float> animationIntervals;        // 素材（アニメーション名）ごとの基本の 1 コマの秒数

	public:
		void InitDefaults();    // 初期値を設定する

		C_VoiceAnimSetting& GetNeutral() { return neutral; }                            // 感情が無いセリフの設定（& なので、受け取った側で書き換えられる）
		C_VoiceAnimSetting& Get(EmotionType emotion) { return emotions[emotion]; }      // その感情の設定（無ければ初期値で作られる）

		// 素材ごとの基本の 1 コマの秒数（ファイルで指定されたものだけが入る）
		std::map<std::string, float>& GetAnimationIntervals() { return animationIntervals; }

		bool LoadFromFile(const std::string& path);         // ファイルから読み込む（開けなければ false）
		bool SaveToFile(const std::string& path)const;      // ファイルへ保存する（書けなければ false）
};
