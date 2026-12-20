#include "C_TitleVisitor.h"     // このファイルで中身を書くクラスの宣言
#include "C_SaveRepository.h"   // セーブデータがあるか・読み込み・最後にセーブしたスロット
#include "C_SaveSlotData.h"     // セーブデータ 1 つ分の中身（クリアしたステージ）
#include "C_StringUtil.h"

#include <algorithm>        // std::sort / std::max / std::min / std::clamp / std::find
#include <cctype>           // ::tolower（小文字にする）
#include <cmath>            // fmodf（割った余り）
#include <cstdio>           // sprintf_s
#include <filesystem>       // フォルダの中のファイルを探す
#include <fstream>          // ファイルの読み書き
#include <sstream>          // std::istringstream（1 行の値を読む）

#include <Windows.h>    // OutputDebugStringA

// 名前の無い namespace：この中のものは、このファイルの中だけで使える
namespace
{
	const char* BLINK_PATH = "save/live2d_blink.txt";       // まばたきの設定（会話シーンと共通）
	const char* LAYER_PATH = "save/live2d_layers.txt";      // レイヤーの基本の表示（会話シーンと共通）
}

// =============================================================================================================================================
// アニメーションの長さ（秒）
// 最後のキーフレームの時刻。キーフレームが無ければ（その場で動くだけなら）モーションの長さ
// =============================================================================================================================================
float C_TitleVisitor::C_VisitAnim::GetLength(float motionDuration) const
{
	// キーフレームが無ければ
	if (keys.empty())
	{
		return motionDuration;      // モーションの長さ
	}
	return keys.back().time;        // 最後のキーフレームの時刻（時刻の順に並んでいる）
}

// =============================================================================================================================================
// キーフレームを時刻の順に並べる（ツールで時刻を変えたあとに呼ぶ）
// =============================================================================================================================================
void C_TitleVisitor::C_VisitAnim::SortKeys()
{
	// 時刻の小さい順に並べる（stable_sort：同じ時刻なら、元の順番のまま）
	std::stable_sort(keys.begin(), keys.end(), [](const C_VisitKey& a, const C_VisitKey& b) { return a.time < b.time; });
}

