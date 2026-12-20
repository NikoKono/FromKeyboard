#pragma once                // このヘッダーを 1 回だけ読み込む
#include "SimpleMath.h"     // Vector3（位置のずれ）

// =============================================================================================================================================
// C_WindowTextMoves
// テキストの継続的な揺れ・波打ち・フェードを管理するクラス
// Start～系の関数で動きを開始し、毎フレーム Update() を呼ぶことで
// 経過時間に応じた位置のオフセット・透明度を計算する
// （計算するだけで、自分では描かない。C_TextRenderer が受け取った値で文字をずらして描く）
// =============================================================================================================================================

// =============================================================================================================================================
// 列挙型：文字の動きの種類
// =============================================================================================================================================
enum class MoveState
{
	NONE,       // 動きなし
	SHAKING,    // 震える（左右に小刻みに）
	WAVING,     // 波打つ（上下にゆったり）
	FADING,     // フェード（だんだん薄くなる）
	MIXED,      // 震える・波打つ・フェードを同時に行う（複数の感情を混ぜたとき）
};

// =============================================================================================================================================
// テキスト全体の動きを計算するクラス
// 動きの種類・強さ・速さと、動き始めてからの時間を持つ
// =============================================================================================================================================
class C_WindowTextMoves
{
	private:
		MoveState state = MoveState::NONE;      // 最初の文字の動きの初期値は該当なしの NONE

		float strength = 0.0f;          // 強度（SHAKING・WAVING で、どれだけずらすか。ピクセル）
		float speed = 0.0f;             // 速さ（大きいほど速く揺れる）
		float elapsedTime = 0.0f;       // 経過時間（動き始めてからの秒数）

		// MIXED のときに使う、動きの種類ごとの強さと速さ
		float shakeStrength = 0.0f, shakeSpeed = 0.0f;      // 震える
		float waveStrength = 0.0f, waveSpeed = 0.0f;        // 波打つ
		float fadeStrength = 0.0f, fadeSpeed = 0.0f;        // フェード（強さは、フェードを行うかどうかだけに使う）

	public:
		void StartShake(float strength, float speed);       // テキストを震わせる
		void StartWave(float strength, float speed);        // テキストを波打たせる
		void StartFade(float strength, float speed);        // テキストをフェードアウトさせる（strength は計算に使われない）

		// 震える・波打つ・フェードを同時に行う（強さが 0 の動きは行わない）
		// 複数の感情を割合で混ぜたときに、それぞれの感情の動きを足し合わせて使う
		void StartMixed(float newShakeStrength, float newShakeSpeed,
			float newWaveStrength, float newWaveSpeed,
			float newFadeStrength, float newFadeSpeed);

		void Stop();    // 動きを止める

		// 毎フレーム呼び出す
		// 今の state に応じて位置のオフセットと透明度を計算して返す
		void Update(float deltaTime, DirectX::SimpleMath::Vector3& outOffset, float& outAlpha);

		// もし文字の動きが該当なしの場合
		// false, 該当がある場合は true を返す
		bool IsPlaying()const { return state != MoveState::NONE; }
};