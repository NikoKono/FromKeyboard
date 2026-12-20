#include "C_EmotionExpressionTable.h"       // このファイルで中身を書くクラスの宣言

// =============================================================================================================================================
// 初期化
// 8 つの感情それぞれの、動き・強さ・速さ・色を表に入れる
// =============================================================================================================================================
void C_EmotionExpressionTable::Init()
{
	// 内部的に今は直接指定している
	// 感情タイプを追加したうえで記述すると自由に追加できる
	// 動き、強度、速さ、色(R,G,B)
	presets[EmotionType::HAPPY] = { MotionType::WAVE,10.0f,2.0f,1.0f,0.8f,0.2f };           // 感情が HAPPY の場合のパラメータを指定（弾むように波打つ動きと黄色）
	presets[EmotionType::IMPATIENCE] = { MotionType::SHAKE,6.0f,4.0f,1.0f,0.2f,0.2f };      // 感情が IMPATIENCE の場合のパラメータを指定（せわしなく震える動きと赤色）
	presets[EmotionType::SAD] = { MotionType::WAVE,4.0f,0.8f,0.3f,0.4f,0.9f };              // 感情が SAD の場合のパラメータを指定（ゆっくり沈む動きと青色）
	presets[EmotionType::ANGRY] = { MotionType::SHAKE,8.0f,6.0f,0.95f,0.15f,0.1f };         // 感情が ANGRY の場合のパラメータを指定（激しく震える動きと赤色）
	presets[EmotionType::FRUSTRATED] = { MotionType::SHAKE,4.0f,3.0f,0.7f,0.2f,0.45f };     // 感情が FRUSTRATED の場合のパラメータを指定（こらえて小さく震える動きと赤紫色）
	presets[EmotionType::WORRIED] = { MotionType::WAVE,3.0f,1.2f,0.45f,0.5f,0.4f };         // 感情が WORRIED の場合のパラメータを指定（迷うように揺れる動きとくすんだ緑色）
	presets[EmotionType::LONELY] = { MotionType::WAVE,3.0f,0.6f,0.5f,0.6f,0.85f };          // 感情が LONELY の場合のパラメータを指定（ゆっくり漂う動きと淡い青色）
	presets[EmotionType::SULKY] = { MotionType::SHAKE,2.0f,1.5f,0.6f,0.35f,0.25f };         // 感情が SULKY の場合のパラメータを指定（小さくゆっくり震える動きとくすんだ茶色）
}

// =============================================================================================================================================
// 感情を受け取り、その種類の表現パラメータを、程度に合わせて強さ・速さを変えて返す
// map で感情のパラメータを探す
// =============================================================================================================================================
EmotionExpressionPreset C_EmotionExpressionTable::Resolve(const CharaEmotions& emotion)const
{
	// 指定された感情を感情コンテナから検索する
	auto it = presets.find(emotion.emotion);

	// もし最後までの間に見つからなかった場合
	if (it == presets.end())
	{
		// 空の情報を返して終了（動きは NONE、数値と色はすべて 0）
		return EmotionExpressionPreset();
	}

	// 以下：見つかった場合
	// 見つけた感情の中の動きを取得
	EmotionExpressionPreset result = it->second;

	// 動きの強さは感情の強度を基準値にかけ合わせることで
	// 強度に応じて連続的に変化するようになる
	result.baseStrength *= emotion.intensity;

	// 動きの速さも強度を反映する
	// 最低でも基準値の0.5倍を保つことで強度が0でも完全に静止しないようにしている
	result.baseSpeed *= (0.5f + emotion.intensity * 0.5f);

	// 動きを返す
	return result;
}