// =============================================================================================================================================
// 準備
// 1. モデル・まばたき・レイヤーの設定を読み込む
// 2. フォルダのモーションのうち、このモデルで使えるもの（モデルに無い ID を動かさないもの）を集める
// 3. 保存ファイルを読む（無ければ初期の設定を作る）
// 4. 進行度を決めて、アニメーションごとに次に出てくるまでの時間を決める
// =============================================================================================================================================
bool C_TitleVisitor::Init(const std::string& model3JsonPath, const std::string& motionFolder, const std::string& savePath)
{
	namespace fs = std::filesystem;     // std::filesystem を fs と短く書けるようにする

	Uninit();                                   // 前に読み込んだものを解放する
	rng.seed(std::random_device{}());           // 乱数の種（起動するたびに違う出方にする）

	// ---------- 1. モデル ----------
	// 読み込めなければ
	if (!model.Load(model3JsonPath))
	{
		lastError = "タイトルのキャラクターのモデルを読み込めません: " + model.GetLastError();     // 理由を覚える
		OutputDebugStringA((lastError + "\n").c_str());                                             // 出力ウィンドウに知らせる
		return false;                                                                               // 失敗
	}
	blink.Load(BLINK_PATH);                         // まばたきの設定（無ければ初期値のまま）
	layers.Load(LAYER_PATH);                        // レイヤーの基本の表示（無ければすべて表示）
	eyeL = model.FindParameter("ParamEyeLOpen");    // 左目の開閉
	eyeR = model.FindParameter("ParamEyeROpen");    // 右目の開閉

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
		motion.Bind(model);     // ID をこのモデルの番号に直す
		// モデルに無い ID を動かすか、何も動かさないなら（エフェクト用のモーションなど）
		if (!motion.GetMissingIds().empty() || motion.GetCurveCount() == 0)
		{
			continue;       // このキャラクターには使わない
		}
		motionNames.push_back(motion.GetName());        // 名前を一覧に加える
		motions[motion.GetName()] = motion;             // 名前で探せるようにする
	}

	// ---------- 3. 設定 ----------
	// 保存ファイルが無ければ（初めて）
	if (!LoadFromFile(savePath))
	{
		// 最初の起動のときの Title_1：画面の左から歩いてきて、ウィンクして、左へ戻っていく
		// （ウィンクはモーションの中の動き。位置はツールで合わせ直す前提の、おおまかな値）
		// Title_1 のモーションがあれば
		if (motions.count("Title_1") > 0)
		{
			C_VisitAnim anim;                                   // 作るアニメーション
			anim.name = "Title_1";                              // 名前
			anim.motion = "Title_1";                            // モーション
			anim.progress = PROGRESS_FIRST;                     // 最初の起動のときだけ
			anim.frequency = FrequencyType::Random;             // ランダムに出てくる
			anim.minSeconds = 3.0f;                             // 最短 3 秒
			anim.maxSeconds = 6.0f;                             // 最長 6 秒
			anim.keys = {
				{ 0.0f, -800.0f, -230.0f, false },              // 画面の左の外
				{ 1.3f, -420.0f, -230.0f, false },              // 歩いてきて止まる
				{ 3.0f, -420.0f, -230.0f, true },               // ウィンクが終わったら向きを変える
				{ 4.3f, -800.0f, -230.0f, true },               // 左の外へ戻る
			};
			anims.push_back(anim);      // 加える
		}
		// 共通の Find：画面の右の端からひょっこり出て、引っ込む
		// Happy_Find のモーションがあれば
		if (motions.count("Happy_Find") > 0)
		{
			C_VisitAnim anim;                                   // 作るアニメーション
			anim.name = "Find";                                 // 名前
			anim.motion = "Happy_Find";                         // モーション
			anim.progress = PROGRESS_COMMON;                    // どの進行度でも出す
			anim.frequency = FrequencyType::Random;             // ランダムに出てくる
			anim.minSeconds = 10.0f;                            // 最短 10 秒
			anim.maxSeconds = 20.0f;                            // 最長 20 秒
			anim.keys = {
				{ 0.0f, 800.0f, -250.0f, true },                // 画面の右の外
				{ 0.5f, 560.0f, -250.0f, true },                // ひょっこり出る
				{ 2.0f, 560.0f, -250.0f, true },                // しばらく見ている
				{ 2.5f, 800.0f, -250.0f, true },                // 引っ込む
			};
			anims.push_back(anim);      // 加える
		}
	}

	// ---------- 4. 進行度と、次に出てくるまでの時間 ----------
	SetProgress(ComputeProgress());     // セーブデータから進行度を決め、出てくる時間を決める

	lastError.clear();      // 成功
	return true;            // 準備できた
}

// =============================================================================================================================================
// 後片付け
// =============================================================================================================================================
void C_TitleVisitor::Uninit()
{
	model.Release();            // モデルを解放する
	motions.clear();            // モーションを消す
	motionNames.clear();        // 名前の一覧も消す
	anims.clear();              // アニメーションの設定を消す
	waitTimers.clear();         // 残り時間も消す
	playing = -1;               // 再生していない
	playTime = 0.0f;            // 時刻も戻す
	previewPaused = false;      // 止めていない
}

// =============================================================================================================================================
// min 〜 max のランダムな値（min と max が逆でも使えるようにする）
// =============================================================================================================================================
float C_TitleVisitor::DrawRandom(float minValue, float maxValue)
{
	// 逆なら
	if (minValue > maxValue)
	{
		std::swap(minValue, maxValue);      // 入れ替える
	}
	std::uniform_real_distribution<float> dist(minValue, maxValue);     // min 〜 max で、どの値も同じ出やすさ
	return dist(rng);                                                   // 1 つ選ぶ
}

