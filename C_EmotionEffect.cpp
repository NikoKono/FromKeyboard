#include "C_EmotionEffect.h"    // このファイルで中身を書くクラスの宣言
#include "C_StringUtil.h"

#include <algorithm>        // std::find / std::remove / std::max / std::min / std::clamp / std::sort / std::transform
#include <cctype>           // ::tolower（小文字にする）
#include <cmath>            // fmodf（割った余り）
#include <cstdio>           // sprintf_s
#include <cstdlib>          // std::strtod / std::atoi（文字を数字にする）
#include <filesystem>       // フォルダの中のファイルを探す
#include <fstream>          // ファイルの読み書き
#include <sstream>          // std::istringstream（1 行の値を読む）

// NOMINMAX がまだ決められていなければ
#ifndef NOMINMAX
#define NOMINMAX		// Windows.h の min / max マクロが std::max と衝突しないようにする
#endif
#include <Windows.h>    // OutputDebugStringA

// このファイルの中だけで使う関数
namespace
{
	// =============================================================================================================================================
	// 終わり方を保存用の名前にする
	// =============================================================================================================================================
	const char* EndTypeToString(C_EmotionEffect::EndType type)
	{
		// 終わり方で分ける
		switch (type)
		{
			// 繰り返すなら
			case C_EmotionEffect::EndType::Loop:
				return "LOOP";
			// 最後で止まるなら
			case C_EmotionEffect::EndType::Hold:
				return "HOLD";
			// 1 回で消えるなら（それ以外も）
			default:
				return "ONCE";
		}
	}

	// =============================================================================================================================================
	// 保存用の名前から終わり方にする（知らない名前なら 1 回で消える）
	// =============================================================================================================================================
	C_EmotionEffect::EndType StringToEndType(const std::string& name)
	{
		// 繰り返すなら
		if (name == "LOOP")
		{
			return C_EmotionEffect::EndType::Loop;
		}
		// 最後で止まるなら
		if (name == "HOLD")
		{
			return C_EmotionEffect::EndType::Hold;
		}
		return C_EmotionEffect::EndType::Once;      // 1 回で消える
	}

	// =============================================================================================================================================
	// 数字として読めるか（ルールの行が新しい書式か、以前の書式かを見分けるため）
	// =============================================================================================================================================
	bool IsNumber(const std::string& s)
	{
		// 空なら
		if (s.empty())
		{
			return false;       // 数字ではない
		}
		char* end = nullptr;                    // 読み終わった位置
		std::strtod(s.c_str(), &end);           // 数字として読んでみる
		return end != nullptr && *end == '\0';  // 最後まで読めたら数字
	}
}

// =============================================================================================================================================
// モデルと、モーションが入ったフォルダを読み込む
// 1. 見本のモデルを読み込み、パーツの表示名を一覧にする
// 2. フォルダの中の motion3.json を読み込み、見本のモデルで ID を番号に直す
// 　 モデルに無い ID を動かすモーション（スライムのものなど）は使わない
// 3. 重ね掛けにすぐ使えるよう、モデルを 2 つ読み込んでおく
// =============================================================================================================================================
bool C_EmotionEffect::Init(const std::string& model3JsonPath, const std::string& motionFolder)
{
	namespace fs = std::filesystem;     // std::filesystem を fs と短く書けるようにする

	Uninit();                       // 前に読み込んだものを解放する
	modelPath = model3JsonPath;     // モデルのパスを覚える（重ね掛けのモデルを読み込むときに使う）

	// ---------- 1. 見本のモデル ----------
	templateModel = std::make_unique<C_Live2DModel>();     // 作る
	// 読み込めなければ
	if (!templateModel->Load(modelPath))
	{
		lastError = "エフェクトのモデルを読み込めません: " + templateModel->GetLastError();     // 理由を覚える
		OutputDebugStringA((lastError + "\n").c_str());                                         // 出力ウィンドウに知らせる
		templateModel.reset();                                                                  // 使わない
		return false;                                                                           // 失敗
	}
	// パーツを 1 つずつ
	for (int i = 0; i < templateModel->GetPartCount(); i++)
	{
		partNames.push_back(templateModel->GetPartName(i));     // 表示名を一覧に加える
	}

	// ---------- 2. モーション ----------
	std::vector<fs::path> files;        // 見つかった motion3.json
	std::error_code ec;                 // エラーの受け皿（例外を出さずにここへ入れてもらう）
	// フォルダの中を 1 つずつ（サブフォルダは見ない）
	for (const auto& entry : fs::directory_iterator(motionFolder, ec))
	{
		const std::string fileName = entry.path().filename().string();      // ファイル名
		const std::string suffix = ".motion3.json";                         // モーションのファイル名の終わり
		// ファイルで、名前が .motion3.json で終われば
		if (entry.is_regular_file() && fileName.size() > suffix.size() && StringUtil::ToLower(fileName.substr(fileName.size() - suffix.size())) == suffix)
		{
			files.push_back(entry.path());      // 加える
		}
	}
	std::sort(files.begin(), files.end());      // 毎回同じ順番になるよう、名前順に並べる

	// ファイルを 1 つずつ
	for (const auto& file : files)
	{
		C_Live2DMotion motion;      // モーション
		// 読み込めなければ
		if (!motion.Load(file.string()))
		{
			continue;       // 飛ばす
		}
		motion.Bind(*templateModel);        // ID をエフェクトのモデルの番号に直す
		// モデルに無い ID を動かすか、何も動かさないなら（スライム用のモーションなど）
		if (!motion.GetMissingIds().empty() || motion.GetCurveCount() == 0)
		{
			continue;       // エフェクトには使わない
		}
		motionNames.push_back(motion.GetName());        // 名前を一覧に加える
		motions[motion.GetName()] = motion;             // 名前で探せるようにする
	}

	// ---------- 3. 重ね掛け用のモデルを先に読み込んでおく ----------
	// 最初のエフェクトを出した瞬間に、読み込みで止まらないようにする
	// 2 つ分
	for (int i = 0; i < 2; i++)
	{
		std::unique_ptr<C_Live2DModel> model = TakeModel();     // 読み込む
		// 読み込めたら
		if (model)
		{
			freeModels.push_back(std::move(model));     // 使っていないモデルとして取っておく（std::move：持ち主を移す）
		}
	}

	lastError.clear();      // 成功
	return true;            // 読み込めた
}

