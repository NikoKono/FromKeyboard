#pragma once                                // このヘッダーを 1 回だけ読み込む
#include "CharaEmotions.h"                  // 感情の種類
#include "C_EmotionCurve.h"                 // 個性の曲線（C_EmotionPersonality：程度 → 気分・効果の強さ）
#include "C_EmotionExpressionTable.h"       // 感情 → 動き・色 の表
#include "C_VoiceAnimationSettings.h"       // 感情 → 会話SEの速さ・アニメーション の設定
#include "C_WindowTextMoves.h"              // セリフ全体の動き

#include <string>       // std::string
#include <vector>       // std::vector

// ================================================================================================================================================
// C_EmotionMix
// 1 つのセリフに、複数の感情を割合（パーセント）で設定する
// （例）悔しさ 50%、怒り 40%、悩み 10% … 同じ「泣いている」でも、悔し泣きと寂し泣きを区別できる
//
// ｜割合の合計は 100 でなくてもよい（合計に対する割合として扱う）
// ｜セリフの程度（0 = つらい出来事 〜 1 = うれしい出来事）は、全部の感情で共通の 1 つの値
// ｜一番割合が大きい感情を「主な感情」とし、1 つしか選べないもの（エフェクトの画像・アニメーション）に使う
//
// テキストファイルの書式（[感情タグ] の中身）
//   1 つだけ    ：HAPPY:0.58                          … HAPPY 100%（以前の書式と同じ）
//   複数を混ぜる：FRUSTRATED=50,ANGRY=40,WORRIED=10:0.30 … 感情名=割合 をカンマで並べ、最後に :程度
//
// 混ぜ方
//   気分・表情     … 感情ごとに曲線から読み取った値を、割合で重み付けして平均する
//   文字の色       … 感情ごとの色を、割合で混ぜる
//   文字の動き     … 感情ごとの動き（震える・波打つ・フェード）を、割合を掛けて足し合わせる
//   会話SEの速さ   … 感情ごとの速さを、割合で重み付けして平均する
// ================================================================================================================================================

// 感情 1 つ分の割合
struct C_EmotionPart
{
	EmotionType type = EmotionType::HAPPY;      // 感情の種類
	float percent = 100.0f;                     // 割合（パーセント）
	float value = -1.0f;                        // この感情だけの程度（マイナスならセリフの程度 C_EmotionMix::value を使う。前のセリフから持ち越した余韻は、そのときの程度をここに持つ）
};

// 1 つのセリフの感情（複数の感情を割合で混ぜたもの）
struct C_EmotionMix
{
	std::vector<C_EmotionPart> parts;       // 混ぜる感情（空なら感情なし）
	float value = 0.5f;                     // セリフの程度（0 = つらい出来事 〜 1 = うれしい出来事）

	bool Empty()const { return TotalPercent() <= 0.0f; }    // 感情が設定されていないか
	float TotalPercent()const;                              // 割合の合計
	float Weight(int index)const;                           // 割合を 0 〜 1 にした値（合計に対する割合）
	EmotionType Dominant()const;                            // 主な感情（一番割合が大きい感情）
	bool Contains(EmotionType type)const;                   // その感情が含まれているか
	CharaEmotions Single(int index)const;                   // index 番目の感情を、程度付きの 1 つの感情として取り出す
	float PartValue(int index)const;                        // index 番目の感情の程度（個別の程度が無ければセリフの程度）

	// 感情を足す（同じ種類がすでにあれば割合を足し、程度は割合で重み付けして平均する）
	void AddPart(EmotionType type, float percent, float partValue);
};

// 混ぜた結果の、文字の色と動き
struct C_BlendedExpression
{
	float colorR = 0.0f, colorG = 0.0f, colorB = 0.0f;                                                      // 混ぜた文字の色
	float shakeStrength = 0.0f, shakeSpeed = 0.0f;                                                          // 震える動き
	float waveStrength = 0.0f, waveSpeed = 0.0f;                                                            // 波打つ動き
	float fadeStrength = 0.0f, fadeSpeed = 0.0f;                                                            // フェード
	bool HasMotion()const { return shakeStrength > 0.0f || waveStrength > 0.0f || fadeStrength > 0.0f; }    // どれか 1 つでも動きがあるか
};

// ---------- テキストファイルの感情タグの読み書き ----------

// 感情タグの中身（"HAPPY:0.58" や "FRUSTRATED=50,ANGRY=40:0.30"）を読み取る。読み取れたら true
bool ParseEmotionTag(const std::string& inner, C_EmotionMix& outMix);

// 感情タグの中身を作る（感情が 1 つで 100% なら、以前と同じ "HAPPY:0.58" の形で書く）
std::string MakeEmotionTag(const C_EmotionMix& mix);

// ---------- 混ぜ方の計算 ----------

// 気分（感情ごとの曲線の値を、割合で重み付けして平均。0 〜 1）
float BlendMood(const C_EmotionMix& mix, const std::string& speaker, const C_EmotionPersonality& personality);

// 曲線の最低値〜最大値で 0 〜 1 に置き換えた気分（表情テクスチャを選ぶのに使う）
float BlendNormalizedMood(const C_EmotionMix& mix, const std::string& speaker, const C_EmotionPersonality& personality);

// 文字の色と動き（感情ごとに曲線を通した効果の強さで求め、割合で混ぜる）
C_BlendedExpression BlendExpression(const C_EmotionMix& mix, const std::string& speaker,
	const C_EmotionPersonality& personality, const C_EmotionExpressionTable& table);

// 混ぜた動きを、文字全体の動きに設定する
void ApplyBlendedMotion(C_WindowTextMoves& moves, const C_BlendedExpression& expr);

// 会話SEの速さ（効果の強さが threshold 以上の感情はその感情の速さ、未満は「感情なし」の速さとして、割合で平均する）
float BlendVoiceSpeed(const C_EmotionMix& mix, const std::string& speaker, const C_EmotionPersonality& personality,
	C_VoiceAnimationSettings& voiceSettings, float threshold);