// =============================================================================================================================================
// そのアニメーションの、次に出てくるまでの時間を決め直す
// ｜ランダム：最短〜最長の間でランダム　｜○秒ごと：その秒数
// =============================================================================================================================================
void C_TitleVisitor::ScheduleNext(int index)
{
	// 番号が範囲の外なら
	if (index < 0 || index >= (int)anims.size())
	{
		return;     // 何もしない
	}
	waitTimers.resize(anims.size(), 0.0f);      // アニメーションを増やしたときのために、数をそろえる
	const C_VisitAnim& anim = anims[index];     // そのアニメーション
	// ランダムなら
	if (anim.frequency == FrequencyType::Random)
	{
		waitTimers[index] = DrawRandom(std::max(anim.minSeconds, 0.0f), std::max(anim.maxSeconds, 0.0f));     // 最短〜最長の間
	}
	// ○秒ごとなら
	else
	{
		waitTimers[index] = std::max(anim.intervalSeconds, 0.0f);       // その秒数
	}
}

// =============================================================================================================================================
// 今の進行度で出すアニメーションか
// ｜共通のものは、どの進行度でも出す（最初の起動のときも出す）
// =============================================================================================================================================
bool C_TitleVisitor::IsCandidate(const C_VisitAnim& anim) const
{
	return anim.enabled && (anim.progress == PROGRESS_COMMON || anim.progress == progress);     // 出す設定で、進行度が合うか共通なら
}

// =============================================================================================================================================
// 進行度を変える（出てくる時間も最初から決め直し、再生中のものはやめる）
// =============================================================================================================================================
void C_TitleVisitor::SetProgress(int value)
{
	progress = std::clamp(value, PROGRESS_FIRST, FIELD_COUNT);      // 最初 〜 フィールド 4 に収める
	playing = -1;                                                   // 再生中のものはやめる
	restTimer = 0.0f;                                               // すぐに出られる
	waitTimers.assign(anims.size(), 0.0f);                          // 数をそろえる
	// アニメーションを 1 つずつ
	for (int i = 0; i < (int)anims.size(); i++)
	{
		ScheduleNext(i);        // 次に出てくるまでの時間を決める
	}
}

// =============================================================================================================================================
// 再生を始める
// =============================================================================================================================================
void C_TitleVisitor::Start(int index)
{
	playing = index;            // 再生中にする
	playTime = 0.0f;            // 最初から
	previewPaused = false;      // 止めない
	ApplyPose(0.0f);            // 最初の形にしておく（このフレームから描けるように）
}

// =============================================================================================================================================
// 再生をやめる
// 次に出てくるまでの時間を決め直し、ほかのものが続けて出ないように休みを入れる
// =============================================================================================================================================
void C_TitleVisitor::Stop()
{
	// 再生中なら
	if (playing >= 0)
	{
		ScheduleNext(playing);      // 次に出てくるまでの時間を決め直す
	}
	playing = -1;                   // 再生していない
	previewPaused = false;          // 止めていない
	restTimer = restSeconds;        // 休みを入れる
}

