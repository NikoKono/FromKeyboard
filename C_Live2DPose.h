#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "CharaEmotions.h"      // 感情の種類（EmotionType・EMOTION_TYPE_COUNT）

#include <map>          // std::map（キーで値を引く表。セリフの番号 → ポーズ など）
#include <string>       // std::string
#include <vector>       // std::vector

class C_Live2DModel;    // モデル（参照で受け取るだけなので、名前だけ先に知らせる。中身は cpp で #include する）

// ================================================================================================================================================
// C_Live2DPose
// Live2D のキャラクターの「どう動かすか」1 つ分
// 　どのモーションを、どの速さで再生し、その上からどのパラメータをどう調整するか
//
// パラメータの調整は 2 種類
// 　固定（SET）… モーションの値に関係なく、この値にする（例：口を笑顔の形に固定する）
// 　加算（ADD）… モーションの値に足す（例：モーションの動きはそのままで、目を少しだけ細くする）
// ================================================================================================================================================
// パラメータの調整 1 つ分
struct C_Live2DParamAdjust
{
	std::string id;             // パラメータの ID（例：ParamEyeLOpen）
	bool additive = false;      // true = 加算、false = 固定
	float value = 0.0f;         // 固定なら入れる値、加算なら足す値
};

// レイヤー（パーツ・メッシュ）の表示の上書き（基本の表示 C_Live2DLayerBase から、このポーズのときだけ変える）
struct C_Live2DLayerOverride
{
	std::string id;         // パーツ（Part3 など）かメッシュ（ArtMesh7 など）の ID
	bool visible = true;    // true = 表示、false = 非表示
};

// ポーズ 1 つ分
struct C_Live2DPose
{
	std::string motion;                             // モーションの名前（motion3.json のファイル名から拡張子を除いたもの。空なら動かさず、まばたきだけ）
	float speed = 1.0f;                             // 再生速度の倍率
	std::vector<C_Live2DParamAdjust> adjusts;       // パラメータの調整の一覧
	std::vector<C_Live2DLayerOverride> layers;      // このポーズのときだけ表示 / 非表示を変えるレイヤー

	const C_Live2DLayerOverride* FindLayer(const std::string& id) const;    // その ID のレイヤーの上書きを探す（無ければ nullptr）
	void SetLayer(const std::string& id, bool visible);                     // レイヤーの上書きを設定する（無ければ加える）
	void RemoveLayer(const std::string& id);                                // レイヤーの上書きを消す（基本の表示に戻す）
	void ApplyLayers(C_Live2DModel& model) const;                           // レイヤーの上書きをモデルに当てる（基本の表示を当てたあとに呼ぶ）

	C_Live2DParamAdjust* FindAdjust(const std::string& id);                 // その ID の調整を探す（無ければ nullptr。見つけたものを書き換えられる）
	const C_Live2DParamAdjust* FindAdjust(const std::string& id) const;     // 同じく探す（const のポーズから呼ぶとき用。書き換えはできない）
	void RemoveAdjust(const std::string& id);                               // その ID の調整を消す

	// モーションを当てたあとのモデルに、調整を上から当てる
	void ApplyAdjusts(C_Live2DModel& model) const;
};

// ================================================================================================================================================
// C_Live2DLayerBase
// レイヤーの基本の表示（すべての会話シーン・すべてのポーズで共通）
// もともと表示されている部分から、使わないものを抜き取る
// 保存ファイル：save/live2d_layers.txt
// 　hide=ArtMesh7,ArtMesh8      … 隠すパーツ・メッシュの ID
// ================================================================================================================================================
class C_Live2DLayerBase
{
	public:
	std::vector<std::string> hidden;    // 隠すパーツ・メッシュの ID の一覧

	bool IsHidden(const std::string& id) const;             // その ID を隠しているか
	void SetHidden(const std::string& id, bool hide);       // その ID を隠す / 隠さない
	void Apply(C_Live2DModel& model) const;                 // モデルの表示をすべて戻してから、隠すものを隠す

	bool Load(const std::string& path);             // ファイルから読む（開けなければ false）
	bool Save(const std::string& path) const;       // ファイルに保存する（開けなければ false）
};

