#include "C_EmotionCurve.h"     // このファイルで中身を書くクラスの宣言

#include <algorithm>    // std::clamp / std::sort / std::max / std::min / std::unique / std::find / std::remove
#include <cmath>        // std::abs
#include <fstream>      // ファイルの読み書き
#include <sstream>      // std::istringstream（1 行の値を読む）
#include <cstdio>       // sprintf_s

// NOMINMAX がまだ決められていなければ
#ifndef NOMINMAX
#define NOMINMAX		// Windows.h の min / max マクロが std::max と衝突しないようにする
#endif
#include <Windows.h>    // OutputDebugStringA

// 無名の namespace：このファイルの中だけで使う定数
namespace
{
	const int SAMPLE_COUNT = 200;           // 曲線を評価するときの分割数
	const float MIN_POINT_GAP = 0.01f;      // 中間地点どうしの最小の間隔
}

// =============================================================================================================================================
// 縦軸の範囲と、右上がりに補正するかどうかを設定する
// =============================================================================================================================================
void C_EmotionCurve::SetRange(float newMinY, float newMaxY, bool isMonotonic)
{
	minY = newMinY;             // 下限
	maxY = newMaxY;             // 上限
	monotonic = isMonotonic;    // 右上がりに補正するか

	// 今ある中間地点も新しい範囲に収める
	for (auto& p : points)
	{
		p.y = std::clamp(p.y, minY, maxY);      // 下限 ～ 上限に収める
	}
}

// =============================================================================================================================================
// 初期状態に戻す
// 下限が 0 以上の曲線（感情の曲線・以前の書式の個性の曲線）：直線 y = x
// 下限がマイナスの曲線（以前の書式の、個性に足す値の曲線）：0 の平らな線（個性に何も足さない）
// =============================================================================================================================================
void C_EmotionCurve::Reset()
{
	// 下限がマイナスなら
	if (minY < 0.0f)
	{
		points = { { 0.0f, 0.0f }, { 1.0f, 0.0f } };    // 0 の平らな線
	}
	// 下限が 0 以上なら
	else
	{
		points = { { 0.0f, 0.0f }, { 1.0f, 1.0f } };    // 直線 y = x
	}
}

// =============================================================================================================================================
// 中間地点をまとめて設定する
// 範囲外の値を収め、x の小さい順に並べ、両端を x = 0 / x = 1 に固定する
// =============================================================================================================================================
void C_EmotionCurve::SetPoints(const std::vector<C_CurvePoint>& newPoints)
{
	points = newPoints;     // 写す

	// 点を 1 つずつ
	for (auto& p : points)
	{
		p.x = std::clamp(p.x, 0.0f, 1.0f);      // 横は 0 ～ 1 に収める
		p.y = std::clamp(p.y, minY, maxY);      // 縦は下限 ～ 上限に収める
	}

	std::sort(points.begin(), points.end(), [](const C_CurvePoint& a, const C_CurvePoint& b) { return a.x < b.x; });    // x の小さい順に並べる（並べ方はラムダ式で渡す）

	// 点が足りない場合は初期状態に戻す
	if (points.size() < 2)
	{
		Reset();    // 初期状態
		return;     // 終わり
	}

	points.front().x = 0.0f;    // 先頭は x = 0
	points.back().x = 1.0f;     // 末尾は x = 1
}

// =============================================================================================================================================
// 中間地点を動かす
// 両端は上下にだけ動かせ、途中の点は左右の点を追い越さない
// =============================================================================================================================================
void C_EmotionCurve::MovePoint(int index, float x, float y)
{
	// 番号が範囲の外なら
	if (index < 0 || index >= (int)points.size())
	{
		return;     // 何もしない
	}

	points[index].y = std::clamp(y, minY, maxY);    // 縦は下限 ～ 上限に収める

	// 両端は横に動かさない
	if (index == 0 || index == (int)points.size() - 1)
	{
		return;     // 終わり
	}

	// 途中の点は、左右の点を追い越さないようにする
	float minX = points[index - 1].x + MIN_POINT_GAP;       // 左の点より少し右
	float maxX = points[index + 1].x - MIN_POINT_GAP;       // 右の点より少し左
	points[index].x = std::clamp(x, minX, maxX);            // その間に収める
}

