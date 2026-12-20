#include "C_EmotionResidue.h"       // このファイルで中身を書くクラスの宣言

#include <algorithm>    // std::remove / std::clamp
#include <cstdio>       // sprintf_s
#include <fstream>      // ファイルの読み書き
#include <sstream>      // std::istringstream（1 行の値を読む）

// NOMINMAX がまだ決められていなければ
#ifndef NOMINMAX
#define NOMINMAX		// Windows.h の min / max マクロが std::clamp と衝突しないようにする
#endif
#include <Windows.h>    // OutputDebugStringA

// =============================================================================================================================================
// 初期値を設定する
// 怒り・悔しさ・悲しみなどのつらい感情は残りやすく、焦りなどの一時的な感情は消えやすくしている
// 怒りは落ち着くと「不機嫌」として残り、不機嫌もしばらく続く
// =============================================================================================================================================
void C_EmotionResidue::InitDefaults()
{
	enabled = true;         // 余韻を使う
	dropPercent = 5.0f;     // 5% 未満になった余韻は消す
	settings.clear();       // 感情ごとの設定を消してから入れ直す

	// 残りやすさ、余韻の感情
	settings[EmotionType::HAPPY]      = { 0.4f, EmotionType::HAPPY };           // 喜び：ほどほどに残る
	settings[EmotionType::IMPATIENCE] = { 0.3f, EmotionType::IMPATIENCE };      // 焦り：すぐに消える
	settings[EmotionType::SAD]        = { 0.6f, EmotionType::SAD };             // 悲しみ：残りやすい
	settings[EmotionType::ANGRY]      = { 0.7f, EmotionType::SULKY };           // 怒り：残りやすく、落ち着くと不機嫌になる
	settings[EmotionType::FRUSTRATED] = { 0.6f, EmotionType::FRUSTRATED };      // 悔しさ：残りやすい
	settings[EmotionType::WORRIED]    = { 0.5f, EmotionType::WORRIED };         // 悩み：ほどほどに残る
	settings[EmotionType::LONELY]     = { 0.6f, EmotionType::LONELY };          // 寂しさ：残りやすい
	settings[EmotionType::SULKY]      = { 0.6f, EmotionType::SULKY };           // 不機嫌：しばらく続く
}

// =============================================================================================================================================
// 前のセリフまでの実際の感情から、次のセリフに持ち越す余韻を作る
// （例）怒り 100% → 残りやすさ 0.7 → 不機嫌 70%
// =============================================================================================================================================
C_EmotionMix C_EmotionResidue::Carry(const C_EmotionMix& previous)const
{
	C_EmotionMix residue;               // 余韻（まだ感情は無い）
	residue.value = previous.value;     // 程度は前のセリフのまま

	// 余韻を使わない設定なら
	if (!enabled)
	{
		return residue;     // 感情の無い余韻を返す
	}

	// 前のセリフの感情を 1 つずつ
	for (int i = 0; i < (int)previous.parts.size(); i++)
	{
		const C_EmotionPart& part = previous.parts[i];      // この感情

		auto it = settings.find(part.type);                                                                         // この感情の余韻の設定を探す
		C_ResidueSetting setting = (it != settings.end()) ? it->second : C_ResidueSetting{ 0.5f, part.type };       // 無ければ「半分残り、同じ感情のまま」

		// 残りやすさで弱める（弱まりすぎた余韻は消す）
		float percent = part.percent * std::clamp(setting.persistence, 0.0f, 1.0f);
		// 消す割合より小さくなったら
		if (percent < dropPercent)
		{
			continue;       // 持ち越さない
		}

		// 余韻の感情に置き換え、そのときの程度をそのまま持ち越す
		residue.AddPart(setting.lingerAs, percent, previous.PartValue(i));
	}

	return residue;     // 余韻を返す
}