// =============================================================================================================================================
// 毎フレームの更新
// ｜再生中     ：動きの時間を進め、最後のキーフレームの時刻を過ぎたらやめる
// ｜再生していない：休みが終わっていれば、番が来た（残り時間が 0 以下の）もののうち、一番待っているものを出す
// 次に出てくるまでの残り時間は、再生中も数え続ける（番が来ても、再生中のものが終わるまで待たせる）
// =============================================================================================================================================
void C_TitleVisitor::Update(float realDelta, float animDelta)
{
	// モデルが無ければ
	if (!model.IsLoaded())
	{
		return;     // 何もしない
	}

	waitTimers.resize(anims.size(), 0.0f);      // ツールでアニメーションを増やしたときのために、数をそろえる
	// アニメーションを 1 つずつ
	for (int i = 0; i < (int)anims.size(); i++)
	{
		// 今の進行度で出すものなら
		if (IsCandidate(anims[i]))
		{
			waitTimers[i] -= realDelta;     // 残り時間を減らす
		}
	}

	// ---------- 再生中 ----------
	if (playing >= 0 && playing < (int)anims.size())
	{
		const C_VisitAnim& anim = anims[playing];       // 再生中のアニメーション
		// ツールで時刻を止めていなければ
		if (!previewPaused)
		{
			playTime += animDelta * std::max(anim.speed, 0.01f);       // 動きの時間を進める（再生の速さを掛ける）
		}
		// 最後まで来たら（止めているときは、ツールで見ている途中なのでやめない）
		if (!previewPaused && playTime >= anim.GetLength(GetMotionDuration(anim.motion)))
		{
			Stop();         // やめる
			return;         // このフレームは描かない
		}
		ApplyPose(previewPaused ? 0.0f : animDelta);        // 今の時刻の形にする（止めているときは、まばたきも進めない）
		return;                                             // 再生中は、ほかを出さない
	}
	// 番号が範囲の外なら（ツールで消したなど）
	else if (playing >= 0)
	{
		Stop();     // やめる
	}

	// ---------- 再生していない ----------
	restTimer -= realDelta;     // 休みを数える
	// 休みの途中なら
	if (restTimer > 0.0f)
	{
		return;     // まだ出さない
	}

	int next = -1;              // 出すアニメーション
	// アニメーションを 1 つずつ
	for (int i = 0; i < (int)anims.size(); i++)
	{
		// 今の進行度で出すもので、番が来ていて、これまでで一番待っていれば（残り時間が一番小さい）
		if (IsCandidate(anims[i]) && waitTimers[i] <= 0.0f && (next < 0 || waitTimers[i] < waitTimers[next]))
		{
			next = i;       // これにする
		}
	}
	// 出すものがあれば
	if (next >= 0)
	{
		Start(next);        // 再生を始める
	}
}

// =============================================================================================================================================
// 今の時刻の位置と向き
// ｜位置：前後のキーフレームを直線で結ぶ（最初より前は最初、最後より後は最後の位置）
// ｜向き：直前のキーフレームの向き（向きは途中で混ぜられないので、キーフレームで切り替える）
// キーフレームが無ければ false
// =============================================================================================================================================
bool C_TitleVisitor::GetPosition(const C_VisitAnim& anim, float time, float& outX, float& outY, bool& outFlip) const
{
	// キーフレームが無ければ
	if (anim.keys.empty())
	{
		return false;       // 位置が決まらない
	}

	const auto& keys = anim.keys;   // キーフレーム（時刻の順）
	// 最初のキーフレームより前なら
	if (time <= keys.front().time)
	{
		outX = keys.front().x;          // 最初の位置
		outY = keys.front().y;
		outFlip = keys.front().flip;    // 最初の向き
		return true;
	}

	// 2 つ目のキーフレームから順に
	for (size_t i = 1; i < keys.size(); i++)
	{
		// time がこのキーフレームより前なら（1 つ前のキーフレームとの間にある）
		if (time < keys[i].time)
		{
			const C_VisitKey& a = keys[i - 1];                                      // 前のキーフレーム
			const C_VisitKey& b = keys[i];                                          // 次のキーフレーム
			float t = (b.time - a.time > 0.0f) ? (time - a.time) / (b.time - a.time) : 0.0f;   // a から b までのうち、どこまで進んだか（0〜1）
			outX = a.x + (b.x - a.x) * t;       // 直線で結んだ位置
			outY = a.y + (b.y - a.y) * t;
			outFlip = a.flip;                   // 向きは前のキーフレームのまま
			return true;
		}
	}

	outX = keys.back().x;           // 最後のキーフレームより後なら、最後の位置
	outY = keys.back().y;
	outFlip = keys.back().flip;     // 最後の向き
	return true;
}

