#include "C_EmotionMix.h"       // このファイルで中身を書く関数・構造体の宣言

#include <algorithm>    // std::max / std::clamp
#include <cstdio>       // sprintf_s
#include <sstream>      // std::istringstream（感情の並びをカンマで区切る）

// =============================================================================================================================================
// C_EmotionMix
// =============================================================================================================================================

// =============================================================================================================================================
// 割合の合計（マイナスの割合は 0 とみなす）
// =============================================================================================================================================
float C_EmotionMix::TotalPercent()const
{
	float total = 0.0f;     // 合計
	// 感情を 1 つずつ
	for (const auto& part : parts)
	{
		total += std::max(part.percent, 0.0f);      // 割合を足す
	}
	return total;       // 合計を返す
}

// =============================================================================================================================================
// 割合を 0 〜 1 にした値（合計に対する割合）
// =============================================================================================================================================
float C_EmotionMix::Weight(int index)const
{
	float total = TotalPercent();       // 割合の合計
	// 合計が 0 か、番号が範囲の外なら
	if (total <= 0.0f || index < 0 || index >= (int)parts.size())
	{
		return 0.0f;    // 0
	}
	return std::max(parts[index].percent, 0.0f) / total;    // その感情の割合 ÷ 合計
}

// =============================================================================================================================================
// 主な感情（一番割合が大きい感情。同じ割合なら先に書かれている方）
// =============================================================================================================================================
EmotionType C_EmotionMix::Dominant()const
{
	EmotionType result = EmotionType::HAPPY;    // 感情が無ければ楽しい
	float best = -1.0f;                         // これまでで一番大きい割合
	// 感情を 1 つずつ
	for (const auto& part : parts)
	{
		// これまでより大きければ（同じなら先のまま）
		if (part.percent > best)
		{
			best = part.percent;    // 一番大きい割合を更新する
			result = part.type;     // その感情にする
		}
	}
	return result;      // 主な感情を返す
}

// =============================================================================================================================================
// その感情が含まれているか（割合が 0 より大きいものだけ）
// =============================================================================================================================================
bool C_EmotionMix::Contains(EmotionType type)const
{
	// 感情を 1 つずつ
	for (const auto& part : parts)
	{
		// 同じ種類で、割合があれば
		if (part.type == type && part.percent > 0.0f)
		{
			return true;    // 含まれている
		}
	}
	return false;       // 含まれていない
}

// =============================================================================================================================================
// index 番目の感情の程度（個別の程度が無ければセリフの程度）
// =============================================================================================================================================
float C_EmotionMix::PartValue(int index)const
{
	// 番号が範囲内で、個別の程度があれば
	if (index >= 0 && index < (int)parts.size() && parts[index].value >= 0.0f)
	{
		return parts[index].value;      // その感情だけの程度
	}
	return value;       // セリフの程度
}

// =============================================================================================================================================
// index 番目の感情を、程度付きの 1 つの感情として取り出す
// =============================================================================================================================================
CharaEmotions C_EmotionMix::Single(int index)const
{
	CharaEmotions result;       // 返す感情
	// 番号が範囲内なら
	if (index >= 0 && index < (int)parts.size())
	{
		result.emotion = parts[index].type;     // 感情の種類（範囲の外なら楽しいのまま）
	}
	result.intensity = PartValue(index);    // 程度
	return result;                          // 感情を返す
}

// =============================================================================================================================================
// 感情を足す（同じ種類がすでにあれば割合を足し、程度は割合で重み付けして平均する）
// =============================================================================================================================================
void C_EmotionMix::AddPart(EmotionType type, float percent, float partValue)
{
	// 割合が 0 以下なら
	if (percent <= 0.0f)
	{
		return;     // 足さない
	}

	// 今ある感情を 1 つずつ
	for (auto& part : parts)
	{
		// 同じ種類がもうあれば
		if (part.type == type)
		{
			float oldValue = (part.value >= 0.0f) ? part.value : value;                                 // 今の程度（個別の程度が無ければセリフの程度）
			part.value = (oldValue * part.percent + partValue * percent) / (part.percent + percent);    // 割合で重み付けした平均（割合が大きいほうに近くなる）
			part.percent += percent;                                                                    // 割合を足す
			return;                                                                                     // 終わり
		}
	}

	C_EmotionPart part;         // 新しい感情
	part.type = type;           // 種類
	part.percent = percent;     // 割合
	part.value = partValue;     // 程度
	parts.push_back(part);      // 加える
}