// =============================================================================================================================================
// セリフに書かれた感情と余韻を足し合わせ、実際の感情を作る
// セリフに書かれた感情は合計 100% にそろえ、余韻はその上に足す（余韻が大きいほど、前の感情を強く引きずる）
// =============================================================================================================================================
C_EmotionMix C_EmotionResidue::Combine(const C_EmotionMix& lineMix, const C_EmotionMix& residue)
{
	C_EmotionMix result;    // 実際の感情

	// ---------- セリフに書かれた感情（合計 100% にそろえる） ----------
	if (!lineMix.Empty())
	{
		result.value = lineMix.value;       // 程度はセリフのもの
		// セリフの感情を 1 つずつ
		for (int i = 0; i < (int)lineMix.parts.size(); i++)
		{
			result.AddPart(lineMix.parts[i].type, lineMix.Weight(i) * 100.0f, lineMix.PartValue(i));    // 合計に対する割合 × 100 = 合計 100% にそろえた割合
		}
	}
	// セリフに感情が無ければ
	else
	{
		// セリフに感情が無い場合は、余韻の程度をセリフの程度とする
		result.value = residue.value;
	}

	// ---------- 余韻を足す ----------
	for (int i = 0; i < (int)residue.parts.size(); i++)
	{
		result.AddPart(residue.parts[i].type, residue.parts[i].percent, residue.PartValue(i));      // 同じ感情があれば割合が足され、程度は平均される
	}

	return result;      // 実際の感情を返す
}

// =============================================================================================================================================
// ファイルから読み込む
// 書式：
//   Enabled : 1
//   Drop : 5.0
//   Residue : 感情名 残りやすさ 余韻の感情名
// =============================================================================================================================================
bool C_EmotionResidue::LoadFromFile(const std::string& path)
{
	std::ifstream ifs(path);    // ファイルを開く

	// 開けなかったら
	if (!ifs)
	{
		OutputDebugStringA("emotion residue file not found (default values are used)\n");       // 出力ウィンドウに知らせる
		return false;                                                                           // 初期値のまま
	}

	std::string line;       // 読んだ 1 行
	// 1 行ずつ読む
	while (std::getline(ifs, line))
	{
		size_t colon = line.find(':');      // ":" の位置
		// ":" が無い行なら
		if (colon == std::string::npos)
		{
			continue;       // 飛ばす
		}

		std::string label = line.substr(0, colon);                                  // ":" より前（ラベル）
		label.erase(std::remove(label.begin(), label.end(), ' '), label.end());     // 空白を取り除く
		std::istringstream values(line.substr(colon + 1));                          // ":" より後ろ（値）を読むためのストリーム

		// 余韻を使うか
		if (label == "Enabled")
		{
			int flag;       // 読んだ値
			// 読めたら
			if (values >> flag)
			{
				enabled = (flag != 0);      // 0 以外なら使う
			}
		}
		// 消す割合
		else if (label == "Drop")
		{
			float drop;     // 読んだ値
			// 読めたら
			if (values >> drop)
			{
				dropPercent = std::clamp(drop, 0.0f, 100.0f);       // 0 ～ 100 に収める
			}
		}
		// 感情ごとの設定
		else if (label == "Residue")
		{
			std::string emotionName, lingerName;    // 感情名と、余韻の感情名
			float persistence;                      // 残りやすさ
			EmotionType emotion, linger;            // 変換した感情の種類
			// 3 つとも読めて、どちらの感情名も知っているものなら
			if (values >> emotionName >> persistence >> lingerName
				&& StringToEmotionType(emotionName, emotion) && StringToEmotionType(lingerName, linger))
			{
				settings[emotion] = { std::clamp(persistence, 0.0f, 1.0f), linger };    // 残りやすさは 0 ～ 1 に収める
			}
		}
	}

	return true;    // 読み込めた
}

// =============================================================================================================================================
// ファイルへ保存する（LoadFromFile と同じ書式）
// =============================================================================================================================================
bool C_EmotionResidue::SaveToFile(const std::string& path)const
{
	std::ofstream ofs(path);    // 書き込み用に開く（前の中身は消える）

	// 開けなかったら
	if (!ofs)
	{
		OutputDebugStringA("emotion residue file could not be written\n");      // 出力ウィンドウに知らせる
		return false;                                                           // 保存できなかった
	}

	char buf[128];                                                                  // 1 行を作る場所
	sprintf_s(buf, "Enabled : %d\nDrop : %.1f\n", enabled ? 1 : 0, dropPercent);    // 使うか（1 / 0）と、消す割合（小数 1 けた）
	ofs << buf;                                                                     // 書く

	// 感情ごとの設定を 1 つずつ
	for (const auto& pair : settings)
	{
		sprintf_s(buf, "Residue : %s %.2f %s\n", EmotionTypeToString(pair.first), pair.second.persistence, EmotionTypeToString(pair.second.lingerAs));      // 感情名・残りやすさ・余韻の感情名
		ofs << buf;                                                                                                                                         // 書く
	}

	return true;    // 保存できた
}