// =============================================================================================================================================
// 今の時刻の形をモデルに当てる
// 1. すべてのパラメータを初期値に戻す　2. モーション（キーフレームの最後まで繰り返す）　3. まばたき　4. レイヤー　5. 頂点を計算する
// =============================================================================================================================================
void C_TitleVisitor::ApplyPose(float blinkDelta)
{
	// 再生していなければ
	if (playing < 0 || playing >= (int)anims.size())
	{
		return;     // 何もしない
	}
	const C_VisitAnim& anim = anims[playing];       // 再生中のアニメーション

	model.ResetParameters();        // 毎フレーム初期の形から計算し直す（前のフレームの値が残らないように）

	auto it = motions.find(anim.motion);    // 使うモーション
	// モーションがあれば
	if (it != motions.end())
	{
		const float duration = it->second.GetDuration();                            // モーションの長さ
		const float t = (duration > 0.0f) ? fmodf(playTime, duration) : 0.0f;       // 長さで割った余り（キーフレームの最後まで繰り返す）
		it->second.Apply(model, t);                                                 // モーションの値をパラメータに入れる
	}

	// まばたき（モーションで決まった目の開き具合に掛けるので、ウィンクの途中でも自然に重なる）
	float eyeOpen = blink.Update(blinkDelta);                               // 時間を進め、目の開き具合（0〜1）を受け取る
	model.SetParameter(eyeL, model.GetParameter(eyeL) * eyeOpen);           // 左目（番号が -1 なら何もしない）
	model.SetParameter(eyeR, model.GetParameter(eyeR) * eyeOpen);           // 右目

	layers.Apply(model);    // 使わないパーツ・メッシュを隠す（会話シーンと同じ設定）
	model.Update();         // パラメータから頂点を計算する
}

// =============================================================================================================================================
// 描く（再生中のときだけ）
// =============================================================================================================================================
void C_TitleVisitor::Draw(float z)
{
	// 再生していないか、モデルが無ければ
	if (playing < 0 || playing >= (int)anims.size() || !model.IsLoaded())
	{
		return;     // 何も描かない
	}
	const C_VisitAnim& anim = anims[playing];       // 再生中のアニメーション

	float x = 0.0f, y = 0.0f;       // 位置（キーフレームが無ければ画面の中心）
	bool flip = false;              // 左右反転するか
	GetPosition(anim, playTime, x, y, flip);                                                        // 今の時刻の位置と向き
	model.Draw(DirectX::SimpleMath::Vector3(x, y, z), anim.size, DirectX::SimpleMath::Color(1, 1, 1, 1), flip);     // 描く
}

// =============================================================================================================================================
// セーブデータから進行度を求める
// ｜セーブデータが 1 つも無い → 最初（PROGRESS_FIRST）
// ｜ある → 前回セーブしたスロット（その記録が無いか空なら、データがある一番上のスロット）を見る
// 　　　　まだクリアしていない一番早いステージのフィールド。全部クリアしていればフィールド 4
// =============================================================================================================================================
int C_TitleVisitor::ComputeProgress()
{
	std::vector<int> usedSlots;     // データがあるスロット
	// スロットを 1 つずつ（番号は 1 から）
	for (int slot = 1; slot <= C_SaveRepository::SLOT_COUNT; slot++)
	{
		// データがあれば
		if (C_SaveRepository::IsUsed(slot))
		{
			usedSlots.push_back(slot);      // 加える
		}
	}
	// 1 つも無ければ
	if (usedSlots.empty())
	{
		return PROGRESS_FIRST;      // 一度もゲームをしていない
	}

	int slot = C_SaveRepository::LoadLastSlot();        // 前回セーブしたスロット
	// その記録が無いか、そのスロットが空なら（データが 1 つだけのときもここで決まる）
	if (std::find(usedSlots.begin(), usedSlots.end(), slot) == usedSlots.end())
	{
		slot = usedSlots.front();       // データがある一番上のスロット
	}

	C_SaveSlotData data;        // セーブデータの中身
	// 読み込めなければ
	if (!C_SaveRepository::Load(slot, data))
	{
		return 1;       // データはあるので、フィールド 1 とする
	}

	const int stagesPerField = C_SaveSlotData::STAGE_COUNT / FIELD_COUNT;      // 1 フィールドのステージの数（20 ÷ 4 = 5）
	// ステージを最初から 1 つずつ
	for (int stage = 0; stage < C_SaveSlotData::STAGE_COUNT; stage++)
	{
		// まだクリアしていなければ
		if (data.clearedStages.count(stage) == 0)
		{
			return stage / stagesPerField + 1;      // そのステージのフィールド（0〜4 番 → 1、5〜9 番 → 2 …）
		}
	}
	return FIELD_COUNT;     // 全部クリアしている
}

