#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "CharaEmotions.h"      // 感情の種類

#include <map>          // std::map（"話者名 感情名" → 曲線 の表）
#include <string>       // std::string
#include <vector>       // std::vector（中間地点の一覧）

// ================================================================================================================================================
// C_EmotionCurve
// 横軸(x)：セリフに設定した感情の程度（0 = つらい出来事 〜 1 = うれしい出来事）
// 縦軸(y)：曲線の値（範囲は曲線の種類によって変わる）
//
// 感情の曲線（キャラクター × 感情の種類ごとに 1 本）として使う
// ｜縦軸は気分（0 = 落ち込む 〜 1 = 明るい）。初期状態は直線 y = x
// ｜例：喜びの曲線を高くすると、少しうれしい出来事でも大きく喜ぶ
// 　　　悲しみの曲線を高くすると、相当つらい出来事でないと落ち込まない
// ｜SetRange で縦軸の範囲と、右上がりに補正するかどうかを切り替えられる
// ================================================================================================================================================

// 曲線の中間地点 1 つ分
struct C_CurvePoint
{
	float x = 0.0f;     // セリフに設定した感情の程度
	float y = 0.0f;     // 曲線の値
};

// 中間地点を直線で結んだ曲線（説明は上を参照）
class C_EmotionCurve
{
	private:
		std::vector<C_CurvePoint> points;       // 中間地点（x の小さい順。先頭は x = 0、末尾は x = 1 で固定）

		float minY = 0.0f;          // 縦軸の下限
		float maxY = 1.0f;          // 縦軸の上限
		bool monotonic = true;      // true なら右上がり（または平ら）に補正する

		float InterpolateRaw(float x)const;     // 中間地点を直線で結んだ値（右上がりの補正なし）

	public:
		C_EmotionCurve() { Reset(); }       // コンストラクタ（直線 y = x から始める）

		// 縦軸の範囲と、右上がりに補正するかどうかを設定する
		void SetRange(float newMinY, float newMaxY, bool isMonotonic);
		float GetMinY()const { return minY; }       // 縦軸の下限
		float GetMaxY()const { return maxY; }       // 縦軸の上限

		void Reset();                                                           // 初期状態に戻す（下限が 0 以上なら直線 y = x、下限がマイナスなら 0 の平らな線）
		void SetPoints(const std::vector<C_CurvePoint>& newPoints);             // 中間地点をまとめて設定する（並べ替え・範囲の補正を行う）
		const std::vector<C_CurvePoint>& GetPoints()const { return points; }    // 中間地点の一覧（書き換えはできない）

		void MovePoint(int index, float x, float y);    // 中間地点を動かす（両端は y のみ、途中は隣の点の間に収める）
		int AddPoint(float x, float y);                 // 中間地点を追加し、追加した番号を返す
		void RemovePoint(int index);                    // 中間地点を削除する（両端は削除できない）

		float Evaluate(float value)const;                           // 横軸の値から曲線の値を求める
		float GetAverage()const;                                    // グラフの平均値
		void GetValueRange(float& outMin, float& outMax)const;      // 曲線がとる値の最低値と最大値
};

// ================================================================================================================================================
// C_EmotionPersonality
// 話者 × 感情の種類ごとに「感情の曲線」を 1 本ずつ持つ
// セリフの感情の種類に合わせて曲線を選び、セリフの程度から気分（0 〜 1）を読み取る
// 話者はテキストファイルの話者タグと同じ名前（"CORE" など）で管理する
// ================================================================================================================================================
class C_EmotionPersonality
{
	private:
		std::map<std::string, C_EmotionCurve> emotionCurves;    // 感情の曲線（キー："話者名 感情名"）

		static std::string MakeEmotionKey(const std::string& speaker, EmotionType emotion);     // 表のキー "話者名 感情名" を作る

	public:
		// 感情の曲線（無ければ直線 y = x で作る）
		C_EmotionCurve& GetCurve(const std::string& speaker, EmotionType emotion);

		// セリフの感情を「気分」に変換する（その感情の曲線から、セリフの程度の位置の値を読み取る。0 〜 1）
		float ToMood(const std::string& speaker, const CharaEmotions& emotion)const;

		// セリフの感情を「実際の効果の強さ」に変換する
		// 前向きな感情は気分の高さ、後ろ向きな感情は気分の低さ（1 - 気分）がそのまま強さになる
		float ToEffectIntensity(const std::string& speaker, const CharaEmotions& emotion)const;

		// 話者 × 感情の曲線がとる気分の最低値と最大値（曲線が無ければ 0 〜 1）
		void GetMoodRange(const std::string& speaker, EmotionType emotion, float& outMin, float& outMax)const;

		// 気分を、その話者 × 感情の曲線の最低値〜最大値の間で 0 〜 1 に置き換えた値
		// （最低値なら 0、最大値なら 1。曲線が平らなら 0.5）
		// 表情テクスチャや感情エフェクトは、この値で選ぶことで、曲線の範囲が狭くても全部の表情を使える
		float ToNormalizedMood(const std::string& speaker, const CharaEmotions& emotion)const;

		// 効果の強さを、曲線の最低値〜最大値の間で 0 〜 1 に置き換えた値
		// 前向きな感情は置き換えた気分そのもの、後ろ向きな感情は 1 - 置き換えた気分
		float ToNormalizedEffect(const std::string& speaker, const CharaEmotions& emotion)const;

		bool LoadFromFile(const std::string& path);         // ファイルから読み込む（開けなければ false）
		bool SaveToFile(const std::string& path)const;      // ファイルへ保存する（書けなければ false）
};