// =============================================================================================================================================
// モデルとモーションを解放する
// =============================================================================================================================================
void C_EmotionEffect::Uninit()
{
	players.clear();            // 再生中のもの（中のモデルも解放される）
	freeModels.clear();         // 使っていないモデル
	templateModel.reset();      // 見本のモデル
	motions.clear();            // モーション
	motionNames.clear();        // モーションの名前
	partNames.clear();          // パーツの名前
}

// =============================================================================================================================================
// 保存ファイルにエフェクトが無いときの、初期のエフェクトとルール
// ｜モーションごとに 1 つのエフェクトを作る（AddEffect）
// ｜感情のルール：楽しい → 吹き出し付きのハート、焦り → 吹き出し付きのびっくり（あれば）。ほかは出さない
// ｜ルールの有効・しきい値は、読み込んだ値（以前の書式のファイルなど）をそのまま残す
// =============================================================================================================================================
void C_EmotionEffect::MakeDefaultEffects()
{
	// すでにエフェクトがあれば
	if (!effects.empty())
	{
		return;     // 何もしない
	}

	// モーションを 1 つずつ
	for (const auto& motionName : motionNames)
	{
		int index = AddEffect(motionName);              // エフェクトを作る
		effects[index].endType = EndType::Hold;         // 初めは「最後で止まる」（次のセリフまで出たまま。1 回で消えると短くて見落としやすい）
	}

	// 感情ごとの初期のエフェクト（その名前のエフェクトがあるときだけ）
	const std::pair<EmotionType, const char*> defaults[] = {
		{ EmotionType::HAPPY, "HeartBubble" },              // 楽しい：吹き出し付きのハート
		{ EmotionType::IMPATIENCE, "ExclamationBubble" },   // 焦り：吹き出し付きのびっくり
	};
	// 初期の対応を 1 つずつ
	for (const auto& pair : defaults)
	{
		C_EmotionRule& rule = emotionRules[pair.first];     // その感情のルール
		// まだエフェクトが決まっておらず、そのエフェクトがあれば
		if (rule.effects.empty() && FindEffect(pair.second) != nullptr)
		{
			rule.effects.push_back(pair.second);        // 出す
		}
	}
}

// =============================================================================================================================================
// モーションからエフェクトを 1 つ作って加える
// ｜名前はモーションの名前（同じ名前があれば _2、_3 … を付ける）
// ｜表示するパーツは、名前の頭がパーツ名と同じもの（HeartAppear → Heart）と、名前に Bubble が入っていれば吹き出し（Bubble）
// 　（あとからツールで選び直せる。初めに見当を付けておくだけ）
// 戻り値は加えた番号
// =============================================================================================================================================
int C_EmotionEffect::AddEffect(const std::string& motionName)
{
	C_EffectDef def;                // 作るエフェクト
	def.motion = motionName;        // モーション

	// 名前：同じ名前が無くなるまで番号を付ける
	def.name = motionName.empty() ? "Effect" : motionName;      // まずはモーションの名前
	// 同じ名前がある間
	for (int n = 2; FindEffect(def.name) != nullptr; n++)
	{
		def.name = motionName + "_" + std::to_string(n);        // 番号を付ける
	}

	// 表示するパーツの見当を付ける
	const std::string lowerMotion = StringUtil::ToLower(motionName);        // 小文字にしたモーションの名前
	// パーツを 1 つずつ
	for (const auto& part : partNames)
	{
		const std::string lowerPart = StringUtil::ToLower(part);            // 小文字にしたパーツの名前
		const bool headMatches = !lowerPart.empty() && lowerMotion.rfind(lowerPart, 0) == 0;                        // モーションの名前がパーツの名前で始まるか（rfind(…, 0) == 0：先頭にある）
		const bool isBubble = (lowerPart == "bubble" && lowerMotion.find("bubble") != std::string::npos);           // 吹き出しのパーツで、名前に bubble が入っているか
		// どちらかなら
		if (headMatches || isBubble)
		{
			def.parts.push_back(part);      // 表示する
		}
	}

	effects.push_back(def);                         // 一覧に加える
	return static_cast<int>(effects.size()) - 1;    // 加えた番号
}