// =============================================================================================================================================
// 進行度の表示名
// =============================================================================================================================================
std::string C_TitleVisitor::ProgressLabel(int value)
{
	// 最初なら
	if (value == PROGRESS_FIRST)
	{
		return "最初（セーブデータなし）";
	}
	// 共通なら
	if (value == PROGRESS_COMMON)
	{
		return "共通（どの進行度でも）";
	}
	return "フィールド " + std::to_string(value);       // フィールド専用
}

// =============================================================================================================================================
// モーションの長さ（秒。無ければ 0）
// =============================================================================================================================================
float C_TitleVisitor::GetMotionDuration(const std::string& motionName) const
{
	auto it = motions.find(motionName);                             // 探す
	return (it != motions.end()) ? it->second.GetDuration() : 0.0f; // あれば長さ
}

// =============================================================================================================================================
// 次に出てくるまでの残り時間（秒）
// =============================================================================================================================================
float C_TitleVisitor::GetWaitTimer(int index) const
{
	return (index >= 0 && index < (int)waitTimers.size()) ? waitTimers[index] : 0.0f;      // 範囲の中なら残り時間
}

// =============================================================================================================================================
// 今すぐ再生する（ツールで試すとき。進行度や番は関係なく出す）
// =============================================================================================================================================
void C_TitleVisitor::PlayNow(int index)
{
	// 範囲の中なら
	if (index >= 0 && index < (int)anims.size())
	{
		Start(index);       // 再生を始める
	}
}

// =============================================================================================================================================
// 今すぐやめる（ツール用）
// =============================================================================================================================================
void C_TitleVisitor::StopNow()
{
	Stop();     // やめる（次に出てくる時間も決め直す）
}

// =============================================================================================================================================
// 再生中の時刻を決めて止める（ツールでキーフレームを合わせるとき）
// =============================================================================================================================================
void C_TitleVisitor::SetPreviewTime(float time)
{
	// 再生していなければ
	if (playing < 0 || playing >= (int)anims.size())
	{
		return;     // 何もしない
	}
	playTime = std::max(time, 0.0f);    // その時刻にする
	previewPaused = true;               // 止める
	ApplyPose(0.0f);                    // その時刻の形にする
}

// =============================================================================================================================================
// アニメーションを加える（名前はモーションの名前。同じ名前があれば _2、_3 … を付ける）
// 位置のキーフレームは、画面の中心に 1 つだけ置く（ツールで足していく）
// 戻り値は加えた番号
// =============================================================================================================================================
int C_TitleVisitor::AddAnim(const std::string& motionName)
{
	C_VisitAnim anim;               // 作るアニメーション
	anim.motion = motionName;       // モーション

	std::string name = motionName.empty() ? std::string("Anim") : motionName;      // 名前の元
	std::string unique = name;      // 重ならない名前
	// 同じ名前がある間
	for (int n = 2; std::any_of(anims.begin(), anims.end(), [&](const C_VisitAnim& a) { return a.name == unique; }); n++)
	{
		unique = name + "_" + std::to_string(n);        // 番号を付ける
	}
	anim.name = unique;                                         // 名前
	anim.keys.push_back({ 0.0f, 0.0f, -230.0f, false });        // 画面の中心の少し下
	anim.keys.push_back({ GetMotionDuration(motionName), 0.0f, -230.0f, false });     // モーション 1 回分、その場にいる

	anims.push_back(anim);                  // 加える
	waitTimers.push_back(0.0f);             // 残り時間の枠
	ScheduleNext((int)anims.size() - 1);    // 次に出てくるまでの時間を決める
	return (int)anims.size() - 1;           // 加えた番号
}

