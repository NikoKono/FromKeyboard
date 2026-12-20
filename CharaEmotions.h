#pragma once            // このヘッダーを 1 回だけ読み込む
#include <string>       // std::string

// =============================================================================================================================================
// キャラクターの感情をまとめている
// 感情の種類（EmotionType）・名前の一覧・前向きかどうか・文字との変換と、感情 1 つ分（CharaEmotions）
// =============================================================================================================================================

// 感情の種類（enum class ではないので、HAPPY のように前に EmotionType:: を付けなくても書ける）
enum EmotionType
{
	HAPPY,          // 楽しい
	IMPATIENCE,     // 焦り
	SAD,            // 悲しい
	ANGRY,          // 怒り
	FRUSTRATED,     // 悔しさ
	WORRIED,        // 悩み
	LONELY,         // 寂しさ
	SULKY,          // 不機嫌（怒りが落ち着いたあとの、むすっとした・腑に落ちない感じ）
};

// 感情の種類の総数（EmotionType を増やしたら、ここと下の名前一覧、IsPositiveEmotion も更新する）
constexpr int EMOTION_TYPE_COUNT = 8;

// 感情の種類の名前一覧（テキストファイルの保存・ImGuiのプルダウンで使う）
// EmotionType と同じ順番で並べること
inline const char* const* GetEmotionTypeNames()
{
	static const char* names[EMOTION_TYPE_COUNT] = { "HAPPY", "IMPATIENCE", "SAD", "ANGRY", "FRUSTRATED", "WORRIED", "LONELY", "SULKY" };       // static：最初に呼んだときに 1 回だけ作り、ずっと残る
	return names;                                                                                                                               // 一覧の先頭を返す
}

// 感情の種類の表示名（ImGui のツールで見せる名前。台本のタグと見比べられるよう、英語の名前も付けている）
// ※ ファイルへの保存・読み込みには使わない（そちらは GetEmotionTypeNames を使う）
// EmotionType と同じ順番で並べること
inline const char* const* GetEmotionTypeLabels()
{
	static const char* labels[EMOTION_TYPE_COUNT] = {
		"楽しい (HAPPY)", "焦り (IMPATIENCE)", "悲しい (SAD)", "怒り (ANGRY)",
		"悔しさ (FRUSTRATED)", "悩み (WORRIED)", "寂しさ (LONELY)", "不機嫌 (SULKY)" };
	return labels;      // 一覧の先頭を返す
}

// 前向きな感情かどうか
// 前向きな感情 ：セリフの程度が高い（うれしい出来事）ほど強く表れる
// 後ろ向きな感情：セリフの程度が低い（つらい出来事）ほど強く表れる
inline bool IsPositiveEmotion(EmotionType type)
{
	// 感情の種類で分ける
	switch (type)
	{
		// 前向きな感情
		case EmotionType::HAPPY:
			return true;

		// 後ろ向きな感情（case を並べると、どれでも同じ処理になる）
		case EmotionType::IMPATIENCE:
		case EmotionType::SAD:
		case EmotionType::ANGRY:
		case EmotionType::FRUSTRATED:
		case EmotionType::WORRIED:
		case EmotionType::LONELY:
		case EmotionType::SULKY:
		default:
			return false;
	}
}

// 感情の種類を文字列に変換する（範囲の外の番号なら "HAPPY"）
inline const char* EmotionTypeToString(EmotionType type)
{
	int index = static_cast<int>(type);     // 感情の種類を番号にする

	// 範囲の外の番号なら
	if (index < 0 || index >= EMOTION_TYPE_COUNT)
	{
		return "HAPPY";     // 楽しいとみなす
	}

	return GetEmotionTypeNames()[index];    // その番号の名前
}

// 文字列を感情の種類に変換する
// 該当する感情が見つかった場合は true を返す
inline bool StringToEmotionType(const std::string& name, EmotionType& outType)
{
	// 名前を 1 つずつ
	for (int i = 0; i < EMOTION_TYPE_COUNT; i++)
	{
		// 同じ名前なら
		if (name == GetEmotionTypeNames()[i])
		{
			outType = static_cast<EmotionType>(i);      // 番号を感情の種類にして返す
			return true;                                // 見つかった
		}
	}

	return false;       // 見つからなかった（outType は変えない）
}

// 感情 1 つ分（種類と程度）
struct CharaEmotions
{
	EmotionType emotion = EmotionType::HAPPY;       // キャラクターごとの感情の種類
	float intensity = 0.0f;                         // 感情の程度（0～1）
};
