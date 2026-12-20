#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "C_EmotionMix.h"       // 複数の感情を割合で混ぜたもの

#include <map>          // std::map（感情 → 余韻の設定 の表）
#include <string>       // std::string

// ================================================================================================================================================
// C_EmotionResidue
// 感情の余韻（感情のグラデーション）
// キャラクターの感情は 1 つのセリフで切り替わらず、前のセリフの感情が少しずつ薄れながら次のセリフにも残る
// （例）怒ったあとにうれしいことがあっても、すぐには機嫌が直らず、不機嫌さ・腑に落ちない感じがしばらく残る
//
// 感情ごとの設定
// ｜persistence（残りやすさ）：次のセリフに何割残るか（0 = 残らない 〜 1 = 弱まらない）
// ｜lingerAs（余韻の感情）   ：残るときに何の感情になるか（怒り → 不機嫌 など。同じ感情のままでもよい）
//
// 処理の流れ（話者ごとに、セリフを最初から順番にたどって計算する）
//   1. 前のセリフまでの感情（実際の感情）を、感情ごとの残りやすさで弱め、余韻の感情に置き換える（Carry）
//   2. そのセリフに書かれた感情（合計 100%）に、余韻を足し合わせる（Combine）
//   3. 足し合わせたものを「そのセリフの実際の感情」とし、次のセリフの計算に使う
//   ※ 余韻は、そのときの程度（つらい出来事 〜 うれしい出来事）をそのまま持ち越す
//   ※ 弱まって dropPercent 未満になった余韻は消す
// ================================================================================================================================================

// 感情 1 つ分の余韻の設定
struct C_ResidueSetting
{
	float persistence = 0.5f;                       // 残りやすさ（次のセリフに何割残るか）
	EmotionType lingerAs = EmotionType::HAPPY;      // 余韻になったときの感情
};

// 感情の余韻の計算と設定（説明は上を参照）
class C_EmotionResidue
{
	private:
		bool enabled = true;                                    // 余韻を使うか（false なら、セリフに書かれた感情だけになる）
		float dropPercent = 5.0f;                               // この割合（%）未満に弱まった余韻は消す
		std::map<EmotionType, C_ResidueSetting> settings;       // 感情ごとの設定

	public:
		void InitDefaults();    // 初期値を設定する

		bool& Enabled() { return enabled; }                                         // 余韻を使うか（& なので、ImGui から直接書き換えられる）
		float& DropPercent() { return dropPercent; }                                // 消す割合（同上）
		C_ResidueSetting& Get(EmotionType emotion) { return settings[emotion]; }    // その感情の設定（無ければ初期値で作られる）

		// 前のセリフまでの実際の感情から、次のセリフに持ち越す余韻を作る
		// （割合を残りやすさで弱め、感情を余韻の感情に置き換える。程度はそのまま持ち越す）
		C_EmotionMix Carry(const C_EmotionMix& previous)const;

		// セリフに書かれた感情（合計 100% にそろえる）と余韻を足し合わせ、実際の感情を作る
		static C_EmotionMix Combine(const C_EmotionMix& lineMix, const C_EmotionMix& residue);

		bool LoadFromFile(const std::string& path);         // ファイルから読み込む（開けなければ false）
		bool SaveToFile(const std::string& path)const;      // ファイルへ保存する（書けなければ false）
};