// =============================================================================================================================================
// エフェクトを消す（ルールからも外し、再生中なら止める）
// =============================================================================================================================================
void C_EmotionEffect::RemoveEffect(int index)
{
	// 範囲の外なら
	if (index < 0 || index >= static_cast<int>(effects.size()))
	{
		return;     // 何もしない
	}

	const std::string name = effects[index].name;       // 消すエフェクトの名前
	// ルールを 1 つずつ
	for (auto& pair : emotionRules)
	{
		auto& list = pair.second.effects;                                       // そのルールのエフェクト
		list.erase(std::remove(list.begin(), list.end(), name), list.end());    // 同じ名前を取り除く（remove で後ろに寄せて、erase で消す）
	}
	// 再生中のものを後ろから 1 つずつ（消しても番号がずれないように後ろから）
	for (size_t i = players.size(); i-- > 0;)
	{
		// 消すエフェクトなら
		if (players[i].effectName == name)
		{
			StopPlayer(i);      // 止める
		}
	}
	effects.erase(effects.begin() + index);     // 一覧から消す
}

// =============================================================================================================================================
// 名前を変える（ルール・再生中のものの名前も合わせて変える。空や、ほかと同じ名前なら変えない）
// =============================================================================================================================================
void C_EmotionEffect::RenameEffect(int index, const std::string& newName)
{
	// 範囲の外か、空の名前か、ほかと同じ名前なら
	if (index < 0 || index >= static_cast<int>(effects.size()) || newName.empty() || FindEffect(newName) != nullptr)
	{
		return;     // 変えない
	}

	const std::string oldName = effects[index].name;    // 前の名前
	effects[index].name = newName;                      // 変える
	// ルールを 1 つずつ
	for (auto& pair : emotionRules)
	{
		// そのルールのエフェクトを 1 つずつ
		for (auto& name : pair.second.effects)
		{
			// 前の名前なら
			if (name == oldName)
			{
				name = newName;     // 新しい名前にする
			}
		}
	}
	// 再生中のものを 1 つずつ
	for (auto& player : players)
	{
		// 前の名前なら
		if (player.effectName == oldName)
		{
			player.effectName = newName;    // 新しい名前にする
		}
	}
}

// =============================================================================================================================================
// 名前からエフェクトの設定を探す（無ければ nullptr）
// =============================================================================================================================================
const C_EmotionEffect::C_EffectDef* C_EmotionEffect::FindEffect(const std::string& name) const
{
	// エフェクトを 1 つずつ
	for (const auto& def : effects)
	{
		// 同じ名前なら
		if (def.name == name)
		{
			return &def;        // 見つかった
		}
	}
	return nullptr;     // 無い
}

// =============================================================================================================================================
// 使っていないモデルを 1 つ取り出す（無ければ読み込む。読み込めなければ nullptr）
// =============================================================================================================================================
std::unique_ptr<C_Live2DModel> C_EmotionEffect::TakeModel()
{
	// 使っていないモデルがあれば
	if (!freeModels.empty())
	{
		std::unique_ptr<C_Live2DModel> model = std::move(freeModels.back());     // 最後のものを取り出す
		freeModels.pop_back();                                                  // 一覧から外す
		return model;                                                           // 使う
	}

	std::unique_ptr<C_Live2DModel> model = std::make_unique<C_Live2DModel>();       // 新しく作る
	// 読み込めなければ
	if (!model->Load(modelPath))
	{
		OutputDebugStringA(("emotion effect model could not be loaded: " + model->GetLastError() + "\n").c_str());      // 出力ウィンドウに知らせる
		return nullptr;                                                                                                 // 使えない
	}
	return model;       // 使う
}

