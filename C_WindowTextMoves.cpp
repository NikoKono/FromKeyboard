#include "C_WindowTextMoves.h"      // このファイルで中身を書くクラスの宣言
#include <cmath>                    // sinf
#include <algorithm>                // std::min

// =============================================================================================================================================
// 震わせる
// strength：左右にずらす大きさ　speed：揺れる速さ
// =============================================================================================================================================
void C_WindowTextMoves::StartShake(float strength, float speed)
{
	state = MoveState::SHAKING;     // 状態を「震えている」へ変更
	this->strength = strength;      // 強度を指定の強度へ変更（this-> を付けると、引数ではなくメンバーの方を指す）
	this->speed = speed;            // 速さを指定の速さへ変更
	elapsedTime = 0.0f;             // 経過時間をリセットする
}

// =============================================================================================================================================
// 波打たせる
// strength：上下にずらす大きさ　speed：揺れる速さ
// =============================================================================================================================================
void C_WindowTextMoves::StartWave(float strength, float speed)
{
	state = MoveState::WAVING;      // 状態を「波打っている」へ変更
	this->strength = strength;      // 強度を指定の強度へ変更
	this->speed = speed;            // 速さを指定の速さへ変更
	elapsedTime = 0.0f;             // 経過時間をリセット
}

// =============================================================================================================================================
// フェードさせる
// speed：薄くなる速さ（strength は保存するが、Update の計算には使われない）
// =============================================================================================================================================
void C_WindowTextMoves::StartFade(float strength, float speed)
{
	state = MoveState::FADING;      // 状態を「フェードしている」へ変更
	this->strength = strength;      // 強度を保存する
	this->speed = speed;            // 速さを指定の速さへ変更
	elapsedTime = 0.0f;;            // 経過時間をリセット
}

// =============================================================================================================================================
// 震える・波打つ・フェードを同時に行う
// 動きの種類ごとに強さと速さを受け取る（強さが 0 の動きは、ずれが 0 になるので行わないのと同じ）
// =============================================================================================================================================
void C_WindowTextMoves::StartMixed(float newShakeStrength, float newShakeSpeed,
	float newWaveStrength, float newWaveSpeed,
	float newFadeStrength, float newFadeSpeed)
{
	shakeStrength = newShakeStrength;       // 震える強さ
	shakeSpeed = newShakeSpeed;             // 震える速さ
	waveStrength = newWaveStrength;         // 波打つ強さ
	waveSpeed = newWaveSpeed;               // 波打つ速さ
	fadeStrength = newFadeStrength;         // フェードの強さ（0 より大きければフェードする）
	fadeSpeed = newFadeSpeed;               // フェードの速さ

	// どの動きも強さが 0 なら止める
	bool any = (shakeStrength > 0.0f || waveStrength > 0.0f || fadeStrength > 0.0f);    // 1 つでも強さがあるか
	state = any ? MoveState::MIXED : MoveState::NONE;                                   // あれば「同時に行う」、無ければ「動きなし」
	elapsedTime = 0.0f;                                                                 // 経過時間をリセット
}

// =============================================================================================================================================
// 状態を止める
// （経過時間や強さはそのまま残る。次に Start～ を呼ぶとリセットされる）
// =============================================================================================================================================
void C_WindowTextMoves::Stop()
{
	state = MoveState::NONE;    // 状態を「該当なし」へ変更
	//elapsedTime = 0.0f;			// 経過時間をリセットする
}

// =============================================================================================================================================
// 毎フレーム呼び出す
// 今の state に応じて位置のオフセットと透明度を計算して返す
// deltaTime：1 フレームの時間（秒）　outOffset：ずらす量（ここに書き込む）　outAlpha：透明度 0～1（ここに書き込む）
// =============================================================================================================================================
void C_WindowTextMoves::Update(float deltaTime, DirectX::SimpleMath::Vector3& outOffset, float& outAlpha)
{
	elapsedTime += deltaTime;       // 経過時間を計測

	outOffset = { 0,0,0 };      // 一度位置をリセットする
	outAlpha = 1.0f;            // 一度透明度をリセットする（1 = 不透明）

	// 現在の文字の状態によって計算を切り替える
	switch (state)
	{
		// 「震えている」場合
		case MoveState::SHAKING:
			// 小刻みに左右に震える
			outOffset.x = sinf(elapsedTime * speed * 10.0f) * strength;     // sin は -1～1 をくり返すので、左右に strength まで揺れる（10 倍して速く揺らす）
			break;

		// 「波打っている」場合
		case MoveState::WAVING:
			// ゆったりと上下に波打つ
			outOffset.y = sinf(elapsedTime * speed) * strength;     // 上下に strength まで揺れる
			break;

		// 「フェードしている」場合
		case MoveState::FADING:
			// 時間経過でだんだん透明になる（減る量は 0.1 までなので、0.9 で止まる）
			outAlpha = 1.0f - std::min(elapsedTime * speed * 0.1f, 0.1f);
			break;

		// 「同時に行う」場合：それぞれの動きを足し合わせる
		case MoveState::MIXED:
			outOffset.x = sinf(elapsedTime * shakeSpeed * 10.0f) * shakeStrength;       // 左右に震える
			outOffset.y = sinf(elapsedTime * waveSpeed) * waveStrength;                 // 上下に波打つ
			// フェードの強さがあれば
			if (fadeStrength > 0.0f)
			{
				outAlpha = 1.0f - std::min(elapsedTime * fadeSpeed * 0.1f, 0.1f);       // だんだん薄くする（0.9 で止まる）
			}
			break;

		// それ以外の場合
		default:
			break;
	}
}