// =============================================================================================================================================
// 中間地点を追加する（両端より内側に入れる。追加した番号を返す）
// =============================================================================================================================================
int C_EmotionCurve::AddPoint(float x, float y)
{
	x = std::clamp(x, MIN_POINT_GAP, 1.0f - MIN_POINT_GAP);     // 両端と重ならないよう、少し内側に収める
	y = std::clamp(y, minY, maxY);                              // 縦は下限 ～ 上限に収める

	// x の順番を保つ位置に挿入する
	int insertIndex = 1;    // 先頭（x = 0）の次から探す
	// 末尾より前で、x がまだ小さいあいだ
	while (insertIndex < (int)points.size() - 1 && points[insertIndex].x < x)
	{
		insertIndex++;      // 1 つ右へ
	}

	points.insert(points.begin() + insertIndex, { x, y });      // その位置に入れる
	return insertIndex;                                         // 入れた番号
}

// =============================================================================================================================================
// 中間地点を削除する
// =============================================================================================================================================
void C_EmotionCurve::RemovePoint(int index)
{
	// 両端は削除できない
	if (index <= 0 || index >= (int)points.size() - 1)
	{
		return;     // 何もしない
	}

	points.erase(points.begin() + index);       // 消す
}

// =============================================================================================================================================
// 中間地点を直線で結んだ値
// =============================================================================================================================================
float C_EmotionCurve::InterpolateRaw(float x)const
{
	// 先頭より左なら
	if (x <= points.front().x)
	{
		return points.front().y;    // 先頭の値
	}

	// 2 つ目の点から順に
	for (size_t i = 1; i < points.size(); i++)
	{
		// x がこの点より左なら（1 つ前の点との間にある）
		if (x <= points[i].x)
		{
			const C_CurvePoint& a = points[i - 1];                              // 左の点
			const C_CurvePoint& b = points[i];                                  // 右の点
			float t = (b.x - a.x > 0.0f) ? (x - a.x) / (b.x - a.x) : 0.0f;      // a から b までのうち、どこまで進んだか（0～1）
			return a.y + (b.y - a.y) * t;                                       // 直線で結んだ値
		}
	}

	return points.back().y;     // 末尾より右なら末尾の値
}

// =============================================================================================================================================
// 横軸の値から曲線の値を求める
// 右上がりに補正する曲線は、左から見た最大値を使う
// =============================================================================================================================================
float C_EmotionCurve::Evaluate(float value)const
{
	value = std::clamp(value, 0.0f, 1.0f);      // 0 ～ 1 に収める

	// 右上がりに補正しないなら
	if (!monotonic)
	{
		return InterpolateRaw(value);       // 直線で結んだ値そのまま
	}

	float result = InterpolateRaw(0.0f);    // 左端の値から始める

	// 0 から value までの途中にある中間地点の最大値を拾う
	for (const auto& p : points)
	{
		// value より右の点まで来たら
		if (p.x > value)
		{
			break;      // やめる
		}
		result = std::max(result, p.y);     // これまでの最大値
	}

	return std::max(result, InterpolateRaw(value));     // 最大値と、その位置の値の大きいほう（下がらない）
}

// =============================================================================================================================================
// グラフの平均値（0 ～ 1 を SAMPLE_COUNT 等分した位置の値の平均）
// =============================================================================================================================================
float C_EmotionCurve::GetAverage()const
{
	float sum = 0.0f;       // 合計

	// 0 から SAMPLE_COUNT まで（両端を含む）
	for (int i = 0; i <= SAMPLE_COUNT; i++)
	{
		sum += Evaluate((float)i / (float)SAMPLE_COUNT);    // その位置の値を足す
	}

	return sum / (float)(SAMPLE_COUNT + 1);     // 数で割って平均
}