// =============================================================================================================================================
// エフェクトを最初から再生し始める（設定が無いか、モデルを用意できなければ何もしない）
// =============================================================================================================================================
void C_EmotionEffect::StartPlayer(const std::string& name, EmotionType emotion)
{
	const C_EffectDef* def = FindEffect(name);      // エフェクトの設定
	// 設定が無ければ
	if (def == nullptr)
	{
		return;     // 何もしない
	}

	C_Player player;                    // 再生するもの
	player.model = TakeModel();         // このエフェクト専用のモデル
	// モデルを用意できなければ
	if (!player.model)
	{
		return;     // 何もしない
	}
	player.effectName = name;           // エフェクトの名前
	player.emotion = emotion;           // 出したときの感情
	ApplyPose(player, *def);            // 最初の形にしておく（描く前に 1 回 Update が来なくても、最初の形で描けるように）
	players.push_back(std::move(player));       // 再生中の一覧に加える
}

// =============================================================================================================================================
// 再生中のエフェクトを止める（モデルは使い回すために取っておく）
// =============================================================================================================================================
void C_EmotionEffect::StopPlayer(size_t index)
{
	// 範囲の外なら
	if (index >= players.size())
	{
		return;     // 何もしない
	}
	// モデルがあれば
	if (players[index].model)
	{
		freeModels.push_back(std::move(players[index].model));      // 使っていないモデルとして取っておく
	}
	players.erase(players.begin() + index);     // 一覧から外す
}

// =============================================================================================================================================
// 感情の種類と程度から、エフェクトを出す場面かどうかを判定する
// ｜その感情のルールが有効
// ｜出すエフェクトが 1 つ以上決まっている
// ｜感情の程度がしきい値以上
// のすべてを満たすときだけ出す
// =============================================================================================================================================
bool C_EmotionEffect::ShouldShow(EmotionType emotion, float intensity) const
{
	auto it = emotionRules.find(emotion);       // その感情のルールを探す
	// ルールが無ければ
	if (it == emotionRules.end())
	{
		return false;       // 出さない
	}

	const C_EmotionRule& rule = it->second;                                         // その感情のルール
	return rule.enabled && !rule.effects.empty() && intensity >= rule.threshold;    // 3 つとも満たせば出す
}

// =============================================================================================================================================
// 感情の種類と程度に合わせてエフェクトを切り替える
//
// 出すエフェクト（ルールの一覧。出さない場面なら空）と、再生中のものを比べる
// ｜再生中で、出すエフェクトにも入っているもの
// 　・同じセリフのまま（newLine = false）なら、そのまま続ける
// 　・新しいセリフなら、「感情が続く間」繰り返すもので感情も同じときだけ続ける。それ以外は最初から出し直す
// ｜再生中で、出すエフェクトに入っていないもの … 止める
// ｜出すエフェクトで、再生中でないもの ………… 最初から再生する
// =============================================================================================================================================
void C_EmotionEffect::ShowForEmotion(EmotionType emotion, float intensity, bool newLine)
{
	// 出すエフェクトの一覧
	std::vector<std::string> targets;
	// 出す場面なら
	if (ShouldShow(emotion, intensity))
	{
		targets = emotionRules[emotion].effects;        // その感情のルールのエフェクト
	}

	// 再生中のものを後ろから 1 つずつ（止めても番号がずれないように後ろから）
	for (size_t i = players.size(); i-- > 0;)
	{
		const C_Player& player = players[i];                                                            // 再生中のもの
		const bool wanted = std::find(targets.begin(), targets.end(), player.effectName) != targets.end();      // 出すエフェクトに入っているか
		const C_EffectDef* def = FindEffect(player.effectName);                                         // その設定

		bool keep = wanted;     // 続けるか（まずは「出すエフェクトに入っていれば続ける」）
		// 新しいセリフで、出すエフェクトに入っているなら
		if (keep && newLine)
		{
			keep = (def != nullptr && def->IsEndless() && player.emotion == emotion);       // 「感情が続く間」のもので、感情も同じときだけ続ける
		}
		// 続けないなら
		if (!keep)
		{
			StopPlayer(i);      // 止める（出すエフェクトに入っていれば、下でもう一度最初から出す）
		}
	}

	// 出すエフェクトを 1 つずつ
	for (const auto& name : targets)
	{
		bool playing = false;       // もう再生中か
		// 再生中のものを 1 つずつ
		for (const auto& player : players)
		{
			// 同じエフェクトなら
			if (player.effectName == name)
			{
				playing = true;     // 再生中
				break;              // 探すのをやめる
			}
		}
		// 再生中でなければ
		if (!playing)
		{
			StartPlayer(name, emotion);     // 最初から再生する
		}
	}
}

// =============================================================================================================================================
// 名前を指定して、そのエフェクトだけを出す（再生中なら続ける。プレビュー用）
// 毎フレーム呼べば、消えたらまた最初から出すので、1 回で消えるエフェクトも繰り返し確認できる
// =============================================================================================================================================
void C_EmotionEffect::Show(const std::string& name)
{
	// 再生中のものを後ろから 1 つずつ
	for (size_t i = players.size(); i-- > 0;)
	{
		// 別のエフェクトなら
		if (players[i].effectName != name)
		{
			StopPlayer(i);      // 止める
		}
	}
	// 何も再生していなければ
	if (players.empty())
	{
		StartPlayer(name, EmotionType::HAPPY);      // 最初から再生する（感情はプレビューでは使わない）
	}
}

