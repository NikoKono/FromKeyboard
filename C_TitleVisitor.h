#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "C_Live2DModel.h"      // Live2D のモデルとモーション・まばたき
#include "C_Live2DPose.h"       // レイヤーの基本の表示（C_Live2DLayerBase）

#include <map>          // std::map（モーションの名前 → モーション）
#include <random>       // std::mt19937（出てくる時間をランダムに決める）
#include <string>       // std::string
#include <vector>       // std::vector

// ================================================================================================================================================
// C_TitleVisitor
// タイトル画面に、ときどきキャラクター（Live2D）が遊びに来る
//
// ｜アニメーションごとに「どの進行度で出すか」を決める
// 　　最初（セーブデータが 1 つも無い）／フィールド 1 〜 4 専用／共通（どの進行度でも出す）
// ｜ゲームの進行度：前回セーブしたデータ（無ければ、データがあるスロット）の、まだクリアしていない一番早いステージのフィールド
// 　（全部クリアしていればフィールド 4）
// ｜出てくる頻度はアニメーションごとに「ランダム（最短〜最長秒）」か「○秒ごと」
// ｜画面に出るキャラクターは 1 人だけ。再生中は、ほかのアニメーションの番が来ても待たせる
// ｜動き：Live2D のモーション（その場の動き）＋ 位置のキーフレーム（画面のどこにいるか。間は直線で結ぶ）
// 　モーションは、キーフレームの最後の時刻まで繰り返す
//
// 時間
// ｜出てくるまでの時間：実際の秒（C_GameTime::RealDelta）
// ｜動き（モーションとキーフレーム）：キャラクターの Live2D と同じ時間（C_GameTime::AnimDelta）× アニメーションごとの再生の速さ
//
// 保存：save/title_visitors.txt（タイトルの F1 の画面で調整して保存する）
// ================================================================================================================================================
class C_TitleVisitor
{
	public:
	// 出す進行度（番号はファイルにもそのまま書く）
	static constexpr int PROGRESS_FIRST = 0;        // 最初（セーブデータが無い）
	static constexpr int PROGRESS_COMMON = -1;      // 共通（どの進行度でも出す）
	static constexpr int FIELD_COUNT = 4;           // フィールドの数（進行度 1 〜 4）

	// 出てくる頻度の決め方
	enum class FrequencyType { Random, Interval };      // Random：最短〜最長秒の間でランダム、Interval：決まった秒数ごと

	// 位置のキーフレーム 1 つ分
	struct C_VisitKey
	{
		float time = 0.0f;      // 時刻（秒。動きの時間）
		float x = 0.0f;         // 位置 X（画面の中心が 0。右がプラス）
		float y = 0.0f;         // 位置 Y（画面の中心が 0。上がプラス）
		bool flip = false;      // 左右反転するか（次のキーフレームまで、この向きのまま）
	};

	// アニメーション 1 つ分の設定
	struct C_VisitAnim
	{
		std::string name;                                       // 名前（ツールで見分ける。ほかと同じ名前にはしない）
		std::string motion;                                     // 使うモーション（motion3.json のファイル名から .motion3.json を除いたもの）
		int progress = PROGRESS_COMMON;                         // 出す進行度（PROGRESS_FIRST・1 〜 FIELD_COUNT・PROGRESS_COMMON）
		bool enabled = true;                                    // 出すか（false なら番が来ても出さない）
		FrequencyType frequency = FrequencyType::Random;        // 出てくる頻度の決め方
		float minSeconds = 8.0f;                                // ランダムの最短（秒）
		float maxSeconds = 15.0f;                               // ランダムの最長（秒）
		float intervalSeconds = 10.0f;                          // ○秒ごと（秒）
		float size = 250.0f;                                    // 大きさ（モデルのキャンバスの高さを何ピクセルで表示するか）
		float speed = 1.0f;                                     // 再生の速さの倍率（1 = キャラクターの Live2D と同じ）
		std::vector<C_VisitKey> keys;                           // 位置のキーフレーム（時刻の順）

		float GetLength(float motionDuration) const;            // 長さ（秒。最後のキーフレームの時刻。キーフレームが無ければモーションの長さ）
		void SortKeys();                                        // キーフレームを時刻の順に並べる
	};

	private:
	C_Live2DModel model;                            // キャラクターのモデル
	C_Live2DBlink blink;                            // まばたき（会話シーンと同じ設定を使う）
	C_Live2DLayerBase layers;                       // レイヤーの基本の表示（会話シーンと同じ設定を使う）
	std::map<std::string, C_Live2DMotion> motions;  // このモデルで使えるモーション（名前 → モーション）
	std::vector<std::string> motionNames;           // モーションの名前の一覧（ツールのプルダウン用）
	int eyeL = -1, eyeR = -1;                       // 目の開閉のパラメータの番号（まばたき用）
	std::string lastError;                          // 最後に失敗した理由