// =============================================================================================================================================
// 曲線がとる値の最低値と最大値
// 中間地点を直線で結んだ形なので、両端と中間地点の位置の値だけを調べればよい
// =============================================================================================================================================
void C_EmotionCurve::GetValueRange(float& outMin, float& outMax)const
{
	outMin = Evaluate(0.0f);    // 左端の値から始める
	outMax = outMin;            // 同上

	// check：x の位置の値で、最低値と最大値を更新する関数（ラムダ式）
	auto check = [&](float x)
	{
		float y = Evaluate(x);              // その位置の値
		outMin = std::min(outMin, y);       // 最低値
		outMax = std::max(outMax, y);       // 最大値
	};

	check(1.0f);    // 右端
	// 中間地点を 1 つずつ
	for (const auto& p : points)
	{
		check(p.x);     // その位置
	}
}

// =============================================================================================================================================
// C_EmotionPersonality
// 表のキー "話者名 感情名" を作る
// =============================================================================================================================================
std::string C_EmotionPersonality::MakeEmotionKey(const std::string& speaker, EmotionType emotion)
{
	return speaker + " " + EmotionTypeToString(emotion);    // 例："CORE HAPPY"
}

// =============================================================================================================================================
// 感情の曲線（無ければ直線 y = x で作る）
// 縦軸は気分（0 〜 1）。感情ごとに自由な形にできるよう、右上がりの補正はしない
// =============================================================================================================================================
C_EmotionCurve& C_EmotionPersonality::GetCurve(const std::string& speaker, EmotionType emotion)
{
	std::string key = MakeEmotionKey(speaker, emotion);     // 表のキー

	auto it = emotionCurves.find(key);      // 探す
	// もうあれば
	if (it != emotionCurves.end())
	{
		return it->second;      // その曲線
	}

	C_EmotionCurve& curve = emotionCurves[key];     // 新しく作る
	curve.SetRange(0.0f, 1.0f, false);              // 縦は 0 ～ 1、右上がりの補正はしない
	curve.Reset();                                  // 直線 y = x
	return curve;                                   // 作った曲線
}

// =============================================================================================================================================
// セリフの感情を「気分」に変換する
// =============================================================================================================================================
float C_EmotionPersonality::ToMood(const std::string& speaker, const CharaEmotions& emotion)const
{
	auto it = emotionCurves.find(MakeEmotionKey(speaker, emotion.emotion));     // その話者 × 感情の曲線を探す

	// 感情の曲線が設定されていない場合は、セリフの程度をそのまま気分とする
	if (it == emotionCurves.end())
	{
		return std::clamp(emotion.intensity, 0.0f, 1.0f);
	}

	return std::clamp(it->second.Evaluate(emotion.intensity), 0.0f, 1.0f);      // 曲線から読み取った気分
}

// =============================================================================================================================================
// セリフの感情を「実際の効果の強さ」に変換する
// =============================================================================================================================================
float C_EmotionPersonality::ToEffectIntensity(const std::string& speaker, const CharaEmotions& emotion)const
{
	float mood = ToMood(speaker, emotion);      // 気分

	// 前向きな感情：気分が高いほど強く表れる
	if (IsPositiveEmotion(emotion.emotion))
	{
		return mood;    // 気分そのまま
	}

	// 後ろ向きな感情：気分が低いほど強く表れる
	return 1.0f - mood;
}

