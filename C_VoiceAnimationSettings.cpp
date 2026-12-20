#include "C_VoiceAnimationSettings.h"       // このファイルで中身を書くクラスの宣言

#include <algorithm>    // std::remove / std::clamp / std::max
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
// { 声の速さ, アニメーション名, アニメーションの速度倍率 }
// =============================================================================================================================================
void C_VoiceAnimationSettings::InitDefaults()
{
	neutral = { 1.0f, "Idle", 1.0f };                               // 感情なし：等速の声、待機
	emotions[EmotionType::HAPPY] = { 1.25f, "Happy", 1.3f };        // 喜び：少し高く速い声、弾む
	emotions[EmotionType::IMPATIENCE] = { 1.5f, "Move", 2.0f };     // 焦り：早口、せわしなく動く
	emotions[EmotionType::SAD] = { 0.75f, "Idle", 0.5f };           // 悲しみ：低く遅い声、ゆっくりした待機
	emotions[EmotionType::ANGRY] = { 1.15f, "Move", 1.6f };         // 怒り：少し速い声、激しく動く
	emotions[EmotionType::FRUSTRATED] = { 0.95f, "Idle", 0.8f };    // 悔しさ：少し低い声、こらえるような待機
	emotions[EmotionType::WORRIED] = { 0.85f, "Idle", 0.6f };       // 悩み：低めの声、ゆっくりした待機
	emotions[EmotionType::LONELY] = { 0.8f, "Idle", 0.5f };         // 寂しさ：低く遅い声、ゆっくりした待機
	emotions[EmotionType::SULKY] = { 0.9f, "Idle", 0.7f };          // 不機嫌：少し低い声、むすっとした待機

	animationIntervals.clear();     // 素材ごとの秒数は無し（C_Speaker に登録したときの秒数を使う）
}

// =============================================================================================================================================
// ファイルから読み込む
// 書式：
//   Setting : NONE（または感情名）
//   VoiceSpeed : 1.00
//   Animation : Idle
//   AnimSpeed : 1.00
//   （空行で区切る）
//   AnimInterval : アニメーション名 1コマの秒数
// =============================================================================================================================================
bool C_VoiceAnimationSettings::LoadFromFile(const std::string& path)
{
	std::ifstream ifs(path);    // ファイルを開く

	// 開けなかったら
	if (!ifs)
	{
		OutputDebugStringA("voice animation settings file not found (default values are used)\n");      // 出力ウィンドウに知らせる
		return false;                                                                                   // 初期値のまま
	}

	C_VoiceAnimSetting* target = nullptr;       // 読み込み中の設定

	std::string line;       // 読んだ 1 行
	// 1 行ずつ読む
	while (std::getline(ifs, line))
	{
		size_t colon = line.find(':');      // ":" の位置
		// ":" が無い行（空行など）なら
		if (colon == std::string::npos)
		{
			continue;       // 飛ばす
		}

		std::string label = line.substr(0, colon);                                  // ":" より前（ラベル）
		label.erase(std::remove(label.begin(), label.end(), ' '), label.end());     // 空白を取り除く（remove で後ろに寄せ、erase で消す）
		std::istringstream values(line.substr(colon + 1));                          // ":" より後ろ（値）を読むためのストリーム

		// 設定の始まりなら
		if (label == "Setting")
		{
			std::string name;       // 感情名
			values >> name;         // 読む

			EmotionType emotion;    // 変換した感情の種類
			// 感情なしなら
			if (name == "NONE")
			{
				target = &neutral;      // 感情なしの設定に読み込む
			}
			// 知っている感情名なら
			else if (StringToEmotionType(name, emotion))
			{
				target = &emotions[emotion];    // その感情の設定に読み込む
			}
			// それ以外なら
			else
			{
				target = nullptr;       // 知らない感情名は読み飛ばす
			}
		}
		// 声の速さで、読み込む先が決まっていれば
		else if (label == "VoiceSpeed" && target != nullptr)
		{
			float speed;    // 読んだ値
			// 読めたら
			if (values >> speed)
			{
				target->voiceSpeed = std::clamp(speed, 0.25f, 2.0f);    // 0.25 ～ 2.0 に収める
			}
		}
		// アニメーション名で、読み込む先が決まっていれば
		else if (label == "Animation" && target != nullptr)
		{
			std::string name;       // 読んだ名前
			// 読めたら
			if (values >> name)
			{
				target->animation = name;       // アニメーション名
			}
		}
		// アニメーションの速度倍率で、読み込む先が決まっていれば
		else if (label == "AnimSpeed" && target != nullptr)
		{
			float speed;    // 読んだ値
			// 読めたら
			if (values >> speed)
			{
				target->animSpeed = std::max(speed, 0.05f);     // 0.05 より小さくしない
			}
		}
		// 素材ごとの 1 コマの秒数なら
		else if (label == "AnimInterval")
		{
			std::string name;       // アニメーション名
			float interval;         // 1 コマの秒数
			// 名前と秒数が読めたら
			if (values >> name >> interval)
			{
				animationIntervals[name] = std::max(interval, 0.01f);       // 0.01 秒より短くしない
			}
		}
	}

	return true;    // 読み込めた
}

// =============================================================================================================================================
// ファイルへ保存する（LoadFromFile と同じ書式）
// =============================================================================================================================================
bool C_VoiceAnimationSettings::SaveToFile(const std::string& path)const
{
	std::ofstream ofs(path);    // 書き込み用に開く（前の中身は消える）

	// 開けなかったら
	if (!ofs)
	{
		OutputDebugStringA("voice animation settings file could not be written\n");     // 出力ウィンドウに知らせる
		return false;                                                                   // 保存できなかった
	}

	// writeSetting：設定 1 つ分を書く関数（ラムダ式。[&] で ofs をそのまま使う）
	auto writeSetting = [&](const char* name, const C_VoiceAnimSetting& s)
	{
		char buf[128];                                          // 数字を文字にする場所
		ofs << "Setting : " << name << "\n";                    // 設定の名前
		sprintf_s(buf, "VoiceSpeed : %.2f\n", s.voiceSpeed);    // 小数 2 けたにする
		ofs << buf;                                             // 声の速さ
		ofs << "Animation : " << s.animation << "\n";           // アニメーション名
		sprintf_s(buf, "AnimSpeed : %.2f\n", s.animSpeed);      // 小数 2 けたにする
		ofs << buf;                                             // アニメーションの速度倍率
		ofs << "\n";                                            // 区切りの空行
	};

	writeSetting("NONE", neutral);      // 感情なし

	// 感情ごとの設定を 1 つずつ
	for (const auto& pair : emotions)
	{
		writeSetting(EmotionTypeToString(pair.first), pair.second);     // 感情名と設定
	}

	// 素材ごとの秒数を 1 つずつ
	for (const auto& pair : animationIntervals)
	{
		char buf[128];                                                                  // 1 行を作る場所
		sprintf_s(buf, "AnimInterval : %s %.3f\n", pair.first.c_str(), pair.second);    // 名前と、小数 3 けたの秒数
		ofs << buf;                                                                     // 書く
	}

	return true;    // 保存できた
}