	std::vector<C_VisitAnim> anims;                 // アニメーションの一覧
	std::vector<float> waitTimers;                  // アニメーションごとの、次に出てくるまでの残り時間（秒。anims と同じ並び）
	int progress = PROGRESS_FIRST;                  // 今のゲームの進行度（Init で決める）
	float restSeconds = 3.0f;                       // 1 つ出終わってから、次が出られるまでの最短の時間（秒。続けて出てこないように）
	float restTimer = 0.0f;                         // 次が出られるまでの残り時間（秒）

	int playing = -1;                               // 再生中のアニメーションの番号（-1 なら再生していない）
	float playTime = 0.0f;                          // 再生を始めてからの時間（動きの時間）
	bool previewPaused = false;                     // ツールで時刻を止めているか（止めている間は playTime を進めない）

	std::mt19937 rng;                               // 乱数

	float DrawRandom(float minValue, float maxValue);   // min 〜 max のランダムな値
	void ScheduleNext(int index);                       // そのアニメーションの、次に出てくるまでの時間を決め直す
	bool IsCandidate(const C_VisitAnim& anim) const;    // 今の進行度で出すアニメーションか
	void Start(int index);                              // 再生を始める
	void Stop();                                        // 再生をやめる（次が出られるまでの休みを入れる）
	void ApplyPose(float blinkDelta);                   // 今の時刻のモーション・まばたき・レイヤーをモデルに当てる（blinkDelta：まばたきを進める時間）
	bool GetPosition(const C_VisitAnim& anim, float time, float& outX, float& outY, bool& outFlip) const;    // 今の時刻の位置と向き（キーフレームが無ければ false）

	public:
	// ---------- 準備と後片付け ----------
	// モデルとモーションを読み込み、保存ファイルの設定を読む（無ければ初期の設定を作る）。進行度もここで決める
	bool Init(const std::string& model3JsonPath, const std::string& motionFolder, const std::string& savePath);
	void Uninit();      // 読み込んだものを解放する

	// ---------- 毎フレーム ----------
	void Update(float realDelta, float animDelta);      // 出てくる時間を数え、再生中なら動きを進める
	void Draw(float z);                                 // 再生中なら描く（z：奥行き。タイトルの部品と同じ 10 など）

	// ---------- ゲームの進行度 ----------
	static int ComputeProgress();                       // セーブデータから進行度を求める（PROGRESS_FIRST か 1 〜 FIELD_COUNT）
	int GetProgress() const { return progress; }        // 今の進行度
	void SetProgress(int value);                        // 進行度を変える（ツールで試すとき。出てくる時間も決め直す）
	static std::string ProgressLabel(int value);        // 進行度の表示名（「最初」「フィールド 1」「共通」など）

	// ---------- ツール用 ----------
	std::vector<C_VisitAnim>& GetAnims() { return anims; }                          // アニメーションの一覧（& なので直接書き換えられる）
	const std::vector<std::string>& GetMotionNames() const { return motionNames; }  // 使えるモーションの名前
	float GetMotionDuration(const std::string& motionName) const;                   // モーションの長さ（秒。無ければ 0）
	float GetWaitTimer(int index) const;                                            // 次に出てくるまでの残り時間（秒）
	float& RestSeconds() { return restSeconds; }                                    // 1 つ出終わってからの休み（& なので直接書き換えられる）
	int GetPlaying() const { return playing; }                                      // 再生中の番号（-1 なら再生していない）
	float GetPlayTime() const { return playTime; }                                  // 再生中の時刻
	void PlayNow(int index);                                                        // 今すぐ再生する（ツールで試すとき。進行度や番は関係なく出す）
	void StopNow();                                                                 // 今すぐやめる（ツール用）
	void SetPreviewTime(float time);                                                // 再生中の時刻を決めて止める（ツールでキーフレームを合わせるとき）
	void ResumePreview() { previewPaused = false; }                                 // 止めた時刻から再生を続ける
	bool IsPreviewPaused() const { return previewPaused; }                          // 時刻を止めているか
	int AddAnim(const std::string& motionName);                                     // アニメーションを加える（加えた番号を返す）
	void RemoveAnim(int index);                                                     // アニメーションを消す
	bool IsLoaded() const { return model.IsLoaded(); }                              // モデルを読み込めたか
	const std::string& GetLastError() const { return lastError; }                   // 最後に失敗した理由

	bool LoadFromFile(const std::string& path);         // ファイルから読む（開けなければ false）
	bool SaveToFile(const std::string& path) const;     // ファイルに保存する（書けなければ false）
};