// =============================================================================================================================================
// すべて止める
// =============================================================================================================================================
void C_EmotionEffect::Hide()
{
	// 再生中のものがある間
	while (!players.empty())
	{
		StopPlayer(players.size() - 1);     // 最後のものから止める
	}
}

// =============================================================================================================================================
// 再生中のエフェクトを最初から再生し直す（ツールの確認用）
// =============================================================================================================================================
void C_EmotionEffect::Restart()
{
	// 再生中のものを 1 つずつ
	for (auto& player : players)
	{
		player.time = 0.0f;         // 最初から
		player.finished = false;    // まだ終わっていない
	}
}

// =============================================================================================================================================
// 終わりの時刻（手動の値があればそれ、無ければモーションの最後のキーフレーム。0 で割らないように最低 0.01 秒）
// =============================================================================================================================================
float C_EmotionEffect::GetEndTime(const C_EffectDef& def) const
{
	const float time = (def.endTime > 0.0f) ? def.endTime : GetAutoEndTime(def.motion);     // 手動の値か、最後のキーフレーム
	return std::max(time, 0.01f);                                                           // 最低 0.01 秒
}

// =============================================================================================================================================
// モーションの最後のキーフレームの時刻（無ければ 0）
// =============================================================================================================================================
float C_EmotionEffect::GetAutoEndTime(const std::string& motionName) const
{
	auto it = motions.find(motionName);                                 // モーションを探す
	return (it != motions.end()) ? it->second.GetLastKeyTime() : 0.0f;  // あれば最後のキーフレーム
}

// =============================================================================================================================================
// モーションのファイル上の長さ（無ければ 0）
// =============================================================================================================================================
float C_EmotionEffect::GetMotionDuration(const std::string& motionName) const
{
	auto it = motions.find(motionName);                                 // モーションを探す
	return (it != motions.end()) ? it->second.GetDuration() : 0.0f;     // あれば長さ
}

// =============================================================================================================================================
// 今の時間のモーションの形をモデルに入れる
// 1. パラメータを初期値に戻し、表示するパーツの不透明度を 1、それ以外を 0 にする
// 2. 終わり方に合わせた時刻で、モーションの値を入れる（モーションがパーツの不透明度を動かすこともある）
// 3. 表示しないパーツは、モーションが動かしていても 0 に戻す
// 4. 頂点を計算し直す
// =============================================================================================================================================
void C_EmotionEffect::ApplyPose(C_Player& player, const C_EffectDef& def)
{
	C_Live2DModel& model = *player.model;       // このエフェクトのモデル

	// ---------- 1. 初期の形と、パーツの表示 ----------
	model.ResetParameters();        // パラメータを初期値に戻す（前に使ったエフェクトの形が残らないように）
	std::vector<bool> visible(model.GetPartCount(), false);      // パーツごとの、表示するか
	// 表示するパーツを 1 つずつ
	for (const auto& partName : def.parts)
	{
		const int index = model.FindPartByName(partName);       // 番号を探す
		// 見つかれば
		if (index >= 0)
		{
			visible[index] = true;      // 表示する
		}
	}
	// パーツを 1 つずつ
	for (int i = 0; i < model.GetPartCount(); i++)
	{
		model.SetPartOpacity(i, visible[i] ? 1.0f : 0.0f);      // 表示するなら 1、しないなら 0
	}

	// ---------- 2. モーションの値を入れる ----------
	auto it = motions.find(def.motion);     // モーションを探す
	// モーションがあれば
	if (it != motions.end())
	{
		const float endTime = GetEndTime(def);      // 終わりの時刻
		float t = player.time;                      // モーションのどの時刻の形にするか
		// 繰り返すなら
		if (def.endType == EndType::Loop)
		{
			t = fmodf(player.time, endTime);        // 終わりの時刻で割った余り（終わったら最初に戻る）
		}
		// それ以外なら
		else
		{
			t = std::min(player.time, endTime);     // 終わりの時刻で止める
		}
		// 曲線はどれも「1 回だけ」として、t の時点の値を入れる（Editor のループ設定は使わない。長さちょうどで最初に戻らないように）
		it->second.ApplySplit(model, 0.0f, t, {});
	}

	// ---------- 3. 表示しないパーツは 0 に戻す ----------
	// パーツを 1 つずつ
	for (int i = 0; i < model.GetPartCount(); i++)
	{
		// 表示しないパーツなら
		if (!visible[i])
		{
			model.SetPartOpacity(i, 0.0f);      // 見えなくする
		}
	}

	// ---------- 4. 頂点を計算し直す ----------
	model.Update();
}