// =============================================================================================================================================
// 感情タグの中身を読み取る
// "HAPPY:0.58"                   … HAPPY 100%、程度 0.58
// "FRUSTRATED=50,ANGRY=40:0.30"  … FRUSTRATED 50%、ANGRY 40%、程度 0.30
// =============================================================================================================================================
bool ParseEmotionTag(const std::string& inner, C_EmotionMix& outMix)
{
	// 最後の ':' より後ろが程度、前が感情の並び
	size_t colon = inner.rfind(':');
	// ':' が無ければ
	if (colon == std::string::npos)
	{
		return false;       // 感情タグではない
	}

	C_EmotionMix mix;       // 読み取った結果
	// 数字にできなければ例外が出るので、try で受け止める
	try
	{
		mix.value = std::clamp(std::stof(inner.substr(colon + 1)), 0.0f, 1.0f);     // 程度（0～1 に収める）
	}
	// 数字にできなかったら
	catch (...)
	{
		return false;       // 感情タグではない
	}

	std::istringstream list(inner.substr(0, colon));    // 感情の並びを読むためのストリーム
	std::string item;                                   // カンマで区切った 1 つ分
	// カンマで区切って 1 つずつ
	while (std::getline(list, item, ','))
	{
		C_EmotionPart part;         // 感情 1 つ分（割合は初期値の 100%）
		std::string name = item;    // 感情名

		// 感情名=割合（割合が無ければ 100%）
		size_t equal = item.find('=');
		// '=' があれば
		if (equal != std::string::npos)
		{
			name = item.substr(0, equal);       // '=' より前が感情名
			// 数字にできなければ例外が出るので、try で受け止める
			try
			{
				part.percent = std::max(std::stof(item.substr(equal + 1)), 0.0f);       // '=' より後ろが割合（マイナスなら 0）
			}
			// 数字にできなかったら
			catch (...)
			{
				return false;       // 感情タグではない
			}
		}

		// 知らない感情名なら
		if (!StringToEmotionType(name, part.type))
		{
			return false;       // 知らない感情名が含まれていたら、感情タグではないとする
		}
		mix.parts.push_back(part);      // 加える
	}

	// 感情が 1 つも無ければ
	if (mix.parts.empty())
	{
		return false;       // 感情タグではない
	}

	outMix = mix;       // 読み取れたので渡す（読み取れなかったときは outMix を変えない）
	return true;        // 読み取れた
}

// =============================================================================================================================================
// 感情タグの中身を作る
// =============================================================================================================================================
std::string MakeEmotionTag(const C_EmotionMix& mix)
{
	char buf[64];       // 文字を作る場所

	// 感情が 1 つだけなら、以前と同じ書式で書く
	if (mix.parts.size() == 1)
	{
		sprintf_s(buf, "%s:%.2f", EmotionTypeToString(mix.parts[0].type), mix.value);       // "感情名:程度"（程度は小数 2 けた）
		return buf;                                                                         // std::string にして返す
	}

	std::string result;     // 作った文字
	// 感情を 1 つずつ
	for (size_t i = 0; i < mix.parts.size(); i++)
	{
		// 2 つ目からは
		if (i > 0)
		{
			result += ",";      // カンマで区切る
		}
		sprintf_s(buf, "%s=%g", EmotionTypeToString(mix.parts[i].type), mix.parts[i].percent);      // "感情名=割合"（%g：余分な 0 を付けない）
		result += buf;                                                                              // 加える
	}
	sprintf_s(buf, ":%.2f", mix.value);     // ":程度"
	result += buf;                          // 加える
	return result;                          // 返す
}

// =============================================================================================================================================
// 気分（感情ごとの曲線の値を、割合で重み付けして平均）
// =============================================================================================================================================
float BlendMood(const C_EmotionMix& mix, const std::string& speaker, const C_EmotionPersonality& personality)
{
	float mood = 0.0f;      // 気分の合計
	// 感情を 1 つずつ
	for (int i = 0; i < (int)mix.parts.size(); i++)
	{
		mood += mix.Weight(i) * personality.ToMood(speaker, mix.Single(i));     // その感情の曲線で読み取った気分 × 割合
	}
	return std::clamp(mood, 0.0f, 1.0f);    // 0～1 に収めて返す
}

// =============================================================================================================================================
// 曲線の最低値〜最大値で 0 〜 1 に置き換えた気分（感情ごとに置き換えてから、割合で重み付けして平均）
// =============================================================================================================================================
float BlendNormalizedMood(const C_EmotionMix& mix, const std::string& speaker, const C_EmotionPersonality& personality)
{
	float mood = 0.0f;      // 気分の合計
	// 感情を 1 つずつ
	for (int i = 0; i < (int)mix.parts.size(); i++)
	{
		mood += mix.Weight(i) * personality.ToNormalizedMood(speaker, mix.Single(i));       // 置き換えた気分 × 割合
	}
	return std::clamp(mood, 0.0f, 1.0f);    // 0～1 に収めて返す
}

