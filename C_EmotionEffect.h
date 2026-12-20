#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "CharaEmotions.h"      // 感情の種類
#include "C_Live2DModel.h"      // エフェクトのモデル（Live2D）とモーション

#include <map>          // std::map（感情 → ルール、モーション名 → モーション の表）
#include <memory>       // std::unique_ptr（モデルを自動で解放するポインタ）
#include <string>       // std::string
#include <vector>       // std::vector（エフェクトの一覧）

// ================================================================================================================================================
// C_EmotionEffect
// キャラクターの感情に合わせて表示するエフェクト（ハート・！・がっかりの縦線など）を、Live2D で再生する
//
// ｜すべてのエフェクトは 1 つのモデル（AllEffect）に入っていて、エフェクトごとにパーツで分かれている
// ｜1 つのエフェクト ＝「1 つのモーション」＋「表示するパーツ（複数）」＋ 終わり方・位置などの設定
// ｜重ね掛けするときは、同じモデルを重ねる数だけ用意して、別々に動かす（モーションどうしがぶつからない）
// 　→ モデルは使い終わったら取っておき、次のエフェクトで使い回す（毎回読み込み直すと重いため）
// ｜感情の種類 → 出すエフェクト（複数）と、出す程度のしきい値の対応は、ルールとして別に持つ
// ｜デバッグ画面から調整し、ファイルに保存・読み込みできる
//
// 終わり方
// 　Once … 最後まで再生したら消える
// 　Loop … 決めた回数だけ繰り返して消える（回数 0 は「感情が続く間」ずっと繰り返す）
// 　Hold … 最後の形のまま止まり、次のセリフで消える
// 「終わり」の時刻は、モーションの最後のキーフレーム（最後に値が変わる時刻）を自動で使う（ツールで手動の値にもできる）
// ================================================================================================================================================
class C_EmotionEffect
{
	public:
		// 終わり方
		enum class EndType
		{
			Once,       // 1 回で消える
			Loop,       // 繰り返す
			Hold,       // 最後で止まる
		};

		// エフェクト 1 つ分の設定
		struct C_EffectDef
		{
			std::string name;                   // エフェクトの名前（保存・ルール・ImGui 表示に使う）
			std::string motion;                 // 再生するモーションの名前（motion3.json のファイル名から拡張子を除いたもの）
			std::vector<std::string> parts;     // 表示するパーツの表示名（ここに無いパーツは見えなくする）
			EndType endType = EndType::Once;    // 終わり方
			int loopCount = 0;                  // 繰り返す回数（Loop のとき。0 = 感情が続く間）
			bool waitForEnd = false;            // 終わるまでセリフの文字を出さずに待つか（終わりのない「感情が続く間」は待たない）
			float endTime = 0.0f;               // 終わりの時刻（秒。0 なら最後のキーフレームを自動で使う）
			float shiftX = 110.0f;              // キャラクターの中心からの横のずれ（右が +）
			float shiftY = 110.0f;              // キャラクターの中心からの縦のずれ（上が +）
			float size = 400.0f;                // モデルのキャンバスの高さを何ピクセルで表示するか
			float speed = 1.0f;                 // 再生の速さの倍率（1 = ゲームのアニメーションと同じ。2 なら 2 倍速、0.5 なら半分の速さ）

			bool IsEndless() const { return endType == EndType::Loop && loopCount <= 0; }      // 終わりが無いか（感情が続く間、繰り返す）
		};

		// 感情の種類ごとの「エフェクトを出す場面かどうか」のルール
		struct C_EmotionRule
		{
			std::vector<std::string> effects;   // 出すエフェクトの名前（複数なら重ねて出す。空なら出さない）
			bool enabled = true;                // false ならこの感情ではエフェクトを出さない
			float threshold = 0.8f;             // 感情の程度（効果の強さ）がこの値以上のときだけ出す
		};

	private:
		// 再生中のエフェクト 1 つ分
		struct C_Player
		{
			std::unique_ptr<C_Live2DModel> model;   // このエフェクト専用のモデル（重ね掛けしてもぶつからないように）
			std::string effectName;                 // 再生しているエフェクトの名前
			EmotionType emotion = EmotionType::HAPPY;       // 出したときの感情（「感情が続く間」のエフェクトを続けるかの判定に使う）
			float time = 0.0f;                      // 再生を始めてからの時間（秒）
			bool finished = false;                  // 終わったか（Hold は終わっても表示したまま）
		};

		std::string modelPath;                                  // エフェクトのモデル（model3.json）のパス
		std::unique_ptr<C_Live2DModel> templateModel;           // パーツの一覧を調べ、モーションの ID を番号に直すための見本のモデル
		std::vector<std::unique_ptr<C_Live2DModel>> freeModels; // 使っていないモデル（次のエフェクトで使い回す）
		std::map<std::string, C_Live2DMotion> motions;          // モーションの名前 → モーション（エフェクトのモデルで動くものだけ）
		std::vector<std::string> motionNames;                   // モーションの名前の一覧（ImGui の選択肢）
		std::vector<std::string> partNames;                     // モデルのパーツの表示名の一覧（ImGui の選択肢）
		std::string lastError;                                  // 最後に失敗した理由（成功したら空）