// =============================================================================================================================================
// 話者 × 感情の曲線がとる気分の最低値と最大値
// =============================================================================================================================================
void C_EmotionPersonality::GetMoodRange(const std::string& speaker, EmotionType emotion, float& outMin, float& outMax)const
{
	auto it = emotionCurves.find(MakeEmotionKey(speaker, emotion));     // その話者 × 感情の曲線を探す

	// 曲線が無い場合は、セリフの程度がそのまま気分になるので 0 〜 1
	if (it == emotionCurves.end())
	{
		outMin = 0.0f;      // 最低値
		outMax = 1.0f;      // 最大値
		return;             // 終わり
	}

	it->second.GetValueRange(outMin, outMax);       // 曲線の最低値と最大値
	outMin = std::clamp(outMin, 0.0f, 1.0f);        // 0 ～ 1 に収める
	outMax = std::clamp(outMax, 0.0f, 1.0f);        // 同上
}

// =============================================================================================================================================
// 気分を、曲線の最低値〜最大値の間で 0 〜 1 に置き換える
// =============================================================================================================================================
float C_EmotionPersonality::ToNormalizedMood(const std::string& speaker, const CharaEmotions& emotion)const
{
	float minMood, maxMood;                                         // 曲線の最低値と最大値
	GetMoodRange(speaker, emotion.emotion, minMood, maxMood);       // 求める

	// 曲線が平らで幅が無い場合は真ん中とする
	if (maxMood - minMood < 0.0001f)
	{
		return 0.5f;    // 真ん中
	}

	float mood = ToMood(speaker, emotion);                                      // 気分
	return std::clamp((mood - minMood) / (maxMood - minMood), 0.0f, 1.0f);      // 最低値なら 0、最大値なら 1
}

// =============================================================================================================================================
// 効果の強さを、曲線の最低値〜最大値の間で 0 〜 1 に置き換える
// =============================================================================================================================================
float C_EmotionPersonality::ToNormalizedEffect(const std::string& speaker, const CharaEmotions& emotion)const
{
	float normalized = ToNormalizedMood(speaker, emotion);                          // 置き換えた気分
	return IsPositiveEmotion(emotion.emotion) ? normalized : 1.0f - normalized;     // 前向きならそのまま、後ろ向きなら 1 - 気分
}