// =============================================================================================================================================
// アニメーションを消す
// =============================================================================================================================================
void C_TitleVisitor::RemoveAnim(int index)
{
	// 範囲の外なら
	if (index < 0 || index >= (int)anims.size())
	{
		return;     // 何もしない
	}
	// 再生中のものを消すなら
	if (playing == index)
	{
		playing = -1;       // やめる
	}
	// 後ろのものを再生中なら
	else if (playing > index)
	{
		playing--;          // 番号が 1 つ前にずれる
	}
	anims.erase(anims.begin() + index);     // 消す
	// 残り時間の枠があれば
	if (index < (int)waitTimers.size())
	{
		waitTimers.erase(waitTimers.begin() + index);       // それも消す
	}
}

// =============================================================================================================================================
// ファイルから読む
// 書式：
//   Rest : 1 つ出終わってからの休み（秒）
//   Anim : 名前            … ここから 1 つ分（空行まで）
//   Motion : モーション名
//   Progress : 進行度（0 = 最初、1 〜 4 = フィールド、-1 = 共通）
//   Enabled : 1
//   Frequency : RANDOM 最短 最長   または   INTERVAL 秒数
//   Size : 大きさ
//   Speed : 再生の速さ
//   Key : 時刻 X Y 向き（0 = そのまま、1 = 左右反転）   … キーフレームの数だけ並べる
// =============================================================================================================================================
bool C_TitleVisitor::LoadFromFile(const std::string& path)
{
	std::ifstream ifs(path);    // ファイルを開く
	// 開けなければ
	if (!ifs)
	{
		return false;       // 読めない（初期の設定を使う）
	}

	anims.clear();                  // 今の設定を消してから読む
	C_VisitAnim* target = nullptr;  // 読み込み中のアニメーション（Anim の行より前は nullptr）
	std::string line;               // 1 行
	// 1 行ずつ
	while (std::getline(ifs, line))
	{
		// 空行か、# で始まる説明の行なら
		if (line.empty() || line[0] == '#')
		{
			continue;       // 飛ばす
		}
		size_t colon = line.find(':');      // 項目名と値の区切り
		// 区切りが無ければ
		if (colon == std::string::npos)
		{
			continue;       // 飛ばす
		}
		std::string label = line.substr(0, colon);                                      // 項目名
		label.erase(std::remove(label.begin(), label.end(), ' '), label.end());         // 空白を取り除く
		std::istringstream values(line.substr(colon + 1));                              // 値を読むためのストリーム

		// 休みなら
		if (label == "Rest")
		{
			values >> restSeconds;      // 読む
		}
		// アニメーションの始まりなら
		else if (label == "Anim")
		{
			C_VisitAnim anim;           // 新しいアニメーション
			values >> anim.name;        // 名前
			anims.push_back(anim);      // 加える
			target = &anims.back();     // これに読み込む（push_back のたびに場所が変わるので、毎回取り直す）
		}
		// まだアニメーションの始まりが無ければ
		else if (target == nullptr)
		{
			continue;       // 飛ばす
		}
		// モーションなら
		else if (label == "Motion")
		{
			values >> target->motion;       // 読む
		}
		// 進行度なら
		else if (label == "Progress")
		{
			int value = PROGRESS_COMMON;        // 読んだ値
			values >> value;                    // 読む
			target->progress = std::clamp(value, PROGRESS_COMMON, FIELD_COUNT);    // -1 〜 4 に収める
		}
		// 出すかなら
		else if (label == "Enabled")
		{
			int value = 1;                      // 読んだ値
			values >> value;                    // 読む
			target->enabled = (value != 0);     // 0 以外なら出す
		}
		// 頻度なら
		else if (label == "Frequency")
		{
			std::string type;       // RANDOM か INTERVAL
			values >> type;         // 読む
			// ○秒ごとなら
			if (type == "INTERVAL")
			{
				target->frequency = FrequencyType::Interval;    // ○秒ごと
				values >> target->intervalSeconds;              // 秒数
			}
			// ランダムなら
			else
			{
				target->frequency = FrequencyType::Random;                  // ランダム
				values >> target->minSeconds >> target->maxSeconds;         // 最短と最長
			}
		}
		// 大きさなら
		else if (label == "Size")
		{
			values >> target->size;                         // 読む
			target->size = std::max(target->size, 1.0f);    // 1 より小さくしない
		}
		// 再生の速さなら
		else if (label == "Speed")
		{
			values >> target->speed;                                    // 読む
			target->speed = std::clamp(target->speed, 0.1f, 10.0f);     // 0.1 〜 10 倍に収める
		}
		// キーフレームなら
		else if (label == "Key")
		{
			C_VisitKey key;     // キーフレーム
			int flip = 0;       // 向き
			// 4 つとも読めたら
			if (values >> key.time >> key.x >> key.y >> flip)
			{
				key.flip = (flip != 0);             // 0 以外なら左右反転
				target->keys.push_back(key);        // 加える
			}
		}
	}

	// アニメーションを 1 つずつ
	for (auto& anim : anims)
	{
		anim.SortKeys();        // キーフレームを時刻の順にする
	}
	waitTimers.assign(anims.size(), 0.0f);      // 残り時間の枠をそろえる
	return true;                                // 読めた
}