// =============================================================================================================================================
// 文字の色と動き
// 処理の流れ
//   1. 感情ごとに、曲線を通した効果の強さから、その感情の色と動きを求める
//   2. 色は割合で混ぜる
//   3. 動きは種類ごとに、割合を掛けた強さを足し合わせる（速さは、強さで重み付けした平均）
// =============================================================================================================================================
C_BlendedExpression BlendExpression(const C_EmotionMix& mix, const std::string& speaker,
	const C_EmotionPersonality& personality, const C_EmotionExpressionTable& table)
{
	C_BlendedExpression result;     // 結果（色も動きも 0 から足していく）

	// 速さを強さで重み付けして平均するための合計
	float shakeSpeedSum = 0.0f, waveSpeedSum = 0.0f, fadeSpeedSum = 0.0f;

	// 感情を 1 つずつ
	for (int i = 0; i < (int)mix.parts.size(); i++)
	{
		float weight = mix.Weight(i);       // この感情の割合（0～1）
		// 割合が無ければ
		if (weight <= 0.0f)
		{
			continue;       // 飛ばす
		}

		// ---------- 1. この感情の色と動き ----------
		CharaEmotions single = mix.Single(i);                                       // この感情（程度付き）
		CharaEmotions expressed = single;                                           // 表に渡す感情
		expressed.intensity = personality.ToEffectIntensity(speaker, single);       // 程度を、曲線を通した効果の強さに置き換える
		EmotionExpressionPreset expr = table.Resolve(expressed);                    // その感情の色と、強さに合わせた動き

		// ---------- 2. 色を割合で混ぜる ----------
		result.colorR += expr.colorR * weight;
		result.colorG += expr.colorG * weight;
		result.colorB += expr.colorB * weight;

		// ---------- 3. 動きを種類ごとに足し合わせる ----------
		float strength = expr.baseStrength * weight;    // 割合を掛けた強さ
		// 動きの種類で分ける
		switch (expr.motion)
		{
			// 震える
			case MotionType::SHAKE:
				result.shakeStrength += strength;               // 強さを足す
				shakeSpeedSum += strength * expr.baseSpeed;     // 強さ × 速さを足す（あとで強さの合計で割る）
				break;

			// 波打つ
			case MotionType::WAVE:
				result.waveStrength += strength;                // 強さを足す
				waveSpeedSum += strength * expr.baseSpeed;      // 強さ × 速さを足す
				break;

			// フェード
			case MotionType::FADE:
				result.fadeStrength += strength;                // 強さを足す
				fadeSpeedSum += strength * expr.baseSpeed;      // 強さ × 速さを足す
				break;

			// 動きなし
			default:
				break;
		}
	}

	// 速さ = 強さで重み付けした平均
	result.shakeSpeed = (result.shakeStrength > 0.0f) ? shakeSpeedSum / result.shakeStrength : 0.0f;
	result.waveSpeed = (result.waveStrength > 0.0f) ? waveSpeedSum / result.waveStrength : 0.0f;
	result.fadeSpeed = (result.fadeStrength > 0.0f) ? fadeSpeedSum / result.fadeStrength : 0.0f;

	return result;      // 結果を返す
}

// =============================================================================================================================================
// 混ぜた動きを、文字全体の動きに設定する
// =============================================================================================================================================
void ApplyBlendedMotion(C_WindowTextMoves& moves, const C_BlendedExpression& expr)
{
	// 動きが 1 つも無ければ
	if (!expr.HasMotion())
	{
		moves.Stop();       // 動きを止める
		return;             // 終わり
	}

	moves.StartMixed(expr.shakeStrength, expr.shakeSpeed, expr.waveStrength, expr.waveSpeed, expr.fadeStrength, expr.fadeSpeed);    // 震える・波打つ・フェードを同時に始める
}

// =============================================================================================================================================
// 会話SEの速さ（割合で重み付けして平均）
// 効果の強さが threshold 以上の感情はその感情の速さ、未満は「感情なし」の速さとして数える
// =============================================================================================================================================
float BlendVoiceSpeed(const C_EmotionMix& mix, const std::string& speaker, const C_EmotionPersonality& personality,
	C_VoiceAnimationSettings& voiceSettings, float threshold)
{
	// 感情が無ければ
	if (mix.Empty())
	{
		return voiceSettings.GetNeutral().voiceSpeed;       // 感情なしの速さ
	}

	float speed = 0.0f;     // 速さの合計
	// 感情を 1 つずつ
	for (int i = 0; i < (int)mix.parts.size(); i++)
	{
		CharaEmotions single = mix.Single(i);                                                                                       // この感情（程度付き）
		bool expressed = personality.ToEffectIntensity(speaker, single) >= threshold;                                               // 効果が出るほど強いか
		float emotionSpeed = expressed ? voiceSettings.Get(single.emotion).voiceSpeed : voiceSettings.GetNeutral().voiceSpeed;      // 強ければその感情の速さ、弱ければ感情なしの速さ
		speed += mix.Weight(i) * emotionSpeed;                                                                                      // 割合を掛けて足す
	}
	return speed;       // 速さを返す
}