// =============================================================================================================================================
// ファイルから読み込む
// 書式：
//   MoodCurve : 話者名 感情名
//   Point : x y
//   （空行で区切る）
//
// 以前の書式も読み込み、感情の曲線に変換する
// ｜Curve : 話者名                （個性の曲線）
// ｜EmotionCurve : 話者名 感情名  （個性に足す値の曲線）
// 　→ 感情の曲線 = 個性の曲線 + 足す値の曲線（0 〜 1 に収める）
// 　　両方の中間地点の位置で値を計算し、新しい中間地点にする
// 　　新しい書式（MoodCurve）がある感情は、そちらを優先する
// =============================================================================================================================================
bool C_EmotionPersonality::LoadFromFile(const std::string& path)
{
	std::ifstream ifs(path);    // ファイルを開く

	// 開けなかったら
	if (!ifs)
	{
		OutputDebugStringA("emotion curve file not found (default curves are used)\n");     // 出力ウィンドウに知らせる
		return false;                                                                       // 今の曲線のまま
	}

	emotionCurves.clear();      // 今の曲線を消す

	// 以前の書式の曲線（変換用）
	std::map<std::string, C_EmotionCurve> legacyBase;       // 個性の曲線（キー：話者名）
	std::map<std::string, C_EmotionCurve> legacyOffset;     // 足す値の曲線（キー："話者名 感情名"）

	C_EmotionCurve* target = nullptr;           // 読み込み中の曲線
	std::vector<C_CurvePoint> readPoints;       // 読み込み中の中間地点

	// 読み込み中の曲線を確定させる（flush：ラムダ式。次の曲線を読み始める前と、最後に呼ぶ）
	auto flush = [&]()
	{
		// 読み込み中の曲線があれば
		if (target != nullptr)
		{
			target->SetPoints(readPoints);      // 読んだ中間地点を入れる
		}
		target = nullptr;       // 読み込み中の曲線は無し
		readPoints.clear();     // 中間地点を空にする
	};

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

		// 新しい書式の曲線の始まりなら
		if (label == "MoodCurve")
		{
			flush();    // 前の曲線を確定させる

			std::string speaker, emotionName;       // 話者名と感情名
			EmotionType emotion;                    // 変換した感情の種類
			// 両方読めて、知っている感情名なら
			if (values >> speaker >> emotionName && StringToEmotionType(emotionName, emotion))
			{
				target = &GetCurve(speaker, emotion);       // その曲線に読み込む
			}
		}
		// 以前の書式の個性の曲線なら
		else if (label == "Curve")
		{
			flush();    // 前の曲線を確定させる

			// 以前の書式：個性の曲線（0 〜 1、右上がりに補正）
			std::string speaker;
			// 話者名が読めて、その話者の曲線をまだ読んでいなければ（2 つ目からは読み飛ばす）
			if (values >> speaker && legacyBase.find(speaker) == legacyBase.end())
			{
				target = &legacyBase[speaker];      // 個性の曲線に読み込む
			}
		}
		// 以前の書式の足す値の曲線なら
		else if (label == "EmotionCurve")
		{
			flush();    // 前の曲線を確定させる

			// 以前の書式：個性に足す値の曲線（-1 〜 +1）
			std::string speaker, emotionName;
			EmotionType emotion;    // 変換した感情の種類
			// 両方読めて、知っている感情名なら
			if (values >> speaker >> emotionName && StringToEmotionType(emotionName, emotion))
			{
				C_EmotionCurve& offset = legacyOffset[MakeEmotionKey(speaker, emotion)];    // 足す値の曲線
				offset.SetRange(-1.0f, 1.0f, false);                                        // 縦は -1 ～ +1、右上がりの補正はしない
				offset.Reset();                                                             // 0 の平らな線
				target = &offset;                                                           // この曲線に読み込む
			}
		}
		// 中間地点で、読み込む曲線が決まっていれば
		else if (label == "Point" && target != nullptr)
		{
			C_CurvePoint p;     // 読んだ点
			// x と y が読めたら
			if (values >> p.x >> p.y)
			{
				readPoints.push_back(p);    // 中間地点に加える
			}
		}
	}

	flush();    // 最後の曲線を確定させる

	// ---------- 以前の書式を感情の曲線に変換する ----------
	// 個性の曲線か足す値の曲線がある話者を集める
	std::vector<std::string> legacySpeakers;
	// 個性の曲線がある話者
	for (const auto& pair : legacyBase)
	{
		legacySpeakers.push_back(pair.first);       // 話者名
	}
	// 足す値の曲線がある話者
	for (const auto& pair : legacyOffset)
	{
		std::string speaker = pair.first.substr(0, pair.first.find(' '));       // キー "話者名 感情名" の空白より前
		// まだ集めていない話者なら
		if (std::find(legacySpeakers.begin(), legacySpeakers.end(), speaker) == legacySpeakers.end())
		{
			legacySpeakers.push_back(speaker);      // 加える
		}
	}

	// 話者を 1 人ずつ
	for (const auto& speaker : legacySpeakers)
	{
		// 感情を 1 つずつ
		for (int i = 0; i < EMOTION_TYPE_COUNT; i++)
		{
			EmotionType emotion = static_cast<EmotionType>(i);      // この感情
			std::string key = MakeEmotionKey(speaker, emotion);     // 表のキー

			// 新しい書式で読み込み済みの感情はそのまま使う
			if (emotionCurves.find(key) != emotionCurves.end())
			{
				continue;
			}

			auto baseIt = legacyBase.find(speaker);     // 個性の曲線（無ければ end）
			auto offsetIt = legacyOffset.find(key);     // 足す値の曲線（無ければ end）

			// 両方の中間地点の位置を集める
			std::vector<float> xs = { 0.0f, 1.0f };
			// 個性の曲線があれば
			if (baseIt != legacyBase.end())
			{
				// その中間地点の x を加える
				for (const auto& p : baseIt->second.GetPoints()) xs.push_back(p.x);
			}
			// 足す値の曲線があれば
			if (offsetIt != legacyOffset.end())
			{
				// その中間地点の x を加える
				for (const auto& p : offsetIt->second.GetPoints()) xs.push_back(p.x);
			}
			std::sort(xs.begin(), xs.end());                                                                                        // 小さい順に並べる
			xs.erase(std::unique(xs.begin(), xs.end(), [](float a, float b) { return std::abs(a - b) < 0.001f; }), xs.end());       // ほとんど同じ位置を 1 つにまとめる（unique で前に詰め、erase で残りを消す）

			// 個性 + 足す値（0 〜 1 に収める前の値）
			auto rawSum = [&](float x)
			{
				float base = (baseIt != legacyBase.end()) ? baseIt->second.Evaluate(x) : x;             // 個性の曲線の値（無ければ y = x）
				float add = (offsetIt != legacyOffset.end()) ? offsetIt->second.Evaluate(x) : 0.0f;     // 足す値（無ければ 0）
				return base + add;                                                                      // 合計
			};

			// 隣り合う位置の間で合計が 0 や 1 をまたぐ場合、0 〜 1 に収めたところで線が折れるため、
			// またぐ位置にも中間地点を追加する（間は直線なので、またぐ位置は比率で求められる）
			std::vector<float> crossings;
			// 隣り合う 2 つの位置ごとに
			for (size_t k = 1; k < xs.size(); k++)
			{
				float x0 = xs[k - 1], x1 = xs[k];           // 左と右の位置
				float s0 = rawSum(x0), s1 = rawSum(x1);     // それぞれの合計
				// 0 と 1 のそれぞれについて
				for (float limit : { 0.0f, 1.0f })
				{
					// 左右で limit の上と下に分かれていれば（掛け算がマイナス = 符号が違う）
					if ((s0 - limit) * (s1 - limit) < 0.0f)
					{
						crossings.push_back(x0 + (x1 - x0) * (limit - s0) / (s1 - s0));     // limit になる位置を比率で求める
					}
				}
			}
			xs.insert(xs.end(), crossings.begin(), crossings.end());    // またぐ位置を加える
			std::sort(xs.begin(), xs.end());                            // 小さい順に並べ直す

			// それぞれの位置で、個性 + 足す値 を計算する
			std::vector<C_CurvePoint> points;
			// 位置を 1 つずつ
			for (float x : xs)
			{
				points.push_back({ x, std::clamp(rawSum(x), 0.0f, 1.0f) });     // 0 ～ 1 に収めた値を中間地点にする
			}

			GetCurve(speaker, emotion).SetPoints(points);       // 感情の曲線として入れる
		}
	}

	return true;    // 読み込めた
}

// =============================================================================================================================================
// ファイルへ保存する（新しい書式 MoodCurve だけで書く）
// =============================================================================================================================================
bool C_EmotionPersonality::SaveToFile(const std::string& path)const
{
	std::ofstream ofs(path);    // 書き込み用に開く（前の中身は消える）

	// 開けなかったら
	if (!ofs)
	{
		OutputDebugStringA("emotion curve file could not be written\n");    // 出力ウィンドウに知らせる
		return false;                                                       // 保存できなかった
	}

	// 曲線を 1 本ずつ
	for (const auto& pair : emotionCurves)
	{
		ofs << "MoodCurve : " << pair.first << "\n";    // "話者名 感情名"

		// 中間地点を 1 つずつ
		for (const auto& p : pair.second.GetPoints())
		{
			char buf[64];                                       // 1 行を作る場所
			sprintf_s(buf, "Point : %.3f %.3f\n", p.x, p.y);    // 小数 3 けた
			ofs << buf;                                         // 書く
		}

		ofs << "\n";    // 区切りの空行
	}

	return true;    // 保存できた
}
