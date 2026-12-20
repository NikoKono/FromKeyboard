#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "CharaEmotions.h"      // 感情（種類と程度）
#include <string>               // std::string（ParseInlineDecorations）
#include <vector>               // std::vector（同上）

// =================================================================
// テキストの装飾処理
// 文章の中の特定の範囲に対する装飾情報
//
// 範囲（何文字目から何文字分か）と、その範囲に付ける見た目・感情を指定する
// ｜文字の番号は [br] を除いた、セリフ全体での通し番号（0 から）
// ｜色・大きさ・感情は、それぞれ付けるかどうかを選べる
// ｜感情を付けた範囲は、その感情の動き（震える・波打つなど）と色になる
// =================================================================
struct C_TextDecoration
{
	int startIndex = 0;     // 装飾を開始する文字位置
	int length = 0;         // 何文字分装飾するか

	bool hasColor = true;       // 色を指定するか
	float colorR = 1.0f;        // 色（赤。0～1）
	float colorG = 1.0f;        // 緑
	float colorB = 1.0f;        // 青

	bool hasSize = true;    // 大きさを指定するか
	int fontSize = 32;      // フォントサイズ

	// 文字の揺れ（感情とは別に、動きを直接指定する）
	// 感情も付けている場合は、こちらの揺れを優先する（色を直接指定したときと同じ考え方）
	bool hasMotion = false;         // 揺れを付けるか
	int motionType = 1;             // 揺れの種類：1 = 震える、2 = 波打つ、3 = 点滅（C_TextChar::motion と同じ番号）
	float motionStrength = 4.0f;    // 揺れの強さ（ピクセル。点滅は使わない）
	float motionSpeed = 3.0f;       // 揺れの速さ

	bool hasEmotion = false;    // 感情を付けるか
	CharaEmotions emotion;      // 付ける感情の種類と程度（程度は 0 = つらい出来事 〜 1 = うれしい出来事）

	// セリフ全体の感情（自動）との優先度
	// false：手動の設定と自動の感情を足して平均した値にする（両方が設定している項目だけ）
	// true ：この範囲では自動の感情をリセットし、手動の設定だけを使う
	bool resetAuto = false;

	int EndIndex()const { return startIndex + length - 1; }     // 範囲の最後の文字の番号
};

// セリフ本文から範囲の装飾タグ {e=HAPPY:0.8,c=255:0:0,s=40,m=SHAKE:4:3}文字{/} を取り除き、装飾の一覧として取り出す
// raw：ファイルに書かれた本文　outText：タグを除いた本文（[br] は残す）　outDecos：取り出した装飾の一覧
// 中身は C_ConversationScene.cpp（プロローグ・会話・ゲーム中のセリフで同じ書き方を使う）
void ParseInlineDecorations(const std::string& raw, std::string& outText, std::vector<C_TextDecoration>& outDecos);