// ================================================================================================================================================
// C_Live2DLoopTable
// モーションの中の「繰り返す部分」と「1 回だけ再生する部分」を、パラメータごとに分ける表
// 　繰り返す …… まばたき・泡のゆれなど、ずっと続いていて自然なもの
// 　1 回だけ …… 体のジャンプ・口の形など、大きな動き。最後まで再生したら最後の形のまま止まる
// 　　　　　　　 新しいセリフになると、もう一度最初から再生する
//
// 保存ファイル（save/live2d_motion_loops.txt。すべての会話シーンで共通）
// 　[Happy_Jump]
// 　loop=ParamEyeLOpen,ParamEyeROpen,Bubble_L,Bubble_R
// 書かれていないモーションは、初期の決まり（IsDefaultLoop）で分ける
// ================================================================================================================================================
class C_Live2DLoopTable
{
	public:
	// そのモーションで繰り返すパラメータの ID（表に無ければ、curveIds から初期の決まりで選ぶ）
	std::vector<std::string> GetLoopIds(const std::string& motion, const std::vector<std::string>& curveIds) const;

	// そのモーションで、そのパラメータを繰り返すか
	bool IsLoop(const std::string& motion, const std::string& id, const std::vector<std::string>& curveIds) const;
	// そのモーションで、そのパラメータを繰り返すか 1 回だけにするかを決める
	void SetLoop(const std::string& motion, const std::string& id, bool loop, const std::vector<std::string>& curveIds);

	// 初期の決まり：目（まばたき）と泡は繰り返す、それ以外（体・口など）は 1 回だけ
	// （static：表の中身を使わないので、C_Live2DLoopTable::IsDefaultLoop(id) と、表を作らずに呼べる）
	static bool IsDefaultLoop(const std::string& id);

	bool Load(const std::string& path);             // ファイルから読む（開けなければ false）
	bool Save(const std::string& path) const;       // ファイルに保存する（開けなければ false）

	private:
	std::map<std::string, std::vector<std::string>> loops;      // モーション名 → 繰り返すパラメータの ID
};

// ================================================================================================================================================
// C_Live2DPoseTable
// 会話シーンのどの場面で、どのポーズにするかの表
//
// 選ばれる順番（上ほど優先）
// 　1. セリフ専用のポーズ（lines）……… そのセリフだけ特別な動きをさせたいとき
// 　2. 感情ごとのポーズ（emotions）…… コアのセリフで、主な感情（一番割合が大きい感情）のもの
// 　3. 感情なしのポーズ（neutral）…… 感情が無いセリフ・コア以外の話者のセリフ
//
// 保存ファイルは 2 つに分ける
// 　共通ファイル（SaveShared）… [NEUTRAL] と [EMOTION 〇〇]。すべての会話シーンで同じ感情の動きにする
// 　台本ごと（SaveLines）…… [LINE 番号]。例：save/prologue.txt → save/prologue_live2d.txt
// 書式：[NEUTRAL] / [EMOTION HAPPY] / [LINE 3] のあとに
// 　　motion=Happy_Jump
// 　　speed=1
// 　　adjust=ParamMouthForm,set,1      … ID, set（固定）か add（加算）, 値
// 　　layer=ArtMesh7,show             … ID, show（表示）か hide（非表示）
// ================================================================================================================================================
class C_Live2DPoseTable
{
	public:
	C_Live2DPose neutral;                           // 感情なしのポーズ
	C_Live2DPose emotions[EMOTION_TYPE_COUNT];      // 感情ごとのポーズ（emotions[感情の番号]）
	std::map<int, C_Live2DPose> lines;              // セリフの番号（0 から）→ そのセリフ専用のポーズ

	// 保存ファイルが無いときの初期の割り当て
	void SetDefaults();

	enum class Source { Line, Emotion, Neutral };       // Resolve で選ばれたポーズがどれか（セリフ専用 / 感情ごと / 感情なし）

	// そのセリフで使うポーズを選ぶ
	// useEmotion … 感情ごとのポーズを使うか（コアのセリフで、感情が設定されているとき）
	// outSource  … どれが選ばれたかを入れてもらう場所（いらなければ省略。省略すると nullptr）
	const C_Live2DPose& Resolve(int lineIndex, bool useEmotion, EmotionType emotion, Source* outSource = nullptr) const;

	// ファイルに書かれている見出しの分だけ読み込む（書かれていないものはそのまま。共通 → 台本ごとの順に読む）
	bool Load(const std::string& path);
	bool SaveShared(const std::string& path) const;     // 感情なし・感情ごとを保存する
	bool SaveLines(const std::string& path) const;      // セリフ専用を保存する
};
