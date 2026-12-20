#pragma once    // このヘッダーを 1 回だけ読み込む

// ===================================================================================
// 一文字ごとの個性
// 文字そのものと、色・大きさ・動きを 1 文字分まとめたもの（C_TextRenderer がこれを並べて描く）
// ===================================================================================
struct C_TextChar
{
	wchar_t character;      // どんな文字か（ワイド文字 1 つ）
	float colorR = 1.0f;    // 色（赤。0～1）
	float colorG = 1.0f;    // 緑
	float colorB = 1.0f;    // 青
	int fontSize = 32;      // フォントサイズ

	// この文字だけの動き（範囲に感情を付けたときに使う）
	// 0 = なし、1 = 震える、2 = 波打つ、3 = 点滅（MotionType の NONE / SHAKE / WAVE / FADE と同じ並び）
	int motion = 0;
	float motionStrength = 0.0f;    // 動きの強さ（ピクセル）
	float motionSpeed = 0.0f;       // 動きの速さ

	// 動きの混ぜ方（手動の範囲の感情と、セリフ全体の感情による自動の動きを平均するときに使う）
	// 実際のずれ = セリフ全体の動き × autoMotionWeight + この文字だけの動き × manualMotionWeight
	// ｜範囲の設定なし　　　　：auto 1.0 / manual 1.0（自動の動きだけ）
	// ｜両方ある（平均）　　　：auto 0.5 / manual 0.5
	// ｜範囲でリセットした　　：auto 0.0 / manual 1.0（手動の動きだけ）
	float autoMotionWeight = 1.0f;
	float manualMotionWeight = 1.0f;

	// コンストラクタ
	// 生成時に文字自身がどんな状態で生成されるかを指定する
	// {}を使った初期化(集成体初期化)で
	// コンパイルエラーが起きることがあるため明示的に定義している
	// 集成体とは普通の構造体のこと
	// 初期値が定められていると初期化がうまくいかない場合があるためコンストラクタを作ることで認識できるようにしている
	// c：文字　r・g・b：色　size：フォントサイズ（動きはすべて初期値のまま）
	C_TextChar(wchar_t c, float r, float g, float b, int size)
		: character(c), colorR(r), colorG(g), colorB(b), fontSize(size)
	{}
};