// =============================================================================================================================================
// 時間を進め、終わったエフェクトを消す
// ｜1 回で消える …………… 終わりの時刻を過ぎたら消す
// ｜回数を決めて繰り返す … 終わりの時刻 × 回数 を過ぎたら消す
// ｜感情が続く間繰り返す … 消さない（感情が変わったときに ShowForEmotion で止める）
// ｜最後で止まる ………… 終わりの時刻を過ぎたら「終わった」にするが、表示は続ける（次のセリフで消える）
// =============================================================================================================================================
void C_EmotionEffect::Update(float deltaTime)
{
	// 再生中のものを後ろから 1 つずつ（消しても番号がずれないように後ろから）
	for (size_t i = players.size(); i-- > 0;)
	{
		C_Player& player = players[i];                          // 再生中のもの
		const C_EffectDef* def = FindEffect(player.effectName); // その設定
		// 設定が無くなっていれば（ツールで消した）
		if (def == nullptr)
		{
			StopPlayer(i);      // 止める
			continue;           // 次へ
		}

		player.time += deltaTime * def->speed;      // 時間を進める（エフェクトごとの速さの倍率を掛ける）
		const float endTime = GetEndTime(*def);     // 終わりの時刻

		// 終わり方で分ける
		switch (def->endType)
		{
			// 1 回で消えるなら
			case EndType::Once:
				player.finished = (player.time >= endTime);     // 終わりの時刻を過ぎたら終わり
				break;
			// 最後で止まるなら
			case EndType::Hold:
				player.finished = (player.time >= endTime);     // 終わりの時刻を過ぎたら終わり（表示は続ける）
				break;
			// 繰り返すなら
			case EndType::Loop:
				player.finished = !def->IsEndless() && player.time >= endTime * def->loopCount;     // 回数が決まっていれば、その回数分の時間を過ぎたら終わり
				break;
		}

		// 終わっていて、最後で止まるもの以外なら
		if (player.finished && def->endType != EndType::Hold)
		{
			StopPlayer(i);      // 消す
			continue;           // 次へ
		}

		ApplyPose(player, *def);        // 今の時間の形にする
	}
}

// =============================================================================================================================================
// キャラクターの位置を基準に、再生中のエフェクトを描く（キャラクターより手前に、再生を始めた順に重ねる）
// =============================================================================================================================================
void C_EmotionEffect::Draw(const DirectX::SimpleMath::Vector3& characterPos)
{
	// 再生中のものを 1 つずつ
	for (const auto& player : players)
	{
		const C_EffectDef* def = FindEffect(player.effectName);     // その設定
		// 設定かモデルが無ければ
		if (def == nullptr || !player.model)
		{
			continue;       // 飛ばす
		}

		DirectX::SimpleMath::Vector3 pos = { characterPos.x + def->shiftX, characterPos.y + def->shiftY, characterPos.z - 1.0f };      // キャラクターからずらし、手前に置く
		player.model->Draw(pos, def->size);                                                                                             // キャンバスの高さを size ピクセルにして描く
	}
}

// =============================================================================================================================================
// 終わるまで待つエフェクトが、まだ再生中か
// 待つ設定で、終わりのあるもの（「感情が続く間」以外）が、まだ終わっていなければ true
// =============================================================================================================================================
bool C_EmotionEffect::IsWaiting() const
{
	// 再生中のものを 1 つずつ
	for (const auto& player : players)
	{
		const C_EffectDef* def = FindEffect(player.effectName);     // その設定
		// 待つ設定で、終わりがあって、まだ終わっていなければ
		if (def != nullptr && def->waitForEnd && !def->IsEndless() && !player.finished)
		{
			return true;        // 待つ
		}
	}
	return false;       // 待たない
}

// =============================================================================================================================================
// 再生中のエフェクトの名前（複数なら「 + 」でつなぐ。無ければ空）
// =============================================================================================================================================
std::string C_EmotionEffect::GetCurrentName() const
{
	std::string names;      // つないだ名前
	// 再生中のものを 1 つずつ
	for (const auto& player : players)
	{
		// 2 つ目以降なら
		if (!names.empty())
		{
			names += " + ";     // 区切る
		}
		names += player.effectName;     // 名前を足す
	}
	return names;       // 返す
}

// =============================================================================================================================================
// 感情の種類に対応する最初のエフェクト名（ルールが無いか、空なら "None"）
// =============================================================================================================================================
std::string C_EmotionEffect::GetEffectForEmotion(EmotionType emotion) const
{
	auto it = emotionRules.find(emotion);       // その感情のルールを探す
	// ルールがあって、エフェクトが決まっていれば
	if (it != emotionRules.end() && !it->second.effects.empty())
	{
		return it->second.effects.front();      // 最初のエフェクト
	}
	return "None";      // 出さない
}