		std::vector<C_EffectDef> effects;                       // エフェクトの設定の一覧
		std::map<EmotionType, C_EmotionRule> emotionRules;      // 感情の種類 → 出すルール
		std::vector<C_Player> players;                          // 再生中のエフェクト（重ね掛けの数だけ並ぶ）

		const C_EffectDef* FindEffect(const std::string& name) const;     // 名前からエフェクトの設定を探す（無ければ nullptr）
		std::unique_ptr<C_Live2DModel> TakeModel();                         // 使っていないモデルを 1 つ取り出す（無ければ読み込む）
		void StartPlayer(const std::string& name, EmotionType emotion);     // エフェクトを最初から再生し始める
		void StopPlayer(size_t index);                                      // 再生中のエフェクトを止める（モデルは取っておく）
		void ApplyPose(C_Player& player, const C_EffectDef& def);           // 今の時間のモーションの形をモデルに入れる

	public:
		~C_EmotionEffect() { Uninit(); }    // デストラクタ（消えるときにモデルを解放する）

		// モデル（model3.json）と、モーション（motion3.json）が入ったフォルダを読み込む（失敗したら false。理由は GetLastError）
		// フォルダの中のモーションのうち、エフェクトのモデルで動くものだけを使う（スライムのモーションは除く）
		bool Init(const std::string& model3JsonPath, const std::string& motionFolder);
		void Uninit();      // モデルとモーションを解放する

		// 保存ファイルにエフェクトが 1 つも無いときの、初期のエフェクトとルールを作る（モーションごとに 1 つ）
		void MakeDefaultEffects();

		// 感情の種類と程度から、エフェクトを出す場面かどうかを判定する
		bool ShouldShow(EmotionType emotion, float intensity) const;

		// 感情の種類と程度に合わせてエフェクトを切り替える（出さない場面なら止める）
		// newLine：true … 新しいセリフ（「感情が続く間」のもの以外は最初から出し直す）
		// 　　　　 false … 同じセリフのまま設定を変えた（再生中のものは続けたまま、増えた・減ったものだけ切り替える）
		void ShowForEmotion(EmotionType emotion, float intensity, bool newLine);
		void Show(const std::string& name);     // 名前を指定して、そのエフェクトだけを出す（再生中なら続ける。プレビュー用）
		void Hide();                            // すべて止める
		void Restart();                         // 再生中のエフェクトを最初から再生し直す（ツールの確認用）

		void Update(float deltaTime);                                       // 時間を進め、終わったエフェクトを消す
		void Draw(const DirectX::SimpleMath::Vector3& characterPos);        // キャラクターの位置を基準に、再生中のエフェクトを描く

		// 終わるまで待つエフェクトが、まだ再生中か（true の間は、セリフの文字を出し始めない）
		bool IsWaiting() const;
		bool IsPlaying() const { return !players.empty(); }     // 何か再生中か
		std::string GetCurrentName() const;                     // 再生中のエフェクトの名前（複数なら「 + 」でつなぐ。無ければ空）

		// 終わりの時刻（秒）：手動の値があればそれ、無ければモーションの最後のキーフレーム
		float GetEndTime(const C_EffectDef& def) const;
		float GetAutoEndTime(const std::string& motionName) const;      // モーションの最後のキーフレームの時刻（無ければ 0）
		float GetMotionDuration(const std::string& motionName) const;   // モーションのファイル上の長さ（無ければ 0）

		std::vector<C_EffectDef>& GetEffects() { return effects; }                      // エフェクトの一覧（ImGui から書き換えられる）
		const std::vector<std::string>& GetMotionNames() const { return motionNames; }  // モーションの名前の一覧
		const std::vector<std::string>& GetPartNames() const { return partNames; }      // パーツの表示名の一覧
		bool IsLoaded() const { return templateModel != nullptr; }                      // モデルを読み込めているか
		const std::string& GetLastError() const { return lastError; }                   // 最後に失敗した理由

		int AddEffect(const std::string& motionName);       // モーションからエフェクトを 1 つ作って加える（加えた番号を返す）
		void RemoveEffect(int index);                       // エフェクトを消す（ルールからも外す）
		void RenameEffect(int index, const std::string& newName);      // 名前を変える（ルールの名前も合わせて変える）

		// 感情の種類ごとのルールの取得（無ければ初期値のルールを作って返す）
		C_EmotionRule& GetRule(EmotionType emotion) { return emotionRules[emotion]; }

		// 感情の種類に対応する最初のエフェクト名（無ければ "None"）
		std::string GetEffectForEmotion(EmotionType emotion) const;

		bool LoadFromFile(const std::string& path);         // ファイルから読み込む（開けなければ false）
		bool SaveToFile(const std::string& path) const;     // ファイルへ保存する（書けなければ false）
};