// =============================================================================================================================================
// ファイルに保存する（LoadFromFile と同じ書式）
// =============================================================================================================================================
bool C_TitleVisitor::SaveToFile(const std::string& path) const
{
	std::ofstream ofs(path);    // 書き込み用に開く（前の中身は消える）
	// 開けなければ
	if (!ofs)
	{
		return false;       // 失敗
	}

	ofs << "# タイトルに遊びに来るキャラクター（タイトルの F1 の画面で調整・保存する）\n";
	ofs << "# Progress：0 = 最初（セーブデータなし）、1 〜 4 = フィールド専用、-1 = 共通\n";
	ofs << "# Frequency：RANDOM 最短 最長（秒） / INTERVAL 秒数　Key：時刻 X Y 向き（1 = 左右反転）\n";

	char buf[256];      // 数字を文字にする場所
	sprintf_s(buf, "Rest : %.2f\n\n", restSeconds);     // 休み
	ofs << buf;         // 書く

	// アニメーションを 1 つずつ
	for (const auto& anim : anims)
	{
		ofs << "Anim : " << anim.name << "\n";          // 名前
		ofs << "Motion : " << anim.motion << "\n";      // モーション
		ofs << "Progress : " << anim.progress << "\n";  // 進行度
		ofs << "Enabled : " << (anim.enabled ? 1 : 0) << "\n";     // 出すか
		// ランダムなら
		if (anim.frequency == FrequencyType::Random)
		{
			sprintf_s(buf, "Frequency : RANDOM %.2f %.2f\n", anim.minSeconds, anim.maxSeconds);     // 最短と最長
		}
		// ○秒ごとなら
		else
		{
			sprintf_s(buf, "Frequency : INTERVAL %.2f\n", anim.intervalSeconds);        // 秒数
		}
		ofs << buf;     // 書く
		sprintf_s(buf, "Size : %.1f\nSpeed : %.2f\n", anim.size, anim.speed);       // 大きさと速さ
		ofs << buf;     // 書く
		// キーフレームを 1 つずつ
		for (const auto& key : anim.keys)
		{
			sprintf_s(buf, "Key : %.3f %.1f %.1f %d\n", key.time, key.x, key.y, key.flip ? 1 : 0);    // 時刻 X Y 向き
			ofs << buf;     // 書く
		}
		ofs << "\n";        // 空行で区切る
	}
	return true;    // 保存できた
}