// =============================================================================================================================================
// ファイルから読み込む
// 書式：
//   Effect : エフェクト名
//   Motion : モーション名
//   Parts : パーツ名 パーツ名 …（表示するパーツ。無ければ何も書かない）
//   End : ONCE / LOOP / HOLD（終わり方）
//   Loops : 繰り返す回数（0 = 感情が続く間）
//   Wait : 終わるまでセリフを待つか（1 / 0）
//   EndTime : 終わりの時刻（0 = 最後のキーフレーム）
//   OffsetX : 横のずれ
//   OffsetY : 縦のずれ
//   Size : キャンバスの高さ（ピクセル）
//   Speed : 再生の速さの倍率（無ければ 1）
//   （空行で区切る）
//   Emotion : 感情名 有効(1/0) しきい値 エフェクト名 エフェクト名 …
// 以前の画像のエフェクトの書式（Emotion : 感情名 エフェクト名 有効 しきい値）も読み込め、有効・しきい値だけを使う
// （以前のエフェクト名は Live2D のエフェクトには無いので使わない）
// =============================================================================================================================================
bool C_EmotionEffect::LoadFromFile(const std::string& path)
{
	std::ifstream ifs(path);    // ファイルを開く

	// 開けなかったら
	if (!ifs)
	{
		OutputDebugStringA("emotion effect file not found (default values are used)\n");    // 出力ウィンドウに知らせる
		return false;                                                                       // 初期値のまま
	}

	effects.clear();                // エフェクトは読み込んだものだけにする
	C_EffectDef* target = nullptr;  // 読み込み中のエフェクト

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

		// エフェクトの始まりなら
		if (label == "Effect")
		{
			C_EffectDef def;            // 新しいエフェクト
			values >> def.name;         // 名前
			// 名前が読めて、まだ無い名前なら
			if (!def.name.empty() && FindEffect(def.name) == nullptr)
			{
				effects.push_back(def);         // 加える
				target = &effects.back();       // これに読み込む（push_back のたびに場所が変わるので、毎回取り直す）
			}
			// 読めないか、同じ名前があれば
			else
			{
				target = nullptr;       // 読み飛ばす
			}
		}
		// 読み込む先が無ければ（ルール以外）
		else if (target == nullptr && label != "Emotion")
		{
			continue;       // 飛ばす
		}
		// モーションなら
		else if (label == "Motion")
		{
			values >> target->motion;       // 読む
		}
		// 表示するパーツなら
		else if (label == "Parts")
		{
			target->parts.clear();      // 読み直す
			std::string part;           // パーツ名
			// 読める間
			while (values >> part)
			{
				target->parts.push_back(part);      // 加える
			}
		}
		// 終わり方なら
		else if (label == "End")
		{
			std::string name;                           // 保存用の名前
			values >> name;                             // 読む
			target->endType = StringToEndType(name);    // 終わり方にする
		}
		// 繰り返す回数なら
		else if (label == "Loops")
		{
			int count = 0;      // 読んだ値
			// 読めたら
			if (values >> count)
			{
				target->loopCount = std::max(count, 0);     // マイナスにしない
			}
		}
		// 待つかなら
		else if (label == "Wait")
		{
			int wait = 0;       // 読んだ値
			// 読めたら
			if (values >> wait)
			{
				target->waitForEnd = (wait != 0);       // 0 以外なら待つ
			}
		}
		// 終わりの時刻なら
		else if (label == "EndTime")
		{
			float time = 0.0f;      // 読んだ値
			// 読めたら
			if (values >> time)
			{
				target->endTime = std::max(time, 0.0f);     // マイナスにしない
			}
		}
		// 横のずれなら
		else if (label == "OffsetX")
		{
			values >> target->shiftX;       // 読む
		}
		// 縦のずれなら
		else if (label == "OffsetY")
		{
			values >> target->shiftY;       // 読む
		}
		// 大きさなら
		else if (label == "Size")
		{
			float size;     // 読んだ値
			// 読めたら
			if (values >> size)
			{
				target->size = std::max(size, 1.0f);    // 1 より小さくしない
			}
		}
		// 再生の速さなら
		else if (label == "Speed")
		{
			float speed;    // 読んだ値
			// 読めたら
			if (values >> speed)
			{
				target->speed = std::clamp(speed, 0.1f, 10.0f);     // 0.1 〜 10 倍に収める（0 だと止まったまま終わらない）
			}
		}
		// 感情ごとのルールなら
		else if (label == "Emotion")
		{
			std::string emotionName, second;        // 感情名と、その次の値
			EmotionType emotion;                    // 変換した感情の種類
			// 両方読めて、知っている感情名でなければ
			if (!(values >> emotionName >> second) || !StringToEmotionType(emotionName, emotion))
			{
				continue;       // 飛ばす
			}

			C_EmotionRule& rule = emotionRules[emotion];    // その感情のルール
			// 新しい書式（感情名 有効 しきい値 エフェクト名 …）なら
			if (IsNumber(second))
			{
				rule.enabled = (std::atoi(second.c_str()) != 0);       // 0 以外なら有効
				float threshold;                                        // しきい値
				// しきい値が読めたら
				if (values >> threshold)
				{
					rule.threshold = std::clamp(threshold, 0.0f, 1.0f);     // 0 ～ 1 に収める
				}
				rule.effects.clear();           // エフェクトは読み直す
				std::string name;               // エフェクト名
				// 読める間
				while (values >> name)
				{
					rule.effects.push_back(name);       // 加える
				}
			}
			// 以前の書式（感情名 エフェクト名 有効 しきい値）なら
			else
			{
				int enabled;        // 有効
				float threshold;    // しきい値
				// 有効が読めたら
				if (values >> enabled)
				{
					rule.enabled = (enabled != 0);      // 0 以外なら有効
				}
				// しきい値が読めたら
				if (values >> threshold)
				{
					rule.threshold = std::clamp(threshold, 0.0f, 1.0f);     // 0 ～ 1 に収める
				}
			}
		}
	}

	// モーションの行が無いエフェクト（以前の画像のエフェクトの書式）を取り除く
	// （残すと「エフェクトが無ければ初期のものを作る」が動かず、何も出ないエフェクトだけになる）
	effects.erase(std::remove_if(effects.begin(), effects.end(), [](const C_EffectDef& def) { return def.motion.empty(); }), effects.end());

	// ルールの中の、エフェクトの一覧に無い名前を取り除く（以前の書式の名前・消したエフェクトなど）
	// ルールを 1 つずつ
	for (auto& pair : emotionRules)
	{
		auto& list = pair.second.effects;       // そのルールのエフェクト
		// 一覧に無い名前を取り除く（remove_if で後ろに寄せて、erase で消す）
		list.erase(std::remove_if(list.begin(), list.end(), [this](const std::string& name) { return FindEffect(name) == nullptr; }), list.end());
	}

	return true;    // 読み込めた
}

// =============================================================================================================================================
// ファイルへ保存する（LoadFromFile と同じ書式。ルールは 8 つの感情すべてを書く）
// =============================================================================================================================================
bool C_EmotionEffect::SaveToFile(const std::string& path) const
{
	std::ofstream ofs(path);    // 書き込み用に開く（前の中身は消える）

	// 開けなかったら
	if (!ofs)
	{
		OutputDebugStringA("emotion effect file could not be written\n");       // 出力ウィンドウに知らせる
		return false;                                                           // 保存できなかった
	}

	ofs << "# 感情エフェクト（Live2D）の設定。会話シーンのデバッグ画面（F1）の「感情エフェクト」で編集して保存する\n";
	ofs << "# End：ONCE = 1 回で消える / LOOP = 繰り返す（Loops 0 = 感情が続く間）/ HOLD = 最後で止まる（次のセリフで消える）\n";
	ofs << "# EndTime：0 ならモーションの最後のキーフレームで終わる　Size：モデルのキャンバスの高さ（ピクセル）　Speed：再生の速さの倍率\n";
	ofs << "# Emotion : 感情名 有効(1/0) しきい値 エフェクト名 …（複数書くと重ねて出す）\n\n";

	// エフェクトを 1 つずつ
	for (const auto& def : effects)
	{
		ofs << "Effect : " << def.name << "\n";                 // 名前
		ofs << "Motion : " << def.motion << "\n";               // モーション
		ofs << "Parts :";                                       // 表示するパーツ
		// パーツを 1 つずつ
		for (const auto& part : def.parts)
		{
			ofs << " " << part;     // 空白で区切って書く
		}
		ofs << "\n";

		char buf[256];      // 数字を文字にする場所
		sprintf_s(buf, "End : %s\nLoops : %d\nWait : %d\nEndTime : %.3f\nOffsetX : %.1f\nOffsetY : %.1f\nSize : %.1f\nSpeed : %.2f\n\n",
			EndTypeToString(def.endType), def.loopCount, def.waitForEnd ? 1 : 0, def.endTime, def.shiftX, def.shiftY, def.size, def.speed);
		ofs << buf;         // 書く
	}

	// 感情を 1 つずつ
	for (int i = 0; i < EMOTION_TYPE_COUNT; i++)
	{
		EmotionType emotion = static_cast<EmotionType>(i);                                  // この感情
		auto it = emotionRules.find(emotion);                                               // その感情のルールを探す
		C_EmotionRule rule = (it != emotionRules.end()) ? it->second : C_EmotionRule();     // 無ければ初期値のルール

		char buf[128];                                                                                                  // 1 行の頭を作る場所
		sprintf_s(buf, "Emotion : %s %d %.2f", EmotionTypeToString(emotion), rule.enabled ? 1 : 0, rule.threshold);     // 感情名・有効・しきい値
		ofs << buf;                                                                                                     // 書く
		// エフェクトを 1 つずつ
		for (const auto& name : rule.effects)
		{
			ofs << " " << name;     // 空白で区切って書く
		}
		ofs << "\n";
	}

	return true;    // 保存できた
}